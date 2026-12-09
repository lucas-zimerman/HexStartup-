// Runs Convert_Files (Convert.cpp), the conversion of the command line and the interactive mode, on the images in
// sample/ and checks the lumps it writes: every image is converted with the palette of the 640x480 one, whatever the
// order of the files, and nothing is written when a file can not be used.
//
// Convert_Files writes into the current directory, so ctest runs this from the output directory.
//
// usage: test_convert_files <sample dir>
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
