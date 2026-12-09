// Color reduction (Quantize.cpp): the palette chosen for sample/gradient.png (thousands of colors) and the mapping of
// the image to it in every dither mode.
//
// usage: test_quantize <sample dir>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "Image.h"
#include "Quantize.h"
#include "lump_check.h"
#include "mt2d_stubs.h"

static unsigned char From6(int v) { return (unsigned char)((v << 2) | (v >> 4)); }

static bool SamePixel(const Pixel &a, const Pixel &b) {
	return a.red == b.red && a.green == b.green && a.blue == b.blue;
}

// Every entry is a 6 bit color (as Hexen stores it) and no two are the same once stored.
static void CheckPalette(const Pixel *pal, const char *what) {
	for (int i = 0; i < QuantizeColors; i++) {
		CHECK(pal[i].red == From6(pal[i].red >> 2) && pal[i].green == From6(pal[i].green >> 2) &&
		          pal[i].blue == From6(pal[i].blue >> 2),
		      "%s: entry %d (%d,%d,%d) is not a 6 bit color", what, i, pal[i].red, pal[i].green, pal[i].blue);
		for (int j = i + 1; j < QuantizeColors; j++) {
			CHECK((pal[i].red >> 2) != (pal[j].red >> 2) || (pal[i].green >> 2) != (pal[j].green >> 2) ||
			          (pal[i].blue >> 2) != (pal[j].blue >> 2),
			      "%s: entries %d and %d are the same 6 bit color", what, i, j);
		}
	}
}

static std::vector<Pixel> Load(const std::string &path) {
	std::vector<Pixel> px;
	std::string p = path;
	Image *img = Image_Load(&p[0]);
	CHECK(img && img->Width == 640 && img->Height == 480, "cannot load %s as a 640x480 image", path.c_str());
	if (!img || img->Width != 640 || img->Height != 480) return px;
	px.resize(640 * 480);
	for (int i = 0; i < 640 * 480; i++) Image_GetPixel(img, i, &px[i]);
	return px;
}

int main(int argc, char **argv) {
	if (argc != 2) {
		std::fprintf(stderr, "usage: %s <sample dir>\n", argv[0]);
		return 2;
	}
	const std::string in = std::string(argv[1]) + "/";
	std::vector<Pixel> gradient = Load(in + "gradient.png");
	if (gradient.empty()) return 1;
	const int W = 640, H = 480, N = W * H;
	CHECK(Quantize_CountColors(&gradient[0], N, 16) > 16, "gradient.png has 16 colors or fewer");

	std::printf("-- palette of gradient.png\n");
	Pixel pal[QuantizeColors];
	QuantizeSource src = { &gradient[0], W, H, 1 };
	Quantize_Palette(&src, 1, pal);
	CheckPalette(pal, "gradient");
	{
		Pixel again[QuantizeColors];
		Quantize_Palette(&src, 1, again);
		CHECK(std::memcmp(pal, again, sizeof(pal)) == 0, "the palette is not the same on a second run");
	}

	std::printf("-- lookup table\n");
	{
		QuantizeLookup *l = QuantizeLookup_Create(pal);
		int bad = 0;
		for (int r = 0; r < 64; r += 3)
			for (int g = 0; g < 64; g += 3)
				for (int b = 0; b < 64; b += 3) {
					Pixel c = { From6(r), From6(g), From6(b) };
					if (QuantizeLookup_Nearest(l, c.red, c.green, c.blue) != Quantize_NearestDirect(pal, &c)) bad++;
				}
		CHECK(bad == 0, "%d lookups differ from the nearest color", bad);
		QuantizeLookup_Free(l);
	}

	std::printf("-- every mode: indexes in range, the same on every run\n");
	{
		DitherSettings modes[7];
		Dither_Defaults(&modes[0], DITHER_NONE);
		Dither_Defaults(&modes[1], DITHER_FLOYD);
		Dither_Defaults(&modes[2], DITHER_FLOYD);
		modes[2].Serpentine = false;
		modes[2].ErrorStrength = 50;
		Dither_Defaults(&modes[3], DITHER_FLOYD);
		modes[3].ErrorStrength = 100;
		for (int i = 0; i < 3; i++) {
			Dither_Defaults(&modes[4 + i], DITHER_ORDERED);
			modes[4 + i].MatrixSize = 2 << i;
		}
		std::vector<std::vector<unsigned char> > results;
		for (const DitherSettings &s : modes) {
			std::vector<unsigned char> a(N), b(N);
			Quantize_Map(&gradient[0], W, H, pal, 0, &s, &a[0]);
			QuantizeLookup *l = QuantizeLookup_Create(pal);
			Quantize_Map(&gradient[0], W, H, pal, l, &s, &b[0]);
			QuantizeLookup_Free(l);
			CHECK(a == b, "%s (serpentine %d, error %d, matrix %d) differs between two runs", Dither_ModeName(s.Mode),
			      s.Serpentine, s.ErrorStrength, s.MatrixSize);
			int out = 0;
			for (unsigned char v : a) out += v >= QuantizeColors;
			CHECK(out == 0, "%s gives %d indexes over 15", Dither_ModeName(s.Mode), out);
			results.push_back(a);
		}
		for (size_t i = 1; i < results.size(); i++) {
			CHECK(results[i] != results[0], "mode %zu maps the same as NONE", i);
		}
		// The dithered image keeps the average color of an area better than the nearest color does.
		double errNone = 0, errFloyd = 0;
		for (int by = 0; by < H; by += 16) {
			for (int bx = 0; bx < W; bx += 16) {
				double src[3] = { 0, 0, 0 }, none[3] = { 0, 0, 0 }, fs[3] = { 0, 0, 0 };
				for (int y = by; y < by + 16; y++) {
					for (int x = bx; x < bx + 16; x++) {
						const Pixel &p = gradient[y * W + x], &n = pal[results[0][y * W + x]], &f = pal[results[1][y * W + x]];
						src[0] += p.red; src[1] += p.green; src[2] += p.blue;
						none[0] += n.red; none[1] += n.green; none[2] += n.blue;
						fs[0] += f.red; fs[1] += f.green; fs[2] += f.blue;
					}
				}
				for (int c = 0; c < 3; c++) {
					errNone += (none[c] - src[c]) * (none[c] - src[c]);
					errFloyd += (fs[c] - src[c]) * (fs[c] - src[c]);
				}
			}
		}
		CHECK(errFloyd < errNone, "Floyd-Steinberg does not keep the area colors better than NONE");
	}

	std::printf("-- an image with 5 colors keeps them, the spare entries are all different\n");
	{
		const Pixel five[5] = { { 0, 0, 0 }, { 255, 255, 255 }, { 252, 0, 0 }, { 0, 128, 0 }, { 40, 44, 200 } };
		std::vector<Pixel> img(64 * 64);
		for (size_t i = 0; i < img.size(); i++) img[i] = five[(i / 7) % 5];
		QuantizeSource s = { &img[0], 64, 64, 1 };
		Pixel p[QuantizeColors];
		Quantize_Palette(&s, 1, p);
		CheckPalette(p, "5 colors");
		for (const Pixel &c : five) {
			Pixel stored = { From6(c.red >> 2), From6(c.green >> 2), From6(c.blue >> 2) };
			bool found = false;
			for (const Pixel &e : p) found = found || SamePixel(e, stored);
			CHECK(found, "(%d,%d,%d) did not get an entry", c.red, c.green, c.blue);
		}
	}

	std::printf("-- the notches get their colors in the palette\n");
	{
		std::vector<Pixel> notch(16 * 23);
		for (Pixel &p : notch) p = Pixel{ 0, 255, 0 }; // no green at all in gradient.png
		QuantizeSource both[2] = { { &gradient[0], W, H, 1 }, { &notch[0], 16, 23, 64 } };
		Pixel p[QuantizeColors];
		Quantize_Palette(both, 2, p);
		CheckPalette(p, "gradient + notch");
		const Pixel green = { 0, 255, 0 };
		CHECK(SamePixel(p[Quantize_NearestDirect(p, &green)], green), "the green of the notch has no entry");
	}

	if (g_failures) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
