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
	Pixel *Palette;         // edited in place with X
	Pixel Computed[QuantizeColors]; // the palette as it came, R puts it back
	Pixel Mapped[QuantizeColors];   // the palette Indexes and Lookup were made with
	int Color;              // the palette entry X edits
	bool Recoloring;        // in the color dialog: the pixels keep their entries, only the colors change
	int Step;               // of the color dialog, 1 or 10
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

// Maps the TITLE again with the current settings and palette.
static void Remap(PickerState *st);

// Everything but the clear and the final draw. Sprites cover the text, so a box drawn over the screen needs the image
// out of its way: the image is trimmed to the rows above imageEnd (0: no image).
static void DrawContent(PickerState *st, int imageEnd) {
	char buf[40];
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
	Draw_PaletteText(PaletteFirstRow, st->Color);
	Draw_Text("H Help", ScreenRows - 3, PanelText);
	Draw_Text("X edit color", ScreenRows - 2, PanelText);

	EditorView view = st->View;
	if (imageEnd > 0) {
		// the same middle row as the full view
		int vw, before, after;
		EditorView_Visible(&view, &vw, &before);
		view.AreaH = RowY(imageEnd) - view.AreaY;
		EditorView_Visible(&view, &vw, &after);
		EditorView_Pan(&view, 0, (before - after) / 2);
	}
	int x, y;
	if (imageEnd != 0) st->ViewSprite = Draw_MakeViewSprite(&view, st->Indexes, st->Palette, st->Original ? st->Title : 0, &x, &y);
	if (st->ViewSprite) {
		Sprite_Render_on_Window(st->ViewSprite, DISPLAY_WINDOW1, x, y);
	}
	for (int i = 0; i < 16 && imageEnd != 0; i++) { // no sprites under a box
		int row, c;
		Draw_SlotCell(PaletteFirstRow, i, &row, &c);
		Draw_RenderSwatch(st->Swatches[i], row, c);
	}
}

static void DrawFrame(PickerState *st) {
	// A new palette is mapped again, but not while its colors are being changed (the color dialog does not come here): then
	// the image just shows each entry with its new color, which is instant (on the palette screens of MS-DOS VGA and Sixel
	// it is only the screen palette), and the mapping is done once the dialog is closed.
	if (memcmp(st->Mapped, st->Palette, sizeof(st->Mapped)) != 0) {
		Remap(st);
	}
	ClearScreen(st);
	DrawContent(st, -1);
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

static void Remap(PickerState *st) {
	// a slow machine (MS-DOS) takes a moment: say so over the last frame, which stays (its sprites are queued until the
	// next clear)
	Draw_Text("WORKING...                       ", 1, MAX_HOR - 33); // over the keys of the header, the rest stays
	MT2D_Draw_Window(DISPLAY_WINDOW1);
	if (memcmp(st->Mapped, st->Palette, sizeof(st->Mapped)) != 0) {
		QuantizeLookup *l = QuantizeLookup_Create(st->Palette);
		if (l) {
			QuantizeLookup_Free(st->Lookup);
			st->Lookup = l;
		}
		memcpy(st->Mapped, st->Palette, sizeof(st->Mapped));
	}
	Quantize_Map(st->Title, st->View.ImageW, st->View.ImageH, st->Palette, st->Lookup, &st->Settings, st->Indexes);
}

static void ColorChanged(void *ctx, int c) {
	PickerState *st = (PickerState*)ctx;
	ClearScreen(st); // the old swatch may be queued until this
	if (st->Swatches[c]) Sprite_Delete(st->Swatches[c]);
	st->Swatches[c] = Draw_MakeSwatch(c, st->Palette);
	Preview_SetScreenPalette(st->Palette);
}

static const int ColorDialogRow = ScreenRows - ColorDialogRows; // at the bottom, the image above it

static void ColorDrawBehind(void *ctx) { DrawContent((PickerState*)ctx, ColorDialogRow); }
static Sprite *ColorSwatch(void *ctx, int c) { return ((PickerState*)ctx)->Swatches[c]; }

static void ResetPalette(PickerState *st) {
	memcpy(st->Palette, st->Computed, sizeof(st->Computed));
	ClearScreen(st);
	for (int i = 0; i < 16; i++) {
		if (st->Swatches[i]) Sprite_Delete(st->Swatches[i]);
		st->Swatches[i] = Draw_MakeSwatch(i, st->Palette);
	}
	Preview_SetScreenPalette(st->Palette);
}

static void ShowHelp(PickerState *st) {
	static const char *lines[] = {
		"TAB         next mode (FLOYD, ORDERED, NONE)",
		"Up / Down   pick a setting",
		"Left/Right  change it",
		"0-9 A-F     pick a palette color",
		"X           change the RGB of that color",
		"R           put back the palette that was computed",
		"O           the original image (SDL only)",
		"I J K L     move the view",
		"+ / -       zoom in / out",
		"ENTER       use these settings and palette",
		"ESC         cancel: nothing is written",
	};
	ClearScreen(st);
	DrawContent(st, 0);
	Draw_HelpBox(lines, sizeof(lines) / sizeof(lines[0]));
}

bool DitherPicker_Run(const Pixel *title, int width, int height, Pixel *palette, DitherSettings *settings) {
	if (!Preview_Available()) {
		return true;
	}
	PickerState st;
	memset(&st, 0, sizeof(st));
	st.Title = title;
	st.Palette = palette;
	st.Settings = *settings;
	st.Step = 1;
	memcpy(st.Computed, palette, sizeof(st.Computed));
	memcpy(st.Mapped, palette, sizeof(st.Mapped));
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
		case 'i': case 'I': EditorView_Pan(&st.View, 0, -step); break;
		case 'k': case 'K': EditorView_Pan(&st.View, 0, step); break;
		case 'j': case 'J': EditorView_Pan(&st.View, -step, 0); break;
		case 'l': case 'L': EditorView_Pan(&st.View, step, 0); break;
		case 'x': case 'X': {
			ColorDialogHooks hooks = { &st, ColorChanged, ColorDrawBehind, ColorSwatch };
			st.Recoloring = true;
			Draw_ColorDialog(st.Palette, st.Color, &st.Step, &hooks, ColorDialogRow);
			st.Recoloring = false; // kept: the next frame maps the image again
			break;
		}
		case 'r': case 'R':
			ResetPalette(&st);
			break;
		case 'h': case 'H': case '?':
			ShowHelp(&st);
			break;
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
		default:
			if (key >= '0' && key <= '9') st.Color = key - '0';
			else if (key >= 'a' && key <= 'f') st.Color = key - 'a' + 10;
			else if (key >= 'A' && key <= 'F') st.Color = key - 'A' + 10;
			break;
		}
	}

	if (ok) *settings = st.Settings;
	else memcpy(palette, st.Computed, sizeof(st.Computed)); // cancelled: as it came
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
