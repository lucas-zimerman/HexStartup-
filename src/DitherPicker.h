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
//   | (I J K L: move the view, + / -: zoom)                 | zoom           |
//   |                                                       | O original     |
//   |                                                       | the 16 colors  |
//   |                                                       | H Help, X edit |
//   +-------------------------------------------------------+----------------+
//
// title is width * height pixels, palette the QuantizeColors colors chosen for it: 0-9 A-F pick one, X changes its RGB
// (its pixels show the new color at once, the image is mapped again when the dialog closes), R puts the computed palette
// back. The palette is changed in place, and put back when the user leaves with ESC (then it returns false). settings
// comes in with the starting choice and goes out with the one taken. When the backend can not draw images
// (Preview_Available) nothing is shown and nothing changes.
// Its type is Convert_DitherPicker (Convert.h).
bool DitherPicker_Run(const Pixel *title, int width, int height, Pixel *palette, DitherSettings *settings);
