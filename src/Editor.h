#pragma once
#include "Image.h"

// Pixel editor of the converted lumps (palette indexes), on the backends that can draw images (see Preview_Available).
//
//   +- header (3 rows): the views, TAB goes to the next one -----------------+
//   | [TITLE]  NOTCH  NETNOTCH  PREVIEW                                       |
//   +-------------------------------------------------------+-- panel ------+
//   | the image of the view, trimmed to this area           | current color  |
//   | (arrows: move the cursor, the view follows it)        | cursor X / Y   |
//   |                                                       | the 16 colors  |
//   |                                                       | H Help, TAB    |
//   +-------------------------------------------------------+----------------+
//
// startup is required (it holds the palette), notch and netNotch are optional (0): their views are not shown. The edits
// change the images themselves and S writes them to STARTUP.DAT / NOTCH.DAT / NETNOTCH.DAT in the current directory.

// Asks whether to open the editor and runs it, when it can: a STARTUP image and a backend that draws images.
// Nothing is shown when it can not.
void Editor_Offer(Image *startup, Image *notch, Image *netNotch);

// Opens the editor without asking (--show-editor). When it can not, a message box says why.
void Editor_Open(Image *startup, Image *notch, Image *netNotch);

void Editor_Run(Image *startup, Image *notch, Image *netNotch);
