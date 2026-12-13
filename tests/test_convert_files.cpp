// Runs Convert_Files (Convert.cpp), the conversion of the command line and the interactive mode, on the images in
// sample/ and checks the lumps it writes: every image is converted with the palette of the 640x480 one, whatever the
// order of the files, and nothing is written when a file can not be used.
//
// Convert_Files writes into the current directory, so ctest runs this from the output directory.
//
// usage: test_convert_files <sample dir>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "Convert.h"
#include "lump_check.h"
#include "mt2d_stubs.h"

static int CountMessages(const char *text) {
	int n = 0;
	for (const std::string &m : Stub_Messages()) {
		if (m.find(text) != std::string::npos) ++n;
	}
	return n;
}

static bool Exists(const char *path) {
	FILE *f = std::fopen(path, "rb");
	if (f) std::fclose(f);
	return f != nullptr;
}

static void RemoveLumps() {
	std::remove("STARTUP.DAT");
	std::remove("NOTCH.DAT");
	std::remove("NETNOTCH.DAT");
}

// A picker for the tests: counts its calls, answers Answer and sets the mode to Mode.
static int g_pickCalls = 0;
static bool g_pickAnswer = true;
static DitherMode g_pickMode = DITHER_FLOYD;
static bool TestPicker(const Pixel *title, int width, int height, Pixel *palette, DitherSettings *settings) {
	++g_pickCalls;
	CHECK(title && palette && width == 640 && height == 480, "the picker got no TITLE or palette");
	CHECK(settings->Mode == DITHER_FLOYD, "the picker does not start on FLOYD");
	settings->Mode = g_pickMode;
	return g_pickAnswer;
}

// The palette of STARTUP.DAT: 6 bit and all different. Returns it, empty when the file is wrong.
static std::vector<Rgb> CheckReducedStartup() {
	std::vector<Rgb> palette;
	std::vector<unsigned char> d = ReadFile("STARTUP.DAT");
	CHECK(d.size() == STARTUP_BYTES, "STARTUP.DAT has %zu bytes, expected %zu", d.size(), STARTUP_BYTES);
	if (d.size() != STARTUP_BYTES) return palette;
	for (int i = 0; i < 16; ++i) {
		palette.push_back(Rgb{d[i * 3], d[i * 3 + 1], d[i * 3 + 2]});
		CHECK(d[i * 3] < 64 && d[i * 3 + 1] < 64 && d[i * 3 + 2] < 64, "palette entry %d is not 6-bit", i);
		for (int j = 0; j < i; ++j) {
			CHECK(palette[i].r != palette[j].r || palette[i].g != palette[j].g || palette[i].b != palette[j].b,
			      "palette entries %d and %d are the same color", j, i);
		}
	}
	return palette;
}

static bool Convert(const std::vector<std::string> &files, HexenLumpSet *lumps, const ConvertOptions *options) {
	Stub_ClearMessages();
	RemoveLumps();
	std::vector<std::string> copies = files;
	std::vector<char*> paths;
	for (std::string &f : copies) paths.push_back(&f[0]);
	return Convert_Files(&paths[0], (int)paths.size(), lumps, options);
}

static bool Convert(const std::vector<std::string> &files, HexenLumpSet *lumps) {
	Stub_ClearMessages();
	RemoveLumps();
	std::vector<std::string> copies = files;
	std::vector<char*> paths;
	for (std::string &f : copies) paths.push_back(&f[0]);
	return Convert_Files(&paths[0], (int)paths.size(), lumps);
}

static void ExpectNoMessages(const char *what) {
	for (const std::string &m : Stub_Messages()) {
		CHECK(false, "%s showed a message box: %s", what, m.c_str());
	}
}

int main(int argc, char **argv) {
	if (argc != 2) {
		std::fprintf(stderr, "usage: %s <sample dir>\n", argv[0]);
		return 2;
	}
	const std::string in = std::string(argv[1]) + "/";

	RefImage startup_ref, notch_ref;
	CHECK(ReadReferencePPM(in + "startup.ppm", startup_ref), "cannot read %sstartup.ppm", in.c_str());
	CHECK(ReadReferencePPM(in + "notch.ppm", notch_ref), "cannot read %snotch.ppm", in.c_str());
	if (g_failures) return 1;

	for (const char *ext : {"ppm", "png"}) {
		const std::string startup_in = in + "startup." + ext;
		const std::string notch_in = in + "notch." + ext;
		HexenLumpSet lumps;

		std::printf("-- startup.%s notch.%s\n", ext, ext);
		CHECK(Convert({startup_in, notch_in}, &lumps), "conversion failed");
		ExpectNoMessages("startup + notch");
		CHECK(lumps.Startup && lumps.Notch && !lumps.NetNotch, "wrong lumps returned");
		if (lumps.Startup && lumps.Notch) {
			CHECK(lumps.Notch->Palette == lumps.Startup->Palette, "the NOTCH does not share the STARTUP palette");
		}
		std::vector<Rgb> palette = CheckStartup("STARTUP.DAT", startup_ref);
		CheckNotch("NOTCH.DAT", notch_ref, palette);
		const std::vector<unsigned char> notch_dat = ReadFile("NOTCH.DAT");

		// The NOTCH first: it still gets the STARTUP palette, the files come out the same.
		std::printf("-- notch.%s startup.%s\n", ext, ext);
		CHECK(Convert({notch_in, startup_in}, &lumps), "conversion failed");
		ExpectNoMessages("notch + startup");
		CHECK(ReadFile("NOTCH.DAT") == notch_dat, "NOTCH.DAT depends on the order of the files");
		CheckStartup("STARTUP.DAT", startup_ref);
	}

	std::printf("-- 16 colors: the picker is not asked, the lumps are the same\n");
	{
		HexenLumpSet lumps;
		CHECK(Convert({in + "startup.ppm", in + "notch.ppm"}, &lumps), "conversion failed");
		const std::vector<unsigned char> startup_dat = ReadFile("STARTUP.DAT"), notch_dat = ReadFile("NOTCH.DAT");
		for (int mode = 0; mode < DITHER_MODE_COUNT; mode++) {
			DitherSettings fixed;
			Dither_Defaults(&fixed, (DitherMode)mode);
			ConvertOptions with_dither = { &fixed, 0 };
			CHECK(Convert({in + "startup.ppm", in + "notch.ppm"}, &lumps, &with_dither), "conversion failed");
			CHECK(ReadFile("STARTUP.DAT") == startup_dat && ReadFile("NOTCH.DAT") == notch_dat,
			      "--dither=%s changes the lumps of a 16 color image", Dither_ModeName(mode));
		}
		g_pickCalls = 0;
		ConvertOptions with_picker = { 0, TestPicker };
		CHECK(Convert({in + "startup.ppm", in + "notch.ppm"}, &lumps, &with_picker), "conversion failed");
		CHECK(g_pickCalls == 0, "the picker was asked about a 16 color image");
		CHECK(ReadFile("STARTUP.DAT") == startup_dat, "the picker changes the lumps of a 16 color image");
		ExpectNoMessages("16 colors with options");
	}

	std::printf("-- gradient.png (more than 16 colors): reduced to 16\n");
	{
		const std::string gradient = in + "gradient.png";
		HexenLumpSet lumps;
		std::vector<std::vector<unsigned char> > made;
		for (int mode = 0; mode < DITHER_MODE_COUNT; mode++) {
			DitherSettings fixed;
			Dither_Defaults(&fixed, (DitherMode)mode);
			ConvertOptions options = { &fixed, 0 };
			CHECK(Convert({gradient, in + "notch.ppm"}, &lumps, &options), "%s: conversion failed",
			      Dither_ModeName(mode));
			ExpectNoMessages("gradient");
			CHECK(lumps.Startup && lumps.Notch && lumps.Notch->Palette == lumps.Startup->Palette,
			      "%s: the NOTCH does not share the STARTUP palette", Dither_ModeName(mode));
			CheckReducedStartup();
			CHECK(ReadFile("NOTCH.DAT").size() == NOTCH_BYTES, "NOTCH.DAT has the wrong size");
			made.push_back(ReadFile("STARTUP.DAT"));
			CHECK(Convert({gradient, in + "notch.ppm"}, &lumps, &options), "conversion failed");
			CHECK(ReadFile("STARTUP.DAT") == made.back(), "%s: STARTUP.DAT differs between two runs",
			      Dither_ModeName(mode));
		}
		CHECK(made[DITHER_FLOYD] != made[DITHER_NONE] && made[DITHER_ORDERED] != made[DITHER_NONE],
		      "the dither modes give the same STARTUP.DAT");
		CHECK(std::equal(made[0].begin(), made[0].begin() + PALETTE_BYTES, made[1].begin()),
		      "the palette depends on the dither mode");

		// No options: Floyd-Steinberg, no picker.
		CHECK(Convert({gradient, in + "notch.ppm"}, &lumps), "conversion failed");
		CHECK(ReadFile("STARTUP.DAT") == made[DITHER_FLOYD], "without options it is not Floyd-Steinberg");

		// The picker is asked once, its choice is used.
		g_pickCalls = 0;
		g_pickAnswer = true;
		g_pickMode = DITHER_ORDERED;
		ConvertOptions with_picker = { 0, TestPicker };
		CHECK(Convert({gradient, in + "notch.ppm"}, &lumps, &with_picker), "conversion failed");
		CHECK(g_pickCalls == 1, "the picker was asked %d times", g_pickCalls);
		CHECK(ReadFile("STARTUP.DAT") == made[DITHER_ORDERED], "the choice of the picker is not used");

		// Cancelled: nothing written, no message.
		g_pickAnswer = false;
		CHECK(!Convert({gradient, in + "notch.ppm"}, &lumps, &with_picker), "a cancelled picker converted");
		CHECK(!Exists("STARTUP.DAT") && !Exists("NOTCH.DAT"), "files written although the picker was cancelled");
		CHECK(!lumps.Startup && !lumps.Notch, "lumps returned after a cancel");
		ExpectNoMessages("cancelled picker");
		g_pickAnswer = true;
	}

	std::printf("-- notch.ppm without a STARTUP image\n");
	{
		HexenLumpSet lumps;
		CHECK(Convert({in + "notch.ppm"}, &lumps), "conversion failed");
		CHECK(Stub_Messages().size() == 1 && CountMessages("no STARTUP image found") == 1,
		      "expected only the no STARTUP image warning, got %zu messages", Stub_Messages().size());
		std::vector<unsigned char> d = ReadFile("NOTCH.DAT");
		CHECK(d.size() == NOTCH_BYTES, "NOTCH.DAT has %zu bytes, expected %zu", d.size(), NOTCH_BYTES);
		CHECK(!Exists("STARTUP.DAT"), "STARTUP.DAT written without a STARTUP image");
		CHECK(lumps.Notch && !lumps.Startup, "wrong lumps returned");
	}

	std::printf("-- a notch color that is not in the STARTUP palette: warned\n");
	{
		FILE *f = std::fopen("stray.ppm", "wb");
		if (f) {
			std::fprintf(f, "P6\n%d %d\n255\n", NOTCH_W, NOTCH_H);
			for (int i = 0; i < NOTCH_W * NOTCH_H; i++) {
				const Rgb c = i < NOTCH_W ? Rgb{252, 0, 252} : notch_ref.px[i]; // the first row is not a TITLE color
				std::fputc(c.r, f);
				std::fputc(c.g, f);
				std::fputc(c.b, f);
			}
			std::fclose(f);
		}
		HexenLumpSet lumps;
		CHECK(Convert({in + "startup.ppm", "stray.ppm"}, &lumps), "conversion failed");
		CHECK(Stub_Messages().size() == 1 && CountMessages("16 pixels of NOTCH.DAT use colors") == 1,
		      "expected only the warning about 16 pixels of NOTCH.DAT, got %zu messages", Stub_Messages().size());

		// A later NOTCH replaces it, so nothing that is saved has other colors.
		CHECK(Convert({in + "startup.ppm", "stray.ppm", in + "notch.ppm"}, &lumps), "conversion failed");
		ExpectNoMessages("a replaced notch");
	}

	std::printf("-- an image of another size: nothing is written\n");
	{
		FILE *f = std::fopen("odd.ppm", "wb");
		if (f) {
			std::fputs("P6\n3 3\n255\n", f);
			for (int i = 0; i < 27; i++) std::fputc(i * 9, f);
			std::fclose(f);
		}
		HexenLumpSet lumps;
		CHECK(!Convert({in + "startup.ppm", "odd.ppm"}, &lumps), "an image of 3x3 was accepted");
		CHECK(CountMessages("odd.ppm") == 1 && CountMessages("non standard size") == 1,
		      "no message naming odd.ppm and its size");
		CHECK(!Exists("STARTUP.DAT"), "STARTUP.DAT written although a file was wrong");
		CHECK(!lumps.Startup && !lumps.Notch && !lumps.NetNotch, "lumps returned after a failure");
	}

	std::printf("-- a file that can not be loaded: nothing is written\n");
	{
		HexenLumpSet lumps;
		std::remove("missing.png");
		CHECK(!Convert({in + "startup.ppm", "missing.png"}, &lumps), "a missing file was accepted");
		CHECK(Stub_Messages().size() == 1 && CountMessages("missing.png") == 1, "no message naming missing.png");
		CHECK(!Exists("STARTUP.DAT"), "STARTUP.DAT written although a file was missing");
	}

	if (g_failures) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
