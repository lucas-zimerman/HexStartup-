#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <MT2D/MT2D_Terminal_Define.h>
#include "Help.h"

bool Help_IsHelpArg(const char *arg) {
	static const char *flags[] = { "-h", "--help", "-help", "--h", "-?", "/?", "/h", "/help" };
	if (!arg) {
		return false;
	}
	for (unsigned int i = 0; i < sizeof(flags) / sizeof(flags[0]); i++) {
		if (strcmp(arg, flags[i]) == 0) {
			return true;
		}
	}
	return false;
}

bool Help_IsShowEditorArg(const char *arg) {
	return arg && (strcmp(arg, "--show-editor") == 0 || strcmp(arg, "/show-editor") == 0);
}

int Help_DitherArg(const char *arg, DitherMode *mode) {
	if (!arg || (strncmp(arg, "--dither=", 9) != 0 && strncmp(arg, "/dither=", 8) != 0)) {
		return 0;
	}
	const char *value = strchr(arg, '=') + 1;
	if (strcmp(value, "none") == 0) *mode = DITHER_NONE;
	else if (strcmp(value, "ordered") == 0) *mode = DITHER_ORDERED;
	else if (strcmp(value, "fs") == 0) *mode = DITHER_FLOYD;
	else return -1;
	return 1;
}

// argv[0] without its folder, so the usage lines stay short ("C:\HEX\HEXSTART.EXE" -> "HEXSTART.EXE").
static const char *Help_ProgramName(const char *program) {
	if (!program || !*program) {
		return "HexStartup";
	}
	const char *name = program;
	for (const char *c = program; *c; c++) {
		if (*c == '/' || *c == '\\') {
			name = c + 1;
		}
	}
	return *name ? name : "HexStartup";
}

struct HelpWriter {
	char *text;
	size_t size;
	size_t used;
};

static void Help_Line(HelpWriter *w, const char *format, ...) {
	if (w->used + 1 >= w->size) {
		return;
	}
	va_list args;
	va_start(args, format);
	int n = vsnprintf(w->text + w->used, w->size - w->used - 1, format, args);
	va_end(args);
	if (n < 0) {
		return;
	}
	w->used += (size_t)n < w->size - w->used - 1 ? (size_t)n : w->size - w->used - 2;
	w->text[w->used++] = '\n';
	w->text[w->used] = '\0';
}

char *Help_Text(char *text, size_t size, const char *program) {
	HelpWriter w = { text, size, 0 };
	if (size) {
		text[0] = '\0';
	}
	program = Help_ProgramName(program);
	Help_Line(&w, "HexStartup++ v3.0.0 - makes the Hexen STARTUP, NOTCH and NETNOTCH lumps");
	Help_Line(&w, "");
	Help_Line(&w, "Usage:");
	Help_Line(&w, "  %s %-16s %s", program, "", "interactive: asks for the image files");
	Help_Line(&w, "  %s %-16s %s", program, "IMAGE [IMAGE...]", "converts the images and closes");
	Help_Line(&w, "  %s %-16s %s", program, "--show-editor", "with IMAGEs: opens the editor once converted");
	Help_Line(&w, "  %s %-16s %s", program, "--dither=MODE", "none, ordered or fs: no DITHER picker");
	Help_Line(&w, "  %s %-16s %s", program, "-h | --help", "shows this help");
	Help_Line(&w, "");
	Help_Line(&w, "The size of each image picks the lump:");
	Help_Line(&w, "  640x480 -> STARTUP.DAT");
	Help_Line(&w, "  16x23   -> NOTCH.DAT");
	Help_Line(&w, "  4x16    -> NETNOTCH.DAT");
	Help_Line(&w, "When several images are given, the palette of the 640x480 one is used for all.");
	Help_Line(&w, "");
	// Keep in step with Image_Load (Image.cpp) and Sprite_read_file (SpriteImage.cpp).
	Help_Line(&w, "Supported image formats (this build):");
	Help_Line(&w, "  .png        PNG");
	Help_Line(&w, "  .ppm        PPM (binary, P6)");
#ifdef SDL_USE
#ifdef SDL_stbimage
	Help_Line(&w, "  other       anything stb_image reads (BMP, GIF, JPG, TGA, PSD, ...)");
#else
	Help_Line(&w, "  other       anything SDL_image reads (BMP, GIF, JPG, TGA, TIF, WEBP, ...)");
#endif
#else
	Help_Line(&w, "  (an SDL build, -DMT2D_SDL=ON, also reads BMP, GIF, JPG, TGA, ...)");
#endif
	Help_Line(&w, "A TITLE with more than 16 colors is reduced to 16: --dither, or the picker.");
	return text;
}
