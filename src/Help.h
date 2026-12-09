#pragma once
#include <stddef.h>

// Command line help: -h, --help, -help, -? and /? (MS-DOS style) show how to use HexStartup and the image formats
// this build can read. Source.cpp draws it on the MT2D screen, so every line fits 80x25.
bool Help_IsHelpArg(const char *arg);
// --show-editor: with images on the command line, open the editor once they are converted (else HexStartup closes).
bool Help_IsShowEditorArg(const char *arg);
// Writes the help into text, one '\n' terminated line after the other, and returns text.
char *Help_Text(char *text, size_t size, const char *program);
