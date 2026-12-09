#pragma once
#include "Pixel.h"
#include <MT2D/ObjectCore/SprRaw.h>

// Drawing the images on the MT2D screen, for the editor (Editor.cpp).

// True when the MT2D backend can draw images (SDL window, Sixel terminal or MS-DOS VGA mode). The other calls are
// valid once it returned true.
bool Preview_Available();

// True when image sprites take RGBA cells (SDL), false when they take palette indexes (MS-DOS VGA, Sixel).
bool Preview_IsRgba();
// Gives the screen the 16 colors of the image (palette index backends only), 0 puts the default back.
void Preview_SetScreenPalette(const Pixel *colors);
// Sets cell i of raw to the image color index (0..15), colors being the 16 colors of the image.
void Preview_SetCell(MT2D_SpriteRaw *raw, int i, int index, const Pixel *colors);
// Sets cell i of raw to the white or black of the text, always on the screen palette.
void Preview_SetTextColorCell(MT2D_SpriteRaw *raw, int i, bool white);
