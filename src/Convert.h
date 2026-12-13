#pragma once
#include "Image.h"
#include "Quantize.h"

// The lumps made from a set of images: the last image of each size, 0 when there was none.
struct HexenLumpSet {
	Image *Startup;  // 640x480 -> STARTUP.DAT
	Image *Notch;    // 16x23   -> NOTCH.DAT
	Image *NetNotch; // 4x16    -> NETNOTCH.DAT
};

// Asks how to map a TITLE with more than 16 colors to the palette chosen for it (the DITHER picker, DitherPicker.h):
// title is width * height pixels, palette QuantizeColors colors, which the picker may change (the lumps get the changed
// ones). settings comes in with the defaults and goes out with the choice. Returns false when the user cancels.
typedef bool (*Convert_DitherPicker)(const Pixel *title, int width, int height, Pixel *palette,
	DitherSettings *settings);

struct ConvertOptions {
	// How a TITLE with more than 16 colors is mapped. 0: Pick asks, or Floyd-Steinberg when there is no Pick.
	const DitherSettings *Dither;
	Convert_DitherPicker Pick;
};

// Loads the images and makes their lumps in memory (PART 1 - 3), nothing is written. The 640x480 image gives the
// palette of every lump, whatever its place in the list; without one the palette is all zero (the user is warned).
// A TITLE with at most 16 colors keeps them exactly, and a notch color that is not one of them becomes the nearest one
// (the user is warned). One with more gets a 16 color palette chosen from it and the notches
// (Quantize.h), and is mapped to it as options says; the notches are mapped to the nearest colors.
// Returns false, after a message box saying why, when an image can not be loaded or has a size that is not a lump,
// and without one when the picker was cancelled.
bool Convert_Images(char **paths, int count, HexenLumpSet *out, const ConvertOptions *options);

// Writes the lumps into the current directory (PART 4). Returns false, after a message box, when one can not be written.
bool Convert_Save(const HexenLumpSet *lumps);

// Convert_Images then Convert_Save, for the command line and the interactive mode alike. The steps are drawn on the
// screen (PART 1 - 4). options can be 0 (no picker, Floyd-Steinberg).
bool Convert_Files(char **paths, int count, HexenLumpSet *out, const ConvertOptions *options = 0);

// The message box shown after a successful Convert_Files: which files were written.
void Convert_ShowDone(const HexenLumpSet *lumps);
