#pragma once
#include "Pixel.h"

// Color reduction for a TITLE image with more than 16 colors: a 16 color palette chosen from the images, and the
// mapping of each image to it, with or without dithering. Plain code without MT2D calls, so the tests can run it.

// Hexen stores 6 bits per component (0..63). Every palette color made here is one of those, kept in memory as 8 bits
// the way the editor does: (v << 2) | (v >> 4).
static const int QuantizeColors = 16;

// One image given to Quantize_Palette: Width * Height pixels, each counted Weight times.
struct QuantizeSource {
	const Pixel *Pixels;
	int Width, Height;
	int Weight;
};

// Chooses QuantizeColors colors for the images: median cut, then a few k-means passes, all of it on 6 bit colors so no
// two entries end up as the same stored color. The entries are all different, also when the images have fewer colors
// than that (the spare entries get colors the images do not use). out gets QuantizeColors colors.
void Quantize_Palette(const QuantizeSource *sources, int count, Pixel *out);

// The difference between two colors as the eye sees it, more or less ("redmean" weighted RGB). 0 for the same color.
int Quantize_Distance(const Pixel *a, const Pixel *b);

// The index of the color of palette (QuantizeColors entries) nearest to c, the first one on a tie.
int Quantize_NearestDirect(const Pixel *palette, const Pixel *c);

// The nearest palette index for every 6 bit color (64 * 64 * 64 bytes, filled the first time each color is looked up),
// so the mapping does not search the palette per pixel. A color is looked up as its 6 bit value, as Hexen stores it.
struct QuantizeLookup;
QuantizeLookup *QuantizeLookup_Create(const Pixel *palette);
void QuantizeLookup_Free(QuantizeLookup *lookup);
int QuantizeLookup_Nearest(const QuantizeLookup *lookup, int r, int g, int b); // 0..255 components

// How the pixels get their palette index.
enum DitherMode {
	DITHER_FLOYD,   // Floyd-Steinberg error diffusion
	DITHER_ORDERED, // Bayer matrix
	DITHER_NONE,    // the nearest color
	DITHER_MODE_COUNT
};

struct DitherSettings {
	DitherMode Mode;
	// DITHER_FLOYD
	bool Serpentine;    // every other row right to left
	int ErrorStrength;  // percent of the error passed on, 50..100
	// DITHER_ORDERED
	int MatrixSize;     // 2, 4 or 8
	int OrderedStrength; // percent, 10..100
};

const char *Dither_ModeName(int mode); // "FLOYD", "ORDERED", "NONE"
void Dither_Defaults(DitherSettings *s, DitherMode mode); // FLOYD: serpentine, 80%. ORDERED: 4x4, 60%.

// Maps width * height pixels to indexes of palette (QuantizeColors entries) into out. lookup may be 0 (it is then made
// and freed here). The same input always gives the same output.
void Quantize_Map(const Pixel *pixels, int width, int height, const Pixel *palette, const QuantizeLookup *lookup,
	const DitherSettings *settings, unsigned char *out);

// How many different colors the pixels have, counting at most limit + 1.
int Quantize_CountColors(const Pixel *pixels, int count, int limit);
