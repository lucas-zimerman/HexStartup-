#pragma once
#include <stddef.h>
#include "Quantize.h"

// Command line help: -h, --help, -help, -? and /? (MS-DOS style) show how to use HexStartup and the image formats
// this build can read. Source.cpp draws it on the MT2D screen, so every line fits 80x25.
bool Help_IsHelpArg(const char *arg);
// --show-editor: with images on the command line, open the editor once they are converted (else HexStartup closes).
bool Help_IsShowEditorArg(const char *arg);
// --dither=none|ordered|fs (or /dither=): how a TITLE with more than 16 colors is mapped, without the picker.
// 1 and *mode set for a valid one, -1 for --dither= with another value, 0 for any other argument.
int Help_DitherArg(const char *arg, DitherMode *mode);
// Writes the help into text, one '\n' terminated line after the other, and returns text.
char *Help_Text(char *text, size_t size, const char *program);
