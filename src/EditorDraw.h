#pragma once
#include <MT2D/MT2D_Terminal_Define.h>
#include <MT2D/ObjectCore/Sprites.h>
#include "EditorModel.h"
#include "Pixel.h"

// What the editor (Editor.cpp) and the DITHER picker (DitherPicker.cpp) draw the same way: the layout of the screen
// (header, image area, right panel), the image of a view and the color squares of the panel.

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

inline int RowY(int row) { return row * ScreenH / ScreenRows; }
inline int ColX(int col) { return col * ScreenW / MAX_HOR; }

// Layout: the header takes the first rows, the panel the columns from PanelCol on, the image gets the rest. The panel is
// as narrow as 3 colors per row allow (5 columns each, the '>' of the current one before its '['), so the image gets
// as much of the screen as it can.
static const int HeaderRows = 3;
static const int PaletteColumns = 3;
static const int PanelText = MAX_HOR - 1 - PaletteColumns * 5;
static const int PanelCol = PanelText - 2;

// Text on the main window.
void Draw_Text(const char *s, int row, int col);

// The header box and the panel box, empty.
void Draw_Frames();

// The "[  ]" of palette slot i when the 16 colors start at row firstRow (each one under its hex digit).
void Draw_SlotCell(int firstRow, int i, int *row, int *col);
// The hex digits and the "[  ]" of the 16 colors, a '>' before current (-1: none).
void Draw_PaletteText(int firstRow, int current);

// The square of palette color index, the size of the inside of a "[  ]".
Sprite *Draw_MakeSwatch(int index, const Pixel *colors);
// Draws a swatch inside the "[  ]" whose '[' is at (row, col). swatch may be 0.
void Draw_RenderSwatch(Sprite *swatch, int row, int col);

// The part of the image in view, at (*sx,*sy) on the screen: indexes into colors, or, when rgb is not 0 and the backend
// takes RGBA cells, the rgb pixels themselves. 0 when nothing is in view.
Sprite *Draw_MakeViewSprite(const EditorView *v, const unsigned char *indexes, const Pixel *colors, const Pixel *rgb,
	int *sx, int *sy);

// The RGB dialog of palette color c (X in the editor and the DITHER picker): Up/Down pick a component, Left/Right change
// it by *step (Z: 1 or 10), 0..63 as Hexen stores it. pal[c] changes as the values do; ENTER keeps it, ESC puts the old
// color back. Returns true when pal[c] was kept with another color.
struct ColorDialogHooks {
	void *Ctx;
	// pal[c] changed (also back to the old color): clear the screen, remake what shows the color.
	void (*Changed)(void *ctx, int c);
	// draws the screen behind the dialog, without clearing it or drawing the window
	void (*DrawBehind)(void *ctx);
	// the swatch of color c
	Sprite *(*Swatch)(void *ctx, int c);
};
// The dialog takes the rows row .. row + ColorDialogRows - 1, from column 6.
static const int ColorDialogRows = 8;
bool Draw_ColorDialog(Pixel *pal, int c, int *step, const ColorDialogHooks *hooks, int row);

// A box with the lines of text and "Press any key.", over whatever is drawn already; waits for a key.
void Draw_HelpBox(const char *const *lines, int count);

// A key, an arrow key as 256 + its code (it comes as two values, see MT2D_Keyboard.h).
int Draw_ReadKey();
