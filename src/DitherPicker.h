#pragma once
#include "Pixel.h"
#include "Quantize.h"

// The DITHER picker: shown before the editor when the TITLE has more than 16 colors, so the user can see how it looks
// with the 16 colors chosen for it and pick how its pixels are mapped to them. Same layout as the editor (Editor.h).
//
//   +- header: the modes, TAB goes to the next one ---------------------------+
//   | [FLOYD]  ORDERED   NONE                    TAB mode  ENTER use  ESC ... |
//   +-------------------------------------------------------+-- panel -------+
//   | the TITLE mapped with these settings                  | the settings   |
//   | (W A S D: move the view, + / -: zoom)                 | zoom           |
//   |                                                       | O original     |
//   |                                                       | the 16 colors  |
//   +-------------------------------------------------------+----------------+
//
// title is width * height pixels, palette the QuantizeColors colors chosen for it. settings comes in with the starting
// choice and goes out with the one taken. Returns false when the user leaves with ESC. When the backend can not draw
// images (Preview_Available) nothing is shown and settings is kept as it is.
// Its type is Convert_DitherPicker (Convert.h).
bool DitherPicker_Run(const Pixel *title, int width, int height, const Pixel *palette, DitherSettings *settings);
