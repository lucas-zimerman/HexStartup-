#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <MT2D/MT2D.h>
#include <MT2D/MT2D_Display.h>
#include <MT2D/MessageBox/MT2D_MessageBox.h>
#include "Convert.h"
#include "Hexen.h"

extern char str_buffer[200];

enum LumpKind { LUMP_NONE = -1, LUMP_STARTUP, LUMP_NOTCH, LUMP_NETNOTCH };

static const char *LumpFile[3] = { "STARTUP.DAT", "NOTCH.DAT", "NETNOTCH.DAT" };

static LumpKind KindOf(const Image *img) {
	if (img->Width == 640 && img->Height == 480) return LUMP_STARTUP;
	if (img->Width == 16 && img->Height == 23) return LUMP_NOTCH;
	if (img->Width == 4 && img->Height == 16) return LUMP_NETNOTCH;
	return LUMP_NONE;
}

// The step lines drawn so far: the picker takes the whole screen, they are drawn again after it.
static char StepText[4][80];

static void Step(const char *text, int row) {
	snprintf(StepText[row], sizeof(StepText[row]), "%s", text);
	insert_string_on_display((char*)text, row, 0, DISPLAY_WINDOW1);
	MT2D_Draw_Window(DISPLAY_WINDOW1);
}

static void StepResult(const char *text, int row, int col) {
	size_t len = strlen(StepText[row]);
	if ((size_t)col < sizeof(StepText[row]) - 1) {
		while (len < (size_t)col) StepText[row][len++] = ' ';
		snprintf(StepText[row] + col, sizeof(StepText[row]) - col, "%s", text);
	}
	insert_string_on_display((char*)text, row, col, DISPLAY_WINDOW1);
	MT2D_Draw_Window(DISPLAY_WINDOW1);
}

static void RedrawSteps(int rows) {
	for (int row = 0; row < rows; row++) {
		insert_string_on_display(StepText[row], row, 0, DISPLAY_WINDOW1);
	}
	MT2D_Draw_Window(DISPLAY_WINDOW1);
}

// The pixels of an image as RGB, 0 when there is no memory.
static Pixel *ReadPixels(Image *img) {
	int n = (int)(img->Width * img->Height);
	Pixel *px = (Pixel*)malloc(n * sizeof(Pixel));
	if (px) {
		for (int i = 0; i < n; i++) Image_GetPixel(img, i, &px[i]);
	}
	return px;
}

// How many pixels of image got a palette color other than their own.
static int CountChangedColors(Image *image, const Image *lump) {
	const unsigned char *indexes = (const unsigned char*)lump->ImagePointer;
	int n = (int)(image->Width * image->Height), changed = 0;
	for (int i = 0; i < n; i++) {
		Pixel p;
		Image_GetPixel(image, i, &p);
		const Pixel &c = lump->Palette[indexes[i]];
		if (p.red != c.red || p.green != c.green || p.blue != c.blue) changed++;
	}
	return changed;
}

// A notch pixel counts as this many TITLE pixels when the palette is chosen: the notches are small but they are drawn
// with the TITLE palette too, so their colors should get a slot.
static const int NotchWeight = 64;

// PART 2 and 3 for a TITLE with more than 16 colors. Returns false when the picker was cancelled or memory ran out.
static bool ConvertReduced(Image **images, int count, int startup, const ConvertOptions *options, Image **lumps) {
	bool ok = true;
	Pixel **pixels = (Pixel**)calloc(count, sizeof(Pixel*));
	QuantizeSource *sources = (QuantizeSource*)calloc(count, sizeof(QuantizeSource));
	Pixel *palette = (Pixel*)malloc(QuantizeColors * sizeof(Pixel)); // kept: the lumps and the editor use it
	ok = pixels && sources && palette;
	for (int i = 0; i < count && ok; i++) {
		pixels[i] = ReadPixels(images[i]);
		ok = pixels[i] != 0;
		sources[i].Pixels = pixels[i];
		sources[i].Width = (int)images[i]->Width;
		sources[i].Height = (int)images[i]->Height;
		sources[i].Weight = KindOf(images[i]) == LUMP_STARTUP ? (i == startup ? 1 : 0) : NotchWeight;
	}
	if (ok) {
		Quantize_Palette(sources, count, palette);
		StepResult("REDUCED TO 16", 1, 27);
	}
	else {
		StepResult("FAILED", 1, 27);
		MT2D_MessageBox("ERROR: not enough memory to reduce the colors of the TITLE image.");
	}

	DitherSettings settings;
	if (ok) {
		if (options && options->Dither) {
			settings = *options->Dither;
		}
		else {
			Dither_Defaults(&settings, DITHER_FLOYD);
			if (options && options->Pick) {
				Image *t = images[startup];
				ok = options->Pick(pixels[startup], (int)t->Width, (int)t->Height, palette, &settings);
				RedrawSteps(2);
			}
		}
	}

	if (ok) {
		Step("PART 3 - CREATING INDEXED IMAGES:", 2);
		DitherSettings nearest;
		Dither_Defaults(&nearest, DITHER_NONE);
		QuantizeLookup *lookup = QuantizeLookup_Create(palette);
		for (int i = 0; i < count && ok; i++) {
			int w = (int)images[i]->Width, h = (int)images[i]->Height;
			unsigned char *indexes = (unsigned char*)malloc(w * h);
			if (!indexes || !lookup) {
				free(indexes);
				ok = false;
				break;
			}
			// the notches with the nearest colors: dithering a 16x23 image only adds noise
			Quantize_Map(pixels[i], w, h, palette, lookup, KindOf(images[i]) == LUMP_STARTUP ? &settings : &nearest,
				indexes);
			lumps[i] = Hexen_CreateIndexedImage(w, h, indexes, palette);
		}
		QuantizeLookup_Free(lookup);
		StepResult(ok ? "OK" : "FAILED", 2, 34);
		if (!ok) MT2D_MessageBox("ERROR: the images could not be converted.");
	}
	if (!ok) {
		for (int i = 0; i < count; i++) {
			if (lumps[i]) {
				free(lumps[i]->ImagePointer);
				free(lumps[i]);
				lumps[i] = 0;
			}
		}
		free(palette);
	}
	for (int i = 0; pixels && i < count; i++) free(pixels[i]);
	free(pixels);
	free(sources);
	return ok;
}

bool Convert_Images(char **paths, int count, HexenLumpSet *out, const ConvertOptions *options) {
	out->Startup = out->Notch = out->NetNotch = 0;
	memset(StepText, 0, sizeof(StepText));
	if (count <= 0) {
		return false;
	}

	sprintf(str_buffer, "PART 1 - LOADING %d IMAGE%s:", count, count == 1 ? "" : "S");
	Step(str_buffer, 0);
	int col = (int)strlen(str_buffer) + 1;
	Image **images = (Image**)calloc(count, sizeof(Image*));
	if (!images) {
		return false;
	}
	bool ok = true;
	for (int i = 0; i < count && ok; i++) {
		images[i] = Image_Load(paths[i]); // the loader says why when it fails
		if (!images[i]) {
			ok = false;
		}
		else if (KindOf(images[i]) == LUMP_NONE) {
			snprintf(str_buffer, sizeof(str_buffer), "ERROR: file %s has a non standard size (%ux%u). The sizes are 640x480 "
				"(STARTUP), 16x23 (NOTCH) and 4x16 (NETNOTCH).", paths[i], images[i]->Width, images[i]->Height);
			MT2D_MessageBox(str_buffer);
			ok = false;
		}
	}
	StepResult(ok ? "OK" : "FAILED", 0, col);

	// PART 2: the palette of the STARTUP image, the first one when there are several.
	Image **lumps = ok ? (Image**)calloc(count, sizeof(Image*)) : 0;
	if (ok && !lumps) ok = false;
	if (ok) {
		Step("PART 2 - CREATING PALETTE:", 1);
		int startup = -1;
		for (int i = 0; i < count && startup < 0; i++) {
			if (KindOf(images[i]) == LUMP_STARTUP) startup = i;
		}
		bool reduce = false;
		if (startup >= 0) {
			Pixel *px = ReadPixels(images[startup]);
			reduce = px && Quantize_CountColors(px, 640 * 480, 16) > 16;
			free(px);
		}
		if (reduce) {
			// More than 16 colors: a palette is chosen, then the picker (or options) says how to map it.
			ok = ConvertReduced(images, count, startup, options, lumps);
		}
		else {
			// At most 16 colors (or no TITLE): the exact colors, as they come.
			Pixel *palette = 0;
			if (startup >= 0) {
				palette = Image_GetPalette(images[startup], 16);
				ok = palette != 0;
				StepResult(ok ? "OK" : "FAILED", 1, 27);
			}
			else {
				StepResult("NO STARTUP IMAGE", 1, 27);
				MT2D_MessageBox("WARNING!: no STARTUP image found, you need this file in order to generate the palette for NOTCH "
					"and NETNOTCH. The files are going to be saved but with all palette set to zero.");
			}
			// PART 3: every image to palette indexes.
			if (ok) {
				Step("PART 3 - CREATING INDEXED IMAGES:", 2);
				for (int i = 0; i < count; i++) {
					lumps[i] = Image_ImageConvert(images[i], palette, TYPE_Planar /* or 4 bit bitmap, picked by the size */);
					if (!lumps[i]) ok = false;
				}
				StepResult(ok ? "OK" : "FAILED", 2, 34);
				if (!ok) MT2D_MessageBox("ERROR: the images could not be converted.");
				// The notches have no palette of their own: say so when their colors are not the STARTUP ones. Only the
				// images that are saved (the last of each size) count.
				for (int i = 0; i < count && ok && palette; i++) {
					LumpKind kind = KindOf(images[i]);
					bool replaced = false;
					for (int j = i + 1; j < count; j++) replaced = replaced || KindOf(images[j]) == kind;
					if (kind == LUMP_STARTUP || replaced) continue;
					int changed = CountChangedColors(images[i], lumps[i]);
					if (changed) {
						snprintf(str_buffer, sizeof(str_buffer), "WARNING!: %d pixel%s of %s %s not in the STARTUP palette, "
							"the nearest colors were used.", changed, changed == 1 ? "" : "s", LumpFile[kind],
							changed == 1 ? "uses a color" : "use colors");
						MT2D_MessageBox(str_buffer);
					}
				}
			}
		}
	}

	// The last image of each size wins.
	if (ok) {
		Image **slot[3] = { &out->Startup, &out->Notch, &out->NetNotch };
		for (int i = 0; i < count; i++) {
			*slot[KindOf(lumps[i])] = lumps[i];
		}
	}
	// The loaded images are kept, as the lumps (and the editor) may point into them (the palette).
	free(lumps);
	free(images);
	return ok;
}

bool Convert_Save(const HexenLumpSet *lumps) {
	Step("PART 4 - GENERATING HEXEN LUMPS:", 3);
	Image *slot[3] = { lumps->Startup, lumps->Notch, lumps->NetNotch };
	bool ok = true;
	for (int k = 0; k < 3 && ok; k++) {
		if (slot[k] && !Image_Save(slot[k], (char*)LumpFile[k])) {
			ok = false; // Image_Save said why
		}
	}
	StepResult(ok ? "OK" : "FAILED", 3, 33);
	return ok;
}

bool Convert_Files(char **paths, int count, HexenLumpSet *out, const ConvertOptions *options) {
	return Convert_Images(paths, count, out, options) && Convert_Save(out);
}

void Convert_ShowDone(const HexenLumpSet *lumps) {
	const Image *made[3] = { lumps->Startup, lumps->Notch, lumps->NetNotch };
	strcpy(str_buffer, "All the files were converted. Saved:");
	for (int k = 0; k < 3; k++) {
		if (made[k]) {
			strcat(str_buffer, " ");
			strcat(str_buffer, LumpFile[k]);
		}
	}
	MT2D_MessageBox(str_buffer);
}
