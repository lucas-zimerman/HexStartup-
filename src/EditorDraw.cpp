#include <stdio.h>

#include <MT2D/MT2D.h>
#include <MT2D/MT2D_Display.h>
#include <MT2D/MT2D_Keyboard.h>
#include <MT2D/MT2D_Layout.h>
#include "EditorDraw.h"
#include "Preview.h"

void Draw_Text(const char *s, int row, int col) {
	insert_string_on_display((char*)s, row, col, DISPLAY_WINDOW1);
}

void Draw_Frames() {
	MT2D_Create_Window_Layout(0, 0, MAX_HOR - 1, HeaderRows - 1, false, false, false, ' ', DISPLAY_WINDOW1);
	MT2D_Create_Window_Layout(PanelCol, HeaderRows, MAX_HOR - 1 - PanelCol, ScreenRows - 1 - HeaderRows, false, false, false,
		' ', DISPLAY_WINDOW1);
}

void Draw_SlotCell(int firstRow, int i, int *row, int *col) {
	*row = firstRow + (i / PaletteColumns) * 2;
	*col = PanelText + (i % PaletteColumns) * 5;
}

void Draw_PaletteText(int firstRow, int current) {
	char buf[8];
	for (int i = 0; i < 16; i++) {
		int row, c;
		Draw_SlotCell(firstRow, i, &row, &c);
		snprintf(buf, sizeof(buf), "%X", i);
		Draw_Text(buf, row - 1, c + 1);
		Draw_Text("[  ]", row, c);
		if (i == current) Draw_Text(">", row, c - 1);
	}
}

Sprite *Draw_MakeSwatch(int index, const Pixel *colors) {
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

void Draw_RenderSwatch(Sprite *swatch, int row, int col) {
	if (swatch) {
		Sprite_Render_on_Window(swatch, DISPLAY_WINDOW1, ColX(col + 1), RowY(row) + 1);
	}
}

// SDL and Sixel stretch an image sprite to the size it is drawn at (ScaleX/ScaleY), the MS-DOS VGA screen draws it at its
// real size. Where sprites stretch, the view is made of the image pixels themselves and the backend scales it to the
// window: a zoomed out image keeps its detail on a window larger than 320x240. On VGA it is made at the screen size.
#if defined(MSDOS_USE_GRAPHICS)
static const bool SpritesStretch = false;
#else
static const bool SpritesStretch = true;
#endif

Sprite *Draw_MakeViewSprite(const EditorView *v, const unsigned char *indexes, const Pixel *colors, const Pixel *rgb,
	int *sx, int *sy) {
	int w, h, vw, vh;
	EditorView_ScreenRect(v, sx, sy, &w, &h);
	EditorView_Visible(v, &vw, &vh);
	if (w <= 0 || h <= 0) return 0;
	// raw cell (x,y) shows image pixel (ViewX + x * 100 / zoom, ...), or the pixel itself when the sprite stretches
	int rw = SpritesStretch ? vw : w, rh = SpritesStretch ? vh : h;
	int scale = SpritesStretch ? 100 : v->Zoom;
	MT2D_SpriteRaw *raw = MT2D_SpriteRaw_Create(rw, rh, Preview_IsRgba());
	if (!raw) return 0;
	bool direct = rgb && raw->IsRgba;
	for (int y = 0; y < rh; y++) {
		int iy = v->ViewY + y * 100 / scale;
		if (iy >= v->ImageH) iy = v->ImageH - 1;
		int line = iy * v->ImageW;
		for (int x = 0; x < rw; x++) {
			int ix = v->ViewX + x * 100 / scale;
			if (ix >= v->ImageW) ix = v->ImageW - 1;
			int cell = y * rw + x;
			if (direct) {
				const Pixel &p = rgb[line + ix];
				raw->Data.Rgba[cell].R = p.red;
				raw->Data.Rgba[cell].G = p.green;
				raw->Data.Rgba[cell].B = p.blue;
				raw->Data.Rgba[cell].A = 255;
			}
			else {
				Preview_SetCell(raw, cell, indexes[line + ix], colors);
			}
		}
	}
	Sprite *s = MT2D_Sprite_Create_From_Raw(raw, true, w, h);
	MT2D_SpriteRaw_Free(raw);
	return s;
}

int Draw_ReadKey() {
	int key = MT2D_Keyboard_keytouched();
	if (key == arrow_key_pressed) {
		return 256 + MT2D_Keyboard_keytouched();
	}
	return key;
}
