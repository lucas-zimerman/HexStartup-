#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <MT2D/MT2D.h>
#include <MT2D/MT2D_Display.h>
#include <MT2D/MT2D_Keyboard.h>
#include <MT2D/MT2D_Layout.h>
#include <MT2D/MT2D_System_Calls.h>
#include <MT2D/ObjectCore/Sprites.h>
#include <MT2D/MessageBox/MT2D_MessageBox.h>
#include <MT2D/MessageBox/MT2D_MessageBox_With_Result.h>
#include "Editor.h"
#include "EditorModel.h"
#include "Preview.h"

void screen_reset(); // Source.cpp

// The screen image sprites are placed on, and how many text rows cover it. The MS-DOS VGA screen is 320x200 and draws
// sprites at their real size, the Sixel terminal shows 24 rows. Every sprite here is made at the size it is drawn, so the
// image area and the color squares line up with the text on all of them.
#if defined(MSDOS_USE_GRAPHICS)
static const int ScreenW = 320, ScreenH = 200, ScreenRows = 25;
#elif defined(MT2D_LINUX_SIXEL)
static const int ScreenW = 320, ScreenH = 240, ScreenRows = 24;
#else
static const int ScreenW = 320, ScreenH = 240, ScreenRows = MAX_VER;
#endif

static int RowY(int row) { return row * ScreenH / ScreenRows; }
static int ColX(int col) { return col * ScreenW / MAX_HOR; }

// Layout: the header takes the first rows, the panel the columns from PanelCol on, the image gets the rest. The panel is
// as narrow as 3 colors per row allow (5 columns each, the '>' of the current one before its '['), so the image gets
// as much of the screen as it can.
static const int HeaderRows = 3;
static const int PaletteColumns = 3;
static const int PanelText = MAX_HOR - 1 - PaletteColumns * 5;
static const int PanelCol = PanelText - 2;
static const int CurrentRow = HeaderRows + 1;
static const int CurrentCol = PanelText + 8;  // the "[  ]" of the current color
static const int PaletteRow = HeaderRows + 5; // the last info row (step), the colors start under it
static const int PreviewDelay = 120, PreviewHold = 1000; // ms per notch, and with all the notches drawn

static const char *LumpNames[3] = { "STARTUP.DAT", "NOTCH.DAT", "NETNOTCH.DAT" };

struct EditorState {
	Image *Images[3];  // per editable tab: TITLE, NOTCH, NETNOTCH
	bool Modified[3];
	bool Available[EDITOR_TAB_COUNT];
	EditorView Views[EDITOR_TAB_COUNT];
	int Tab;
	int Color;         // the current color, painted with SPACE
	int Step;          // pixels an arrow moves the cursor, 1 or 10 (Z)
	const Pixel *Colors;
	unsigned char *Composed; // the preview screen, 640x480 indexes
	int Frame;               // notches drawn in the preview
	int Frames;              // the most notches any of them draws
	Sprite *Swatches[16];
	Sprite *ViewSprite;      // kept until the next clear: the backends draw it from the queue until then
	Sprite *CursorSprite;    // the same
};

static bool IsEditTab(int tab) { return tab != EDITOR_TAB_PREVIEW; }

// The swatch of palette slot i: its "[  ]" on the screen.
static void SlotCell(int i, int *row, int *col) {
	*row = PaletteRow + 2 + (i / PaletteColumns) * 2;
	*col = PanelText + (i % PaletteColumns) * 5;
}

static Sprite *MakeSwatch(int index, const Pixel *colors) {
	int w = ColX(2), h = ScreenH / ScreenRows - 2;
	MT2D_SpriteRaw *raw = MT2D_SpriteRaw_Create(w, h, Preview_IsRgba());
	if (!raw) return 0;
	for (int i = 0; i < w * h; i++) {
		Preview_SetCell(raw, i, index, colors);
	}
	Sprite *s = MT2D_Sprite_Create_From_Raw(raw, true, w, h);
	MT2D_SpriteRaw_Free(raw);
	return s;
}

// Draws the swatch of a color inside the "[  ]" whose '[' is at (row, col).
static void RenderSwatch(EditorState *st, int index, int row, int col) {
	if (st->Swatches[index]) {
		Sprite_Render_on_Window(st->Swatches[index], DISPLAY_WINDOW1, ColX(col + 1), RowY(row) + 1);
	}
}

static const unsigned char *TabIndexes(EditorState *st) {
	if (st->Tab == EDITOR_TAB_PREVIEW) return st->Composed;
	return (const unsigned char*)st->Images[st->Tab]->ImagePointer;
}

static bool IsLight(const Pixel *c) {
	return (c->red * 3 + c->green * 6 + c->blue) / 10 >= 128;
}

// SDL and Sixel stretch an image sprite to the size it is drawn at (ScaleX/ScaleY), the MS-DOS VGA screen draws it at its
// real size. Where sprites stretch, the view is made of the image pixels themselves and the backend scales it to the
// window: a zoomed out image keeps its detail on a window larger than 320x240. On VGA it is made at the screen size.
#if defined(MSDOS_USE_GRAPHICS)
static const bool SpritesStretch = false;
#else
static const bool SpritesStretch = true;
#endif

// The part of the image in view, at (*sx,*sy) on the screen.
static Sprite *MakeViewSprite(EditorState *st, int *sx, int *sy) {
	const EditorView *v = &st->Views[st->Tab];
	const unsigned char *idx = TabIndexes(st);
	int w, h, vw, vh;
	EditorView_ScreenRect(v, sx, sy, &w, &h);
	EditorView_Visible(v, &vw, &vh);
	if (w <= 0 || h <= 0) return 0;
	// raw cell (x,y) shows image pixel (ViewX + x * 100 / zoom, ...), or the pixel itself when the sprite stretches
	int rw = SpritesStretch ? vw : w, rh = SpritesStretch ? vh : h;
	int scale = SpritesStretch ? 100 : v->Zoom;
	MT2D_SpriteRaw *raw = MT2D_SpriteRaw_Create(rw, rh, Preview_IsRgba());
	if (!raw) return 0;
	for (int y = 0; y < rh; y++) {
		int iy = v->ViewY + y * 100 / scale;
		if (iy >= v->ImageH) iy = v->ImageH - 1;
		const unsigned char *line = idx + iy * v->ImageW;
		for (int x = 0; x < rw; x++) {
			int ix = v->ViewX + x * 100 / scale;
			if (ix >= v->ImageW) ix = v->ImageW - 1;
			Preview_SetCell(raw, y * rw + x, line[ix], st->Colors);
		}
	}
	Sprite *s = MT2D_Sprite_Create_From_Raw(raw, true, w, h);
	MT2D_SpriteRaw_Free(raw);
	return s;
}

// The cursor, drawn over the view: a frame on the screen pixels of the cursor pixel (black or white, whichever shows
// on that pixel), or a 5x5 frame around them when they are fewer than 3x3 (zoom under 300%). Its own sprite, made at
// the screen size, so it keeps its size whatever the zoom.
static Sprite *MakeCursorSprite(EditorState *st, int *cx, int *cy) {
	const EditorView *v = &st->Views[st->Tab];
	const unsigned char *idx = TabIndexes(st);
	int sx, sy, w, h, x0, x1, y0, y1;
	EditorView_ScreenRect(v, &sx, &sy, &w, &h);
	EditorView_PixelSpan(v, v->CursorX - v->ViewX, &x0, &x1);
	EditorView_PixelSpan(v, v->CursorY - v->ViewY, &y0, &y1);
	if (x1 - x0 < 3 || y1 - y0 < 3) {
		int mx = (x0 + x1 - 1) / 2, my = (y0 + y1 - 1) / 2;
		x0 = mx - 2; x1 = mx + 3;
		y0 = my - 2; y1 = my + 3;
	}
	MT2D_SpriteRaw *raw = MT2D_SpriteRaw_Create(x1 - x0, y1 - y0, Preview_IsRgba());
	if (!raw) return 0;
	bool white = !IsLight(&st->Colors[idx[v->CursorY * v->ImageW + v->CursorX] & 15]);
	for (int y = y0; y < y1; y++) {
		for (int x = x0; x < x1; x++) {
			bool edge = x == x0 || y == y0 || x == x1 - 1 || y == y1 - 1;
			// only over the image: the rest stays transparent
			if (edge && x >= 0 && y >= 0 && x < w && y < h) {
				Preview_SetTextColorCell(raw, (y - y0) * raw->Width + (x - x0), white);
			}
		}
	}
	*cx = sx + x0;
	*cy = sy + y0;
	Sprite *s = MT2D_Sprite_Create_From_Raw(raw, true, raw->Width, raw->Height);
	MT2D_SpriteRaw_Free(raw);
	return s;
}

static void Text(const char *s, int row, int col) {
	insert_string_on_display((char*)s, row, col, DISPLAY_WINDOW1);
}

// The header and the panel, text only.
static void DrawLayout(EditorState *st) {
	char buf[40];
	MT2D_Create_Window_Layout(0, 0, MAX_HOR - 1, HeaderRows - 1, false, false, false, ' ', DISPLAY_WINDOW1);
	int col = 2;
	for (int tab = 0; tab < EDITOR_TAB_COUNT; tab++) {
		if (!st->Available[tab]) continue;
		snprintf(buf, sizeof(buf), tab == st->Tab ? "[%s]" : " %s ", EditorTab_Name(tab));
		Text(buf, 1, col);
		col += (int)strlen(buf) + 1;
	}
	if (st->Modified[0] || st->Modified[1] || st->Modified[2]) {
		Text("* not saved", 1, MAX_HOR - 13);
	}

	MT2D_Create_Window_Layout(PanelCol, HeaderRows, MAX_HOR - 1 - PanelCol, ScreenRows - 1 - HeaderRows, false, false, false,
		' ', DISPLAY_WINDOW1);
	const EditorView *v = &st->Views[st->Tab];
	Text("Current", CurrentRow, PanelText);
	Text("[  ]", CurrentRow, CurrentCol);
	if (IsEditTab(st->Tab)) {
		snprintf(buf, sizeof(buf), "X %3d Y %3d", v->CursorX, v->CursorY);
		Text(buf, CurrentRow + 1, PanelText);
		const unsigned char *idx = TabIndexes(st);
		snprintf(buf, sizeof(buf), "Pixel %X", idx[v->CursorY * v->ImageW + v->CursorX] & 15);
		Text(buf, CurrentRow + 2, PanelText);
	}
	else {
		snprintf(buf, sizeof(buf), "X %3d Y %3d", v->ViewX, v->ViewY);
		Text(buf, CurrentRow + 1, PanelText);
	}
	snprintf(buf, sizeof(buf), "Zoom %d%%", v->Zoom);
	Text(buf, CurrentRow + 3, PanelText);
	snprintf(buf, sizeof(buf), "Step %d (Z)", st->Step);
	Text(buf, PaletteRow, PanelText);
	for (int i = 0; i < 16; i++) {
		int row, c;
		SlotCell(i, &row, &c);
		snprintf(buf, sizeof(buf), "%X", i);
		Text(buf, row - 1, c + 1);
		Text("[  ]", row, c);
		if (i == st->Color) Text(">", row, c - 1);
	}
	Text("H Help", ScreenRows - 3, PanelText);
	Text("TAB change", ScreenRows - 2, PanelText);
}

// The colors of the panel: the current one and the palette.
static void RenderPanelSwatches(EditorState *st) {
	RenderSwatch(st, st->Color, CurrentRow, CurrentCol);
	for (int i = 0; i < 16; i++) {
		int row, col;
		SlotCell(i, &row, &col);
		RenderSwatch(st, i, row, col);
	}
}

// Clears the screen and the queued sprites, then the view sprite of the last frame can go.
static void ClearScreen(EditorState *st) {
	MT2D_Clear_Main_Window();
	if (st->ViewSprite) {
		Sprite_Delete(st->ViewSprite);
		st->ViewSprite = 0;
	}
	if (st->CursorSprite) {
		Sprite_Delete(st->CursorSprite);
		st->CursorSprite = 0;
	}
}

static void DrawFrame(EditorState *st) {
	ClearScreen(st);
	if (st->Tab == EDITOR_TAB_PREVIEW) {
		Editor_ComposeStartup(st->Composed, st->Images[0], st->Images[1], st->Frame, st->Images[2], st->Frame);
	}
	DrawLayout(st);
	int x, y;
	st->ViewSprite = MakeViewSprite(st, &x, &y);
	if (st->ViewSprite) {
		Sprite_Render_on_Window(st->ViewSprite, DISPLAY_WINDOW1, x, y);
	}
	if (IsEditTab(st->Tab)) {
		st->CursorSprite = MakeCursorSprite(st, &x, &y);
		if (st->CursorSprite) {
			Sprite_Render_on_Window(st->CursorSprite, DISPLAY_WINDOW1, x, y);
		}
	}
	RenderPanelSwatches(st);
	MT2D_Draw_Window(DISPLAY_WINDOW1);
}

// An arrow key comes as two values (see MT2D_Keyboard.h): the second one is read here.
static int ReadKey() {
	int key = MT2D_Keyboard_keytouched();
	if (key == arrow_key_pressed) {
		return 256 + MT2D_Keyboard_keytouched();
	}
	return key;
}

// The key pressed within ms milliseconds, or -1.
static int ReadKeyWithin(int ms) {
	for (int t = 0; t < ms; t += 10) {
		if (MT2D_Keyboard_touched()) {
			return ReadKey();
		}
		MT2D_System_Delay(10);
	}
	return -1;
}

static void ShowHelp(EditorState *st) {
	static const char *lines[] = {
		"Arrows   move the cursor (PREVIEW: move the view)",
		"SPACE    paint the pixel with the current color",
		"0-9 A-F  pick the current color",
		"P        take the color of the pixel",
		"+ / -    zoom in / out",
		"Z        arrows move 1 or 10 pixels",
		"X        change the color of the current palette entry",
		"TAB      next view",
		"S        save the lumps",
		"ESC      leave the editor",
	};
	const int n = sizeof(lines) / sizeof(lines[0]);
	const int x = 10, y = 5, w = 56;
	ClearScreen(st);
	DrawLayout(st);
	MT2D_Create_Window_Layout(x, y, w, n + 5, true, true, false, ' ', DISPLAY_WINDOW1);
	Text("HELP", y + 1, x + 2);
	for (int i = 0; i < n; i++) {
		Text(lines[i], y + 3 + i, x + 2);
	}
	Text("Press any key.", y + n + 4, x + 2);
	MT2D_Draw_Window(DISPLAY_WINDOW1);
	ReadKey();
}

// Hexen keeps 6 bits per component (0..63, what STARTUP.DAT stores), the palette in memory 8.
static unsigned char From6Bit(int v) { return (unsigned char)((v << 2) | (v >> 4)); }

// X: changes the RGB of the current color. Every lump shares the STARTUP palette, the image and the panel show the change
// at once. ENTER keeps it, ESC puts the old color back.
static void ColorMenu(EditorState *st) {
	Pixel *pal = st->Images[0]->Palette;
	const int c = st->Color;
	const Pixel old = pal[c];
	int value[3] = { old.red >> 2, old.green >> 2, old.blue >> 2 };
	static const char *names[3] = { "Red", "Green", "Blue" };
	const int x = 6, y = 6, w = 44, h = 12;
	int sel = 0;
	char buf[48];
	for (;;) {
		pal[c].red = From6Bit(value[0]);
		pal[c].green = From6Bit(value[1]);
		pal[c].blue = From6Bit(value[2]);
		ClearScreen(st); // the old swatch may be queued until this
		if (st->Swatches[c]) Sprite_Delete(st->Swatches[c]);
		st->Swatches[c] = MakeSwatch(c, pal);
		Preview_SetScreenPalette(pal);
		DrawLayout(st);
		MT2D_Create_Window_Layout(x, y, w, h, true, true, false, ' ', DISPLAY_WINDOW1);
		snprintf(buf, sizeof(buf), "COLOR %X", c);
		Text(buf, y + 1, x + 2);
		for (int i = 0; i < 3; i++) {
			snprintf(buf, sizeof(buf), "%c %-6s %2d / 63", i == sel ? '>' : ' ', names[i], value[i]);
			Text(buf, y + 3 + i, x + 2);
		}
		Text("Color", y + 7, x + 4);
		Text("[  ]", y + 7, x + 11);
		snprintf(buf, sizeof(buf), "Step %d (Z)", st->Step);
		Text(buf, y + 7, x + 20);
		Text("Up/Down: component  Left/Right: change", y + 9, x + 2);
		Text("ENTER: keep  ESC: cancel", y + 10, x + 2);
		RenderPanelSwatches(st);
		RenderSwatch(st, c, y + 7, x + 11);
		MT2D_Draw_Window(DISPLAY_WINDOW1);

		int key = ReadKey();
		switch (key) {
		case 256 + arrow_up_pressed:    sel = (sel + 2) % 3; break;
		case 256 + arrow_down_pressed:  sel = (sel + 1) % 3; break;
		case 256 + arrow_left_pressed:  value[sel] = value[sel] - st->Step < 0 ? 0 : value[sel] - st->Step; break;
		case 256 + arrow_right_pressed: value[sel] = value[sel] + st->Step > 63 ? 63 : value[sel] + st->Step; break;
		case 'z': case 'Z':
			st->Step = st->Step == 1 ? 10 : 1;
			break;
		case enter_pressed:
			if (memcmp(&pal[c], &old, sizeof(old)) != 0) st->Modified[0] = true; // the palette is saved in STARTUP.DAT
			return;
		case escape_pressed:
			pal[c] = old;
			ClearScreen(st);
			if (st->Swatches[c]) Sprite_Delete(st->Swatches[c]);
			st->Swatches[c] = MakeSwatch(c, pal);
			Preview_SetScreenPalette(pal);
			return;
		}
	}
}

static void Save(EditorState *st) {
	char buf[200] = "Saved:";
	for (int i = 0; i < 3; i++) {
		if (!st->Images[i]) continue;
		if (Image_Save(st->Images[i], (char*)LumpNames[i])) {
			st->Modified[i] = false;
			strcat(buf, " ");
			strcat(buf, LumpNames[i]);
		}
		else {
			snprintf(buf, sizeof(buf), "ERROR: could not save %s.", LumpNames[i]);
			break;
		}
	}
	ClearScreen(st);
	DrawLayout(st);
	MT2D_MessageBox(buf);
}

// Returns false when the editor should close.
static bool HandleKey(EditorState *st, int key) {
	EditorView *v = &st->Views[st->Tab];
	bool edit = IsEditTab(st->Tab);
	int dx = 0, dy = 0;
	switch (key) {
	case 256 + arrow_left_pressed:  dx = -1; break;
	case 256 + arrow_right_pressed: dx = 1; break;
	case 256 + arrow_up_pressed:    dy = -1; break;
	case 256 + arrow_down_pressed:  dy = 1; break;
	case tab_pressed:
		st->Tab = EditorTab_Next(st->Tab, st->Available);
		st->Frame = 0;
		return true;
	case ' ':
	case enter_pressed:
		if (edit) {
			unsigned char *idx = (unsigned char*)st->Images[st->Tab]->ImagePointer;
			idx[v->CursorY * v->ImageW + v->CursorX] = (unsigned char)st->Color;
			st->Modified[st->Tab] = true;
		}
		return true;
	case 'p': case 'P':
		if (edit) {
			st->Color = TabIndexes(st)[v->CursorY * v->ImageW + v->CursorX] & 15;
		}
		return true;
	case '+': case '=':
		EditorView_StepZoom(v, 1);
		return true;
	case '-': case '_':
		EditorView_StepZoom(v, -1);
		return true;
	case 'z': case 'Z':
		st->Step = st->Step == 1 ? 10 : 1;
		return true;
	case 'x': case 'X':
		ColorMenu(st);
		return true;
	case 'h': case 'H': case '?':
		ShowHelp(st);
		return true;
	case 's': case 'S':
		Save(st);
		return true;
	case escape_pressed: case 'q': case 'Q':
		return false;
	default:
		if (key >= '0' && key <= '9') st->Color = key - '0';
		else if (key >= 'a' && key <= 'f') st->Color = key - 'a' + 10;
		else if (key >= 'A' && key <= 'F') st->Color = key - 'A' + 10;
		return true;
	}
	if (edit) {
		EditorView_MoveCursor(v, dx * st->Step, dy * st->Step);
	}
	else {
		int step = 16 * 100 / v->Zoom; // 16 screen pixels
		EditorView_Pan(v, dx * step, dy * step);
	}
	return true;
}

void Editor_Run(Image *startup, Image *notch, Image *netNotch) {
	EditorState st;
	memset(&st, 0, sizeof(st));
	st.Step = 1;
	st.Images[0] = startup;
	st.Images[1] = notch;
	st.Images[2] = netNotch;
	st.Colors = startup->Palette;
	st.Composed = (unsigned char*)malloc(640 * 480);
	if (!st.Composed || !st.Colors) {
		free(st.Composed);
		MT2D_MessageBox("ERROR: could not start the editor.");
		return;
	}
	int areaY = RowY(HeaderRows);
	for (int tab = 0; tab < EDITOR_TAB_COUNT; tab++) {
		const Image *img = tab == EDITOR_TAB_PREVIEW ? startup : st.Images[tab];
		st.Available[tab] = img != 0;
		if (img) {
			EditorView_Init(&st.Views[tab], img->Width, img->Height, 0, areaY, ColX(PanelCol), ScreenH - areaY);
		}
	}
	// The preview starts with the loading bar in view.
	{
		int x, y, count, vw, vh;
		Hexen_NotchLayout(notch ? notch->Width : 16, &x, &y, &count);
		EditorView_Visible(&st.Views[EDITOR_TAB_PREVIEW], &vw, &vh);
		EditorView_Pan(&st.Views[EDITOR_TAB_PREVIEW], x - 8, y - vh / 2);
		st.Frames = 0;
		for (int i = 1; i < 3; i++) {
			if (st.Images[i]) {
				Hexen_NotchLayout(st.Images[i]->Width, &x, &y, &count);
				if (count > st.Frames) st.Frames = count;
			}
		}
	}
	for (int i = 0; i < 16; i++) {
		st.Swatches[i] = MakeSwatch(i, st.Colors);
	}
	Preview_SetScreenPalette(st.Colors);
	// drop the key of the message box that was just answered
	while (MT2D_Keyboard_touched()) {
		MT2D_Keyboard_keytouched();
	}

	for (;;) {
		DrawFrame(&st);
		int key;
		if (st.Tab == EDITOR_TAB_PREVIEW) {
			key = ReadKeyWithin(st.Frame >= st.Frames ? PreviewHold : PreviewDelay);
			if (key < 0) {
				st.Frame = st.Frame >= st.Frames ? 0 : st.Frame + 1;
				continue;
			}
		}
		else {
			key = ReadKey();
		}
		if (!HandleKey(&st, key)) {
			if (st.Modified[0] || st.Modified[1] || st.Modified[2]) {
				ClearScreen(&st);
				DrawLayout(&st);
				if (MT2D_MessageBox_With_Result("EDITOR", "Save the changes before leaving?", "Yes", "No") == 1) {
					Save(&st);
				}
			}
			break;
		}
	}

	ClearScreen(&st);
	for (int i = 0; i < 16; i++) {
		if (st.Swatches[i]) Sprite_Delete(st.Swatches[i]);
	}
	free(st.Composed);
	Preview_SetScreenPalette(0);
	screen_reset();
}

// Why the editor can not open, or 0 when it can.
static const char *Unavailable(const Image *startup) {
	if (!Preview_Available()) {
		return "The editor needs a build that draws images: SDL (-DMT2D_SDL=ON), Sixel (-DMT2D_TERMINAL_GRAPHICS=ON) or MS-DOS VGA (-DMT2D_DOS_VGA=ON).";
	}
	if (!startup || startup->Width != 640 || startup->Height != 480) {
		return "The editor needs a 640x480 STARTUP image: it holds the palette of every lump.";
	}
	return 0;
}

void Editor_Open(Image *startup, Image *notch, Image *netNotch) {
	const char *why = Unavailable(startup);
	if (why) {
		MT2D_MessageBox((char*)why);
		return;
	}
	// Only notches indexed with this STARTUP palette (Convert_Files gives them all the same one).
	if (notch && notch->Palette != startup->Palette) notch = 0;
	if (netNotch && netNotch->Palette != startup->Palette) netNotch = 0;
	Editor_Run(startup, notch, netNotch);
}

void Editor_Offer(Image *startup, Image *notch, Image *netNotch) {
	if (Unavailable(startup)) {
		return;
	}
	if (MT2D_MessageBox_With_Result("EDITOR", "Do you want to edit the converted images?", "Yes", "No") == 1) {
		Editor_Open(startup, notch, netNotch);
	}
}
