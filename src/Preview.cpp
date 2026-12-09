#include <string.h>

#include <MT2D/MT2D.h>
#include <MT2D/MT2D_Settings.h>
#include <MT2D/ObjectCore/Sprites.h>
#include "Preview.h"

// Image sprites exist only on some backends (SDL window, Sixel terminal, MS-DOS VGA) and they take different raw formats:
// RGBA cells on SDL, palette indexes on Sixel and VGA. MT2D_Sprite_Create_From_Raw says which one fits by returning NULL,
// so nothing here depends on the platform.
static bool g_rgba = false;

bool Preview_Available() {
	static int available = -1;
	if (available < 0) {
		available = 0;
		for (int rgba = 1; rgba >= 0 && !available; rgba--) {
			MT2D_SpriteRaw *raw = MT2D_SpriteRaw_Create(1, 1, rgba != 0);
			Sprite *s = raw ? MT2D_Sprite_Create_From_Raw(raw, true, 0, 0) : 0;
			MT2D_SpriteRaw_Free(raw);
			if (s) {
				Sprite_Delete(s);
				g_rgba = rgba != 0;
				available = 1;
			}
		}
	}
	return available == 1;
}

// With index cells the screen has one palette. Index 0 is transparent and 16 / 31 are the text colors (black and
// white), so the 16 colors of the image go to these entries. Nothing happens on RGBA backends (MT2D_UNSUPPORTED).
static const int FirstColor = 100;

bool Preview_IsRgba() {
	return g_rgba;
}

void Preview_SetScreenPalette(const Pixel *colors) {
	int argv[1 + 256];
	memset(argv, 0, sizeof(argv));
	argv[0] = MT2D_SET_PALETTE;
	argv[1 + 16] = 0x000000;
	argv[1 + 31] = 0xFFFFFF;
	if (colors) {
		for (int i = 0; i < 16; i++) {
			argv[1 + FirstColor + i] = (colors[i].red << 16) | (colors[i].green << 8) | colors[i].blue;
		}
	}
	MT2D_Set_Settings_Argv(1 + 256, argv);
}

void Preview_SetCell(MT2D_SpriteRaw *raw, int i, int index, const Pixel *colors) {
	if (raw->IsRgba) {
		const Pixel *c = &colors[index & 15];
		raw->Data.Rgba[i].R = c->red;
		raw->Data.Rgba[i].G = c->green;
		raw->Data.Rgba[i].B = c->blue;
		raw->Data.Rgba[i].A = 255;
	}
	else {
		raw->Data.Cells[i] = (unsigned char)(FirstColor + (index & 15));
	}
}

void Preview_SetTextColorCell(MT2D_SpriteRaw *raw, int i, bool white) {
	if (raw->IsRgba) {
		unsigned char v = white ? 255 : 0;
		raw->Data.Rgba[i].R = raw->Data.Rgba[i].G = raw->Data.Rgba[i].B = v;
		raw->Data.Rgba[i].A = 255;
	}
	else {
		raw->Data.Cells[i] = (unsigned char)(white ? 31 : 16);
	}
}
