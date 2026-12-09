#include <stdio.h>
#include <stdlib.h>

#include <MT2D/MT2D.h>
#include <MT2D/MT2D_Display.h>
#include <MT2D/InputBox/MT2D_InputBox_String.h>
#include <MT2D/MessageBox/MT2D_MessageBox_With_Result.h>
#include <MT2D/File/MT2D_File.h>
#include "Convert.h"
#include "Editor.h"
#include "DitherPicker.h"
#include "Interactive.h"

extern char str_buffer[200];
void screen_reset(); // Source.cpp

// Asks for a file name until it names a file that exists. Returns 0 when the user gives up.
static char *AskFile() {
	for (;;) {
		char *path = MT2D_InputBox_String("type the name of the image file (and the file address if the image is in   another folder) - example 'test.ppm' ,' 'c:/test/img.ppm'");
		MT2D_FILE *test = path ? MT2D_FILE_OPEN(path, "rb") : 0;
		if (test) {
			MT2D_FILE_CLOSE(test);
			return path;
		}
		free(path);
		if (MT2D_MessageBox_With_Result("FILE NOT FOUND!", "Do you want to retry or exit?", "try again", "Exit") == 2) {
			return 0;
		}
	}
}

void Interactive_Run() {
	char **paths = 0;
	int count = 0;
	bool more = true;
	while (more) {
		char *path = AskFile();
		if (!path) {
			break; // Exit: nothing is converted
		}
		char **grown = (char**)realloc(paths, (count + 1) * sizeof(char*));
		if (!grown) {
			free(path);
			break;
		}
		paths = grown;
		paths[count++] = path;
		screen_reset();
		insert_string_on_display((char*)"Images to convert:", 0, 0, DISPLAY_WINDOW1);
		for (int i = 0; i < count && i < 15; i++) {
			snprintf(str_buffer, sizeof(str_buffer), " %.70s", paths[i]);
			insert_string_on_display(str_buffer, i + 1, 0, DISPLAY_WINDOW1);
		}
		MT2D_Draw_Window(DISPLAY_WINDOW1);
		snprintf(str_buffer, sizeof(str_buffer), "%d image%s loaded. Do you want to load another file?", count,
			count == 1 ? "" : "s");
		more = MT2D_MessageBox_With_Result("MessageBox", str_buffer, "Yes", "No") == 1;
	}
	if (more) {
		// left with Exit
		for (int i = 0; i < count; i++) free(paths[i]);
		free(paths);
		return;
	}

	screen_reset();
	HexenLumpSet lumps;
	ConvertOptions options = { 0, DitherPicker_Run }; // a TITLE with more than 16 colors: the DITHER picker asks how
	if (Convert_Files(paths, count, &lumps, &options)) {
		Convert_ShowDone(&lumps);
		Editor_Offer(lumps.Startup, lumps.Notch, lumps.NetNotch);
	}
	for (int i = 0; i < count; i++) free(paths[i]);
	free(paths);
}
