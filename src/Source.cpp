#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <MT2D/MT2D.h>
#include <MT2D/MT2D_Display.h>
#include <MT2D/MT2D_Keyboard.h>
#include <MT2D/MT2D_System_Calls.h>
#include <MT2D/InputBox/MT2D_InputBox_String.h>
#include <MT2D/MessageBox/MT2D_MessageBox.h>
#include <MT2D/MessageBox/MT2D_MessageBox_With_Result.h>
#include <MT2D/File/MT2D_File.h>
#include "Image.h"
#include "Pixel.h"
#include "Interactive.h"
#include "Help.h"
//#include "PPM.h"
//#include "Hexen.h"

char str_buffer[200];





void screen_reset() {
	MT2D_Clear_Main_Window();
	insert_string_on_display("+++++++++++++++", 20, 60, DISPLAY_WINDOW1);
	insert_string_on_display("+  powered by +", 21, 60, DISPLAY_WINDOW1);
	insert_string_on_display("+ MT2D ENGINE +", 22, 60, DISPLAY_WINDOW1);
	insert_string_on_display("+++++++++++++++", 23, 60, DISPLAY_WINDOW1);
	insert_string_on_display("HexStartup++ v2.0, created by IBM5155", 24, 40, DISPLAY_WINDOW1);
	MT2D_Draw_Window(DISPLAY_WINDOW1);
}


Image *HexenLumps = 0;
Image *Images = 0;
int       ImagesCnt =0;


void SaveHexenLump(int Index) {
	if (HexenLumps[Index].Width * HexenLumps[Index].Height == 640 * 480) {
		Image_Save(&HexenLumps[Index], "STARTUP.DAT");
	}
	else if (HexenLumps[Index].Width * HexenLumps[Index].Height == 16 * 23) {
		Image_Save(&HexenLumps[Index], "NOTCH.DAT");
	}
	else if (HexenLumps[Index].Width * HexenLumps[Index].Height == 4 * 16) {
		Image_Save(&HexenLumps[Index], "NETNOTCH.DAT");
	}
}


// Drawn on the MT2D screen, then waits for a key: the screen goes away on exit (SDL window, MS-DOS VGA, Sixel, and
// the alternate screen ncurses uses on the terminal).
static void ShowHelp(const char *program) {
	static char text[2048];
	Help_Text(text, sizeof(text), program);
	MT2D_Clear_Main_Window();
	int row = 0;
	for (char *line = text; *line && row < MAX_VER - 2; row++) {
		char *end = strchr(line, '\n');
		if (end) {
			*end = '\0';
		}
		insert_string_on_display(line, row, 0, DISPLAY_WINDOW1);
		line = end ? end + 1 : line + strlen(line);
	}
	// Right under the help, not on the last row: an 80x24 terminal does not show row 25.
	insert_string_on_display((char*)"Press any key to exit.", row + 1, 0, DISPLAY_WINDOW1);
	MT2D_Draw_Window(DISPLAY_WINDOW1);
	MT2D_Keyboard_keytouched();
}

/*
void menu() {
	draw
}
*/
int main(int argc, char *argv[]) {
/*  MT2D STUFF*/
	MT2D_Init();
	screen_reset();
	/*  ==========*/
	if (argc == 2 && Help_IsHelpArg(argv[1])) {
		ShowHelp(argv[0]);
	}
	else if (argc == 1) {
		char *PATH = 0;
		MT2D_FILE *test;
		do {
			//PART 1: Get a valid file + PATH in case the file is in a folder other than the one where this software is
			do {
				PATH = MT2D_InputBox_String("type the name of the image file (and the file address if the image is in   another folder) - example 'test.ppm' ,' 'c:/test/img.ppm'");
				test = MT2D_FILE_OPEN(PATH, "rb");
				if (!test) {
					if (MT2D_MessageBox_With_Result("FILE NOT FOUND!", "Do you want to retry or exit?", "try again", "Exit") == 2) {
						exit(1);
					}
					else {
						if (PATH) {
							free(PATH);
						}
						PATH = 0;
					}
				}
				else {
					MT2D_FILE_CLOSE(test);
				}
			} while (!PATH);
			// END PART 1
			GenerateHexenStartup(PATH, 0);
		}while(MT2D_MessageBox_With_Result("MessageBox", "Do you want to load another file?", "Yes", "No") == 1);

	}
	else {
		//lets find the main palette, apply to all the others images and also save as planar or 4bit bitmap
		int i = 1;
		int PaletteLength = 0;
		ImagesCnt = argc - 1;
		sprintf(str_buffer, "PART 1 - LOADING %d IMAGE%s:", argc-1,(argc==2? "" : "S"));
		insert_string_on_display(str_buffer, 0, 0, DISPLAY_WINDOW1);
		MT2D_Draw_Window(DISPLAY_WINDOW1);
		Images = (Image*)malloc(ImagesCnt * sizeof(Image));
		for (i = 1; i < argc; i++) {
			Image *loaded = Image_Load(argv[i]);
			if (!loaded) {
				// the loader already showed why
				insert_string_on_display(" FAILED", 0, 28, DISPLAY_WINDOW1);
				MT2D_Draw_Window(DISPLAY_WINDOW1);
				exit(1);
			}
			Images[i - 1] = *loaded;
			free(loaded);
		}
		insert_string_on_display(" OK", 0, 28, DISPLAY_WINDOW1);
		//if we reach this area, we have an array of valid images.
		insert_string_on_display("PART 2 - CREATING PALETTE:", 1, 0, DISPLAY_WINDOW1);
		for (i = 0; i < ImagesCnt; i++) {
			if (Images[i].Width == 640 && Images[i].Height == 480) {
				palette = Image_GetPalette(&Images[i], 16);
				break;
			}
		}
		if (!palette) {
			insert_string_on_display(" FAILED", 1, 27, DISPLAY_WINDOW1);
			sprintf(str_buffer, "WARNING!: no STARTUP image found, you need this file in order to generate the palette for NOTCH and NETNOTCH. The files are going to be saved but with all palette set to zero.");
			MT2D_MessageBox(str_buffer);
		}
		else {
			insert_string_on_display(" OK", 1, 27, DISPLAY_WINDOW1);
		}
		//if we reach this area, we have a valid palette
		insert_string_on_display("PART 3 - CREATING INDEXED IMAGE:", 2, 0, DISPLAY_WINDOW1);
		MT2D_Draw_Window(DISPLAY_WINDOW1);
		HexenLumps = (Image*)malloc(ImagesCnt * sizeof(Image));
		//apply the palette to all those images
		for (i = 0; i < ImagesCnt; i++) {
			HexenLumps[i] = *Image_ImageConvert(&Images[i], palette,TYPE_Planar /*or 4bit BMP*/);
		}
		insert_string_on_display(" OK", 2, 32, DISPLAY_WINDOW1);
		//if we reach this area, we have a valid palette
		//now we just need to save all the input images in all their respective formats
		insert_string_on_display("PART 4 - GENERATING HEXEN LUMPS:", 3, 0, DISPLAY_WINDOW1);
		MT2D_Draw_Window(DISPLAY_WINDOW1);
		for (i = 0; i < ImagesCnt; i++) {
			SaveHexenLump(i);
		}
		insert_string_on_display(" OK", 3, 35, DISPLAY_WINDOW1);
		MT2D_Draw_Window(DISPLAY_WINDOW1);
		//if we reach this area, we saved all the image files.
		MT2D_MessageBox("All the input files were successfully converted and were saved in the folder where the images were.");
	}
	return 0;
}
