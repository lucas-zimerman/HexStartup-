// Checks the command line help (Help.cpp): which arguments ask for it, and that it shows the usage before the
// supported formats.
#include <cstdio>
#include <string>

#include "Help.h"
#include "lump_check.h"

int main() {
	const char *help[] = { "-h", "--help", "-help", "--h", "-?", "/?" };
	for (const char *a : help) {
		CHECK(Help_IsHelpArg(a), "%s is not taken as help", a);
	}
	const char *notHelp[] = { "startup.png", "-", "--", "-x", "help", "" };
	for (const char *a : notHelp) {
		CHECK(!Help_IsHelpArg(a), "%s is taken as help", a);
	}
	CHECK(!Help_IsHelpArg(0), "NULL is taken as help");

	CHECK(Help_IsShowEditorArg("--show-editor") && Help_IsShowEditorArg("/show-editor"), "--show-editor is not taken");
	CHECK(!Help_IsShowEditorArg("--show") && !Help_IsShowEditorArg("startup.png") && !Help_IsShowEditorArg(0),
	      "another argument is taken as --show-editor");
	CHECK(!Help_IsHelpArg("--show-editor"), "--show-editor is taken as help");

	{
		DitherMode mode = DITHER_ORDERED;
		CHECK(Help_DitherArg("--dither=none", &mode) == 1 && mode == DITHER_NONE, "--dither=none is not taken");
		CHECK(Help_DitherArg("--dither=fs", &mode) == 1 && mode == DITHER_FLOYD, "--dither=fs is not taken");
		CHECK(Help_DitherArg("/dither=ordered", &mode) == 1 && mode == DITHER_ORDERED, "/dither=ordered is not taken");
		CHECK(Help_DitherArg("--dither=floyd", &mode) == -1 && Help_DitherArg("--dither=", &mode) == -1,
		      "a wrong --dither value is not refused");
		CHECK(Help_DitherArg("--dither", &mode) == 0 && Help_DitherArg("startup.png", &mode) == 0 &&
		          Help_DitherArg(0, &mode) == 0,
		      "another argument is taken as --dither");
		CHECK(!Help_IsHelpArg("--dither=fs") && !Help_IsShowEditorArg("--dither=fs"), "--dither is taken as another flag");
	}

	char buf[2048];
	{
		std::string text = Help_Text(buf, sizeof(buf), "HexStartup");
		size_t usage = text.find("Usage:");
		size_t formats = text.find("Supported image formats");
		CHECK(usage != std::string::npos, "help has no usage");
		CHECK(formats != std::string::npos, "help has no formats");
		CHECK(usage < formats, "formats are shown before the usage");
		CHECK(text.find(".png") != std::string::npos && text.find(".ppm") != std::string::npos,
			"help does not list .png and .ppm");
	}

	// The help is drawn on the MT2D screen with a blank line and "Press any key to exit." under it, all of it in the
	// 24 rows of a default terminal.
	std::string shown = Help_Text(buf, sizeof(buf), "/some/long/folder/name/HexStartup");
	CHECK(shown.find("/some/") == std::string::npos, "the usage shows the folder of the program");
	CHECK(shown.find("  HexStartup -h") != std::string::npos, "the usage does not show the program name");
	int lines = 0;
	size_t start = 0, end;
	while ((end = shown.find('\n', start)) != std::string::npos) {
		CHECK(end - start < 80, "help line %d is %d characters wide: %s", lines + 1, (int)(end - start),
			shown.substr(start, end - start).c_str());
		start = end + 1;
		++lines;
	}
	CHECK(start == shown.size(), "help does not end with a new line");
	CHECK(lines <= 22, "help has %d lines, at most 22 fit above the key prompt", lines);
	CHECK(std::string(Help_Text(buf, 64, "HexStartup")).size() < 64, "help overflows a small buffer");
	if (g_failures) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("help OK\n");
	return 0;
}
