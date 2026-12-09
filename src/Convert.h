#pragma once
#include "Image.h"

// The lumps made from a set of images: the last image of each size, 0 when there was none.
struct HexenLumpSet {
	Image *Startup;  // 640x480 -> STARTUP.DAT
	Image *Notch;    // 16x23   -> NOTCH.DAT
	Image *NetNotch; // 4x16    -> NETNOTCH.DAT
};

// Converts the images and writes their lumps into the current directory, for the command line and the interactive
// mode alike. The 640x480 image gives the palette of every lump, whatever its place in the list; without one the
// palette is all zero (the user is warned). The steps are drawn on the screen (PART 1 - 4).
// Returns false, after a message box saying why, when an image can not be loaded, has a size that is not a lump or
// the 640x480 one has more than 16 colors: then nothing is written.
bool Convert_Files(char **paths, int count, HexenLumpSet *out);

// The message box shown after a successful Convert_Files: which files were written.
void Convert_ShowDone(const HexenLumpSet *lumps);
