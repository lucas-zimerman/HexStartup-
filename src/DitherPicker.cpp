#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <MT2D/MT2D.h>
#include <MT2D/MT2D_Display.h>
#include <MT2D/MT2D_Keyboard.h>
#include <MT2D/MessageBox/MT2D_MessageBox.h>
#include "DitherPicker.h"
#include "EditorDraw.h"
#include "Preview.h"

void screen_reset(); // Source.cpp

static const int SettingsRow = HeaderRows + 1;
static const int ZoomRow = HeaderRows + 4;
static const int OriginalRow = HeaderRows + 5;
static const int PaletteFirstRow = HeaderRows + 7; // the "[  ]" of the first row of colors

struct PickerState {
	const Pixel *Title;
	const Pixel *Palette;
	DitherSettings Settings;
	int Setting;            // the setting Left/Right change
	bool Original;          // O: the TITLE as it is, not mapped
	bool CanShowOriginal;   // only backends with RGBA cells can draw more than the 16 colors
	unsigned char *Indexes; // the TITLE mapped with Settings
	QuantizeLookup *Lookup;
	EditorView View;
	Sprite *Swatches[16];
	Sprite *ViewSprite;     // kept until the next clear: the backends draw it from the queue until then
};

// The settings of each mode, Up/Down go through them.
static int SettingCount(DitherMode mode) {
	return mode == DITHER_NONE ? 0 : 2;
}

static void SettingText(const DitherSettings *s, int i, char *buf, size_t size) {
	if (s->Mode == DITHER_FLOYD) {
		if (i == 0) snprintf(buf, size, "Serpent. %s", s->Serpentine ? "ON" : "OFF");
		else snprintf(buf, size, "Error    %d%%", s->ErrorStrength);
	}
	else if (s->Mode == DITHER_ORDERED) {
		if (i == 0) snprintf(buf, size, "Matrix   %dx%d", s->MatrixSize, s->MatrixSize);
		else snprintf(buf, size, "Amount   %d%%", s->OrderedStrength);
	}
	else {
		snprintf(buf, size, "%s", "");
	}
}

static int Clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Left (dir -1) or Right (dir 1) on setting i. Returns true when it changed.
static bool ChangeSetting(DitherSettings *s, int i, int dir) {
	DitherSettings old = *s;
	if (s->Mode == DITHER_FLOYD) {
		if (i == 0) s->Serpentine = !s->Serpentine;
		else s->ErrorStrength = Clamp(s->ErrorStrength + dir * 5, 50, 100);
	}
	else if (s->Mode == DITHER_ORDERED) {
		if (i == 0) s->MatrixSize = Clamp(dir > 0 ? s->MatrixSize * 2 : s->MatrixSize / 2, 2, 8);
		else s->OrderedStrength = Clamp(s->OrderedStrength + dir * 10, 10, 100);
	}
	return memcmp(&old, s, sizeof(old)) != 0;
}

static void ClearScreen(PickerState *st) {
	MT2D_Clear_Main_Window();
	if (st->ViewSprite) {
		Sprite_Delete(st->ViewSprite);
		st->ViewSprite = 0;
	}
}

static void DrawHeader(PickerState *st, const char *status) {
	char buf[40];
	Draw_Frames();
	int col = 2;
	for (int mode = 0; mode < DITHER_MODE_COUNT; mode++) {
		snprintf(buf, sizeof(buf), mode == st->Settings.Mode ? "[%s]" : " %s ", Dither_ModeName(mode));
		Draw_Text(buf, 1, col);
		col += (int)strlen(buf) + 1;
	}
	Draw_Text(status ? status : "TAB mode  ENTER use  ESC cancel", 1, MAX_HOR - 33);
}

static void DrawFrame(PickerState *st) {
	char buf[40];
	ClearScreen(st);
	DrawHeader(st, 0);
	int n = SettingCount(st->Settings.Mode);
	if (n == 0) {
		Draw_Text("No settings", SettingsRow, PanelText);
	}
	for (int i = 0; i < n; i++) {
		SettingText(&st->Settings, i, buf, sizeof(buf));
		Draw_Text(i == st->Setting ? ">" : " ", SettingsRow + i, PanelText - 1);
		Draw_Text(buf, SettingsRow + i, PanelText);
	}
	snprintf(buf, sizeof(buf), "Zoom %d%%", st->View.Zoom);
	Draw_Text(buf, ZoomRow, PanelText);
	if (st->CanShowOriginal) {
		Draw_Text(st->Original ? "O [ORIGINAL]" : "O original", OriginalRow, PanelText);
	}
	Draw_PaletteText(PaletteFirstRow, -1);
	Draw_Text("WASD move", ScreenRows - 3, PanelText);
	Draw_Text("+/- zoom", ScreenRows - 2, PanelText);

	int x, y;
	st->ViewSprite = Draw_MakeViewSprite(&st->View, st->Indexes, st->Palette, st->Original ? st->Title : 0, &x, &y);
	if (st->ViewSprite) {
		Sprite_Render_on_Window(st->ViewSprite, DISPLAY_WINDOW1, x, y);
	}
	for (int i = 0; i < 16; i++) {
		int row, c;
		Draw_SlotCell(PaletteFirstRow, i, &row, &c);
		Draw_RenderSwatch(st->Swatches[i], row, c);
	}
	MT2D_Draw_Window(DISPLAY_WINDOW1);
}

// Zooms keeping the middle of the view where it is: the view has no cursor of its own.
static void ZoomCentered(EditorView *v, int dir) {
	int vw, vh;
	EditorView_Visible(v, &vw, &vh);
	int cx = v->ViewX + vw / 2, cy = v->ViewY + vh / 2;
	EditorView_SetCursor(v, cx, cy);
	EditorView_StepZoom(v, dir);
	EditorView_Visible(v, &vw, &vh);
	EditorView_Pan(v, cx - vw / 2 - v->ViewX, cy - vh / 2 - v->ViewY);
}

// Maps the TITLE again with the current settings; the palette stays.
static void Remap(PickerState *st) {
	// a slow machine (MS-DOS) takes a moment: say so
	ClearScreen(st);
	DrawHeader(st, "WORKING...");
	MT2D_Draw_Window(DISPLAY_WINDOW1);
	Quantize_Map(st->Title, st->View.ImageW, st->View.ImageH, st->Palette, st->Lookup, &st->Settings, st->Indexes);
}

bool DitherPicker_Run(const Pixel *title, int width, int height, const Pixel *palette, DitherSettings *settings) {
	if (!Preview_Available()) {
		return true;
	}
	PickerState st;
	memset(&st, 0, sizeof(st));
	st.Title = title;
	st.Palette = palette;
	st.Settings = *settings;
	st.CanShowOriginal = Preview_IsRgba();
	st.Indexes = (unsigned char*)malloc(width * height);
	st.Lookup = QuantizeLookup_Create(palette);
	if (!st.Indexes || !st.Lookup) {
		free(st.Indexes);
		QuantizeLookup_Free(st.Lookup);
		MT2D_MessageBox("ERROR: not enough memory for the DITHER picker, Floyd-Steinberg is used.");
		return true;
	}
	int areaY = RowY(HeaderRows);
	EditorView_Init(&st.View, width, height, 0, areaY, ColX(PanelCol), ScreenH - areaY);
	for (int i = 0; i < 16; i++) {
		st.Swatches[i] = Draw_MakeSwatch(i, palette);
	}
	Preview_SetScreenPalette(palette);
	while (MT2D_Keyboard_touched()) {
		MT2D_Keyboard_keytouched();
	}

	bool ok = true, done = false, remap = true;
	while (!done) {
		if (remap) {
			Remap(&st);
			remap = false;
		}
		DrawFrame(&st);
		int key = Draw_ReadKey();
		int step = 16 * 100 / st.View.Zoom; // 16 screen pixels
		switch (key) {
		case tab_pressed: {
			DitherMode next = (DitherMode)((st.Settings.Mode + 1) % DITHER_MODE_COUNT);
			st.Settings.Mode = next;
			st.Setting = 0;
			remap = true;
			break;
		}
		case 256 + arrow_up_pressed:
			if (SettingCount(st.Settings.Mode)) st.Setting = (st.Setting + SettingCount(st.Settings.Mode) - 1) % SettingCount(st.Settings.Mode);
			break;
		case 256 + arrow_down_pressed:
			if (SettingCount(st.Settings.Mode)) st.Setting = (st.Setting + 1) % SettingCount(st.Settings.Mode);
			break;
		case 256 + arrow_left_pressed:
			remap = ChangeSetting(&st.Settings, st.Setting, -1);
			break;
		case 256 + arrow_right_pressed:
			remap = ChangeSetting(&st.Settings, st.Setting, 1);
			break;
		case 'w': case 'W': EditorView_Pan(&st.View, 0, -step); break;
		case 's': case 'S': EditorView_Pan(&st.View, 0, step); break;
		case 'a': case 'A': EditorView_Pan(&st.View, -step, 0); break;
		case 'd': case 'D': EditorView_Pan(&st.View, step, 0); break;
		case '+': case '=':
			ZoomCentered(&st.View, 1);
			break;
		case '-': case '_':
			ZoomCentered(&st.View, -1);
			break;
		case 'o': case 'O':
			if (st.CanShowOriginal) st.Original = !st.Original;
			break;
		case enter_pressed:
			done = true;
			break;
		case escape_pressed:
			ok = false;
			done = true;
			break;
		}
	}

	if (ok) *settings = st.Settings;
	ClearScreen(&st);
	for (int i = 0; i < 16; i++) {
		if (st.Swatches[i]) Sprite_Delete(st.Swatches[i]);
	}
	free(st.Indexes);
	QuantizeLookup_Free(st.Lookup);
	Preview_SetScreenPalette(0);
	screen_reset();
	return ok;
}
