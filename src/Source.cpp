#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <MT2D/MT2D.h>
#include <MT2D/MT2D_Display.h>
#include <MT2D/MT2D_Keyboard.h>
#include <MT2D/MT2D_Settings.h>
#include <MT2D/MT2D_System_Calls.h>
#include <MT2D/MessageBox/MT2D_MessageBox.h>
#include "Convert.h"
#include "Interactive.h"
#include "Help.h"
#include "Editor.h"
#include "DitherPicker.h"

char str_buffer[200];





void screen_reset() {
	MT2D_Clear_Main_Window();
	insert_string_on_display("+++++++++++++++", 20, 60, DISPLAY_WINDOW1);
	insert_string_on_display("+  powered by +", 21, 60, DISPLAY_WINDOW1);
	insert_string_on_display("+ MT2D ENGINE +", 22, 60, DISPLAY_WINDOW1);
	insert_string_on_display("+++++++++++++++", 23, 60, DISPLAY_WINDOW1);
	insert_string_on_display("HexStartup++ v3.0.0, created by IBM5155", 24, 40, DISPLAY_WINDOW1);
	MT2D_Draw_Window(DISPLAY_WINDOW1);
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
	// SDL builds open a window (3x the 320x240 image screen) instead of going fullscreen, Alt+Enter switches.
	// The other backends answer MT2D_UNSUPPORTED.
	MT2D_Set_Settings(MT2D_SDL_SET_WINDOWED, 960, 720);
	MT2D_Set_Settings(MT2D_SDL_ALT_ENTER_TOGGLE_FULLSCREEN, 1, 0);
	MT2D_Init();
#ifdef __EMSCRIPTEN__
	// MT2D's SDL backend opens the browser canvas fullscreen, at the size of the monitor: back into the page, 960x720
	// (4:3, like the frame web/shell.html gives it).
	MT2D_Set_Settings(MT2D_SDL_SET_WINDOWED, 960, 720);
#endif
	screen_reset();
	/*  ==========*/
	// The images on the command line, without --show-editor and --dither= (anywhere in the list).
	bool showEditor = false;
	bool fixedDither = false;
	DitherSettings dither;
	Dither_Defaults(&dither, DITHER_FLOYD);
	int files = 0;
	for (int i = 1; i < argc; i++) {
		DitherMode mode;
		int d = Help_DitherArg(argv[i], &mode);
		if (d > 0) {
			Dither_Defaults(&dither, mode);
			fixedDither = true;
		}
		else if (d < 0) {
			snprintf(str_buffer, sizeof(str_buffer), "ERROR: %.60s: the dither modes are none, ordered and fs.", argv[i]);
			MT2D_MessageBox(str_buffer);
			exit(1);
		}
		else if (Help_IsShowEditorArg(argv[i])) {
			showEditor = true;
		}
		else {
			argv[1 + files++] = argv[i];
		}
	}
	if (files == 1 && Help_IsHelpArg(argv[1])) {
		ShowHelp(argv[0]);
	}
	else if (files == 0) {
		Interactive_Run(); // it offers the DITHER picker and the editor itself
	}
	else {
		// Converted together, the palette of the 640x480 one is used for all. Then it closes, unless --show-editor:
		// a script can call it without a key to press. A TITLE with more than 16 colors is mapped as --dither says;
		// without it the DITHER picker asks when the editor opens next, else Floyd-Steinberg is used.
		ConvertOptions options = { 0, 0 };
		if (fixedDither) options.Dither = &dither;
		else if (showEditor) options.Pick = DitherPicker_Run;
		HexenLumpSet lumps;
		if (!Convert_Files(argv + 1, files, &lumps, &options)) {
			exit(1);
		}
		if (showEditor) {
			Editor_Open(lumps.Startup, lumps.Notch, lumps.NetNotch);
		}
	}
	return 0;
}
