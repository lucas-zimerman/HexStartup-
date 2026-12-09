#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <MT2D/MT2D.h>
#include <MT2D/MT2D_Display.h>
#include <MT2D/MessageBox/MT2D_MessageBox.h>
#include "Convert.h"

extern char str_buffer[200];

enum LumpKind { LUMP_NONE = -1, LUMP_STARTUP, LUMP_NOTCH, LUMP_NETNOTCH };

static const char *LumpFile[3] = { "STARTUP.DAT", "NOTCH.DAT", "NETNOTCH.DAT" };

static LumpKind KindOf(const Image *img) {
	if (img->Width == 640 && img->Height == 480) return LUMP_STARTUP;
	if (img->Width == 16 && img->Height == 23) return LUMP_NOTCH;
	if (img->Width == 4 && img->Height == 16) return LUMP_NETNOTCH;
	return LUMP_NONE;
}

static void Step(const char *text, int row) {
	insert_string_on_display((char*)text, row, 0, DISPLAY_WINDOW1);
	MT2D_Draw_Window(DISPLAY_WINDOW1);
}

static void StepResult(const char *text, int row, int col) {
	insert_string_on_display((char*)text, row, col, DISPLAY_WINDOW1);
	MT2D_Draw_Window(DISPLAY_WINDOW1);
}

bool Convert_Files(char **paths, int count, HexenLumpSet *out) {
	out->Startup = out->Notch = out->NetNotch = 0;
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
	Pixel *palette = 0;
	if (ok) {
		Step("PART 2 - CREATING PALETTE:", 1);
		int startup = -1;
		for (int i = 0; i < count && startup < 0; i++) {
			if (KindOf(images[i]) == LUMP_STARTUP) startup = i;
		}
		if (startup >= 0) {
			palette = Image_GetPalette(images[startup], 16); // says why when it fails (more than 16 colors)
			ok = palette != 0;
			StepResult(ok ? "OK" : "FAILED", 1, 27);
		}
		else {
			StepResult("NO STARTUP IMAGE", 1, 27);
			MT2D_MessageBox("WARNING!: no STARTUP image found, you need this file in order to generate the palette for NOTCH "
				"and NETNOTCH. The files are going to be saved but with all palette set to zero.");
		}
	}

	// PART 3: every image to palette indexes.
	Image **lumps = ok ? (Image**)calloc(count, sizeof(Image*)) : 0;
	if (ok) {
		Step("PART 3 - CREATING INDEXED IMAGES:", 2);
		for (int i = 0; i < count && lumps; i++) {
			lumps[i] = Image_ImageConvert(images[i], palette, TYPE_Planar /* or 4 bit bitmap, picked by the size */);
			if (!lumps[i]) ok = false;
		}
		if (!lumps) ok = false;
		StepResult(ok ? "OK" : "FAILED", 2, 34);
		if (!ok) MT2D_MessageBox("ERROR: the images could not be converted.");
	}

	// PART 4: the lumps, the last image of each size wins.
	if (ok) {
		Step("PART 4 - GENERATING HEXEN LUMPS:", 3);
		Image **slot[3] = { &out->Startup, &out->Notch, &out->NetNotch };
		for (int i = 0; i < count; i++) {
			*slot[KindOf(lumps[i])] = lumps[i];
		}
		for (int k = 0; k < 3 && ok; k++) {
			if (*slot[k] && !Image_Save(*slot[k], (char*)LumpFile[k])) {
				ok = false; // Image_Save said why
			}
		}
		StepResult(ok ? "OK" : "FAILED", 3, 33);
	}
	// The loaded images are kept, as the lumps (and the editor) may point into them (the palette).
	free(lumps);
	free(images);
	return ok;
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
