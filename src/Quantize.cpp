#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <vector>

#include "Quantize.h"

// ------------------------------------------------------------------------------------------------------------------
// Colors
// ------------------------------------------------------------------------------------------------------------------

static int Clamp255(int v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }
static unsigned char From6Bit(int v) { return (unsigned char)((v << 2) | (v >> 4)); }
// The 6 bit value whose 8 bit form is nearest to v (0..255).
static int To6Bit(double v) {
	int s = (int)(v * 63.0 / 255.0 + 0.5);
	return s < 0 ? 0 : (s > 63 ? 63 : s);
}
static int Key6(int r6, int g6, int b6) { return (r6 << 12) | (g6 << 6) | b6; }
static Pixel KeyColor(int key) {
	Pixel p;
	p.red = From6Bit((key >> 12) & 63);
	p.green = From6Bit((key >> 6) & 63);
	p.blue = From6Bit(key & 63);
	return p;
}

int Quantize_Distance(const Pixel *a, const Pixel *b) {
	int rmean = (a->red + b->red) / 2;
	int dr = a->red - b->red, dg = a->green - b->green, db = a->blue - b->blue;
	return (((512 + rmean) * dr * dr) >> 8) + 4 * dg * dg + (((767 - rmean) * db * db) >> 8);
}

int Quantize_NearestDirect(const Pixel *palette, const Pixel *c) {
	int best = 0, bestD = Quantize_Distance(&palette[0], c);
	for (int i = 1; i < QuantizeColors && bestD > 0; i++) {
		int d = Quantize_Distance(&palette[i], c);
		if (d < bestD) {
			bestD = d;
			best = i;
		}
	}
	return best;
}

int Quantize_CountColors(const Pixel *pixels, int count, int limit) {
	std::vector<Pixel> seen;
	for (int i = 0; i < count; i++) {
		const Pixel &p = pixels[i];
		size_t j = 0;
		while (j < seen.size() && (seen[j].red != p.red || seen[j].green != p.green || seen[j].blue != p.blue)) j++;
		if (j == seen.size()) {
			seen.push_back(p);
			if ((int)seen.size() > limit) break;
		}
	}
	return (int)seen.size();
}

// ------------------------------------------------------------------------------------------------------------------
// Palette: median cut, then k-means
// ------------------------------------------------------------------------------------------------------------------

namespace {

// A 6 bit color of the images and how many times (weighted) it is there.
struct Entry {
	int Key;
	Pixel Color;
	double Weight;
};

struct Mean {
	double R, G, B;
};

// The components weighted roughly as Quantize_Distance does (green counts most, red a bit less than blue on average).
static const double AxisWeight[3] = { 2.0, 4.0, 3.0 };

static double Component(const Pixel &p, int axis) { return axis == 0 ? p.red : (axis == 1 ? p.green : p.blue); }

struct Box {
	int Lo, Hi; // entries [Lo, Hi)
	double Error; // weighted squared distance to the mean, the box that loses most is split first
	int Axis;     // the component with the widest spread
};

static void MeasureBox(const std::vector<Entry> &e, Box *box) {
	double w = 0, sum[3] = { 0, 0, 0 }, sq[3] = { 0, 0, 0 };
	for (int i = box->Lo; i < box->Hi; i++) {
		for (int a = 0; a < 3; a++) {
			double v = Component(e[i].Color, a);
			sum[a] += v * e[i].Weight;
			sq[a] += v * v * e[i].Weight;
		}
		w += e[i].Weight;
	}
	box->Error = 0;
	box->Axis = 0;
	double widest = -1;
	for (int a = 0; a < 3; a++) {
		double var = w > 0 ? (sq[a] - sum[a] * sum[a] / w) * AxisWeight[a] : 0;
		if (var < 0) var = 0;
		box->Error += var;
		if (var > widest) {
			widest = var;
			box->Axis = a;
		}
	}
}

struct ByAxis {
	int Axis;
	bool operator()(const Entry &a, const Entry &b) const {
		double va = Component(a.Color, Axis), vb = Component(b.Color, Axis);
		return va != vb ? va < vb : a.Key < b.Key; // the key keeps the order the same on every run
	}
};

static std::vector<Box> MedianCut(std::vector<Entry> &e, int colors) {
	std::vector<Box> boxes;
	Box all = { 0, (int)e.size(), 0, 0 };
	MeasureBox(e, &all);
	boxes.push_back(all);
	while ((int)boxes.size() < colors) {
		int pick = -1;
		for (size_t i = 0; i < boxes.size(); i++) {
			if (boxes[i].Hi - boxes[i].Lo < 2) continue;
			if (pick < 0 || boxes[i].Error > boxes[pick].Error) pick = (int)i;
		}
		if (pick < 0) break; // every box is a single color
		Box b = boxes[pick];
		ByAxis cmp = { b.Axis };
		std::sort(e.begin() + b.Lo, e.begin() + b.Hi, cmp);
		double total = 0, half = 0;
		for (int i = b.Lo; i < b.Hi; i++) total += e[i].Weight;
		int mid = b.Lo + 1;
		for (int i = b.Lo; i < b.Hi - 1; i++) {
			half += e[i].Weight;
			mid = i + 1;
			if (half * 2 >= total) break;
		}
		Box left = { b.Lo, mid, 0, 0 }, right = { mid, b.Hi, 0, 0 };
		MeasureBox(e, &left);
		MeasureBox(e, &right);
		boxes[pick] = left;
		boxes.push_back(right);
	}
	return boxes;
}

// Turns the means into different 6 bit colors. The heaviest cluster gets its nearest color first, the others the
// nearest one still free.
static void SnapDistinct(const std::vector<Mean> &means, const std::vector<double> &weights, Pixel *out) {
	int n = (int)means.size();
	std::vector<int> order(n);
	for (int i = 0; i < n; i++) order[i] = i;
	for (int i = 1; i < n; i++) { // insertion sort, heaviest first, stable
		int v = order[i], j = i;
		while (j > 0 && weights[order[j - 1]] < weights[v]) {
			order[j] = order[j - 1];
			j--;
		}
		order[j] = v;
	}
	std::vector<int> used;
	for (int k = 0; k < n; k++) {
		int i = order[k];
		const Mean &m = means[i];
		Pixel target;
		target.red = (unsigned char)Clamp255((int)(m.R + 0.5));
		target.green = (unsigned char)Clamp255((int)(m.G + 0.5));
		target.blue = (unsigned char)Clamp255((int)(m.B + 0.5));
		int r6 = To6Bit(m.R), g6 = To6Bit(m.G), b6 = To6Bit(m.B);
		int best = -1, bestD = 0;
		for (int radius = 0; radius < 64 && best < 0; radius++) {
			for (int r = r6 - radius; r <= r6 + radius; r++) {
				for (int g = g6 - radius; g <= g6 + radius; g++) {
					for (int b = b6 - radius; b <= b6 + radius; b++) {
						if (r < 0 || g < 0 || b < 0 || r > 63 || g > 63 || b > 63) continue;
						// only the shell of this radius, the inside was tried already
						if (abs(r - r6) != radius && abs(g - g6) != radius && abs(b - b6) != radius) continue;
						int key = Key6(r, g, b);
						if (std::find(used.begin(), used.end(), key) != used.end()) continue;
						Pixel c = KeyColor(key);
						int d = Quantize_Distance(&c, &target);
						if (best < 0 || d < bestD || (d == bestD && key < best)) {
							best = key;
							bestD = d;
						}
					}
				}
			}
		}
		used.push_back(best);
		out[i] = KeyColor(best);
	}
}

} // namespace

void Quantize_Palette(const QuantizeSource *sources, int count, Pixel *out) {
	// The 6 bit colors of all the images, with their weights.
	std::vector<unsigned int> keys;
	std::vector<Entry> entries;
	for (int s = 0; s < count; s++) {
		const QuantizeSource &src = sources[s];
		if (!src.Pixels || src.Width <= 0 || src.Height <= 0 || src.Weight <= 0) continue;
		int n = src.Width * src.Height;
		keys.resize(n);
		for (int i = 0; i < n; i++) {
			const Pixel &p = src.Pixels[i];
			keys[i] = (unsigned int)Key6(p.red >> 2, p.green >> 2, p.blue >> 2);
		}
		std::sort(keys.begin(), keys.end());
		for (int i = 0; i < n;) {
			int j = i;
			while (j < n && keys[j] == keys[i]) j++;
			Entry e;
			e.Key = (int)keys[i];
			e.Color = KeyColor(e.Key);
			e.Weight = (double)(j - i) * src.Weight;
			entries.push_back(e);
			i = j;
		}
	}
	// One entry per color.
	struct ByKey {
		bool operator()(const Entry &a, const Entry &b) const { return a.Key < b.Key; }
	};
	std::sort(entries.begin(), entries.end(), ByKey());
	size_t merged = 0;
	for (size_t i = 0; i < entries.size(); i++) {
		if (merged > 0 && entries[merged - 1].Key == entries[i].Key) {
			entries[merged - 1].Weight += entries[i].Weight;
		}
		else {
			entries[merged++] = entries[i];
		}
	}
	entries.resize(merged);

	int clusters = 0;
	if (!entries.empty()) {
		std::vector<Box> boxes = MedianCut(entries, QuantizeColors);
		clusters = (int)boxes.size();
		std::vector<Mean> means(clusters);
		std::vector<double> weights(clusters);
		for (int c = 0; c < clusters; c++) {
			Mean m = { 0, 0, 0 };
			double w = 0;
			for (int i = boxes[c].Lo; i < boxes[c].Hi; i++) {
				m.R += entries[i].Color.red * entries[i].Weight;
				m.G += entries[i].Color.green * entries[i].Weight;
				m.B += entries[i].Color.blue * entries[i].Weight;
				w += entries[i].Weight;
			}
			means[c].R = m.R / w;
			means[c].G = m.G / w;
			means[c].B = m.B / w;
			weights[c] = w;
		}
		SnapDistinct(means, weights, out);

		// k-means on the snapped colors: each color moves to the mean of the colors nearest to it.
		const int Passes = 6;
		for (int pass = 0; pass < Passes; pass++) {
			std::vector<Mean> sum(clusters);
			std::vector<double> w(clusters, 0.0);
			for (int c = 0; c < clusters; c++) sum[c].R = sum[c].G = sum[c].B = 0;
			for (size_t i = 0; i < entries.size(); i++) {
				int best = 0, bestD = Quantize_Distance(&out[0], &entries[i].Color);
				for (int c = 1; c < clusters; c++) {
					int d = Quantize_Distance(&out[c], &entries[i].Color);
					if (d < bestD) {
						bestD = d;
						best = c;
					}
				}
				sum[best].R += entries[i].Color.red * entries[i].Weight;
				sum[best].G += entries[i].Color.green * entries[i].Weight;
				sum[best].B += entries[i].Color.blue * entries[i].Weight;
				w[best] += entries[i].Weight;
			}
			bool moved = false;
			for (int c = 0; c < clusters; c++) {
				if (w[c] > 0) {
					Mean m = { sum[c].R / w[c], sum[c].G / w[c], sum[c].B / w[c] };
					means[c] = m;
					weights[c] = w[c];
				}
				else {
					// nobody is nearest to it: it stays where it is
					means[c].R = out[c].red;
					means[c].G = out[c].green;
					means[c].B = out[c].blue;
					weights[c] = 0;
				}
			}
			Pixel next[QuantizeColors];
			SnapDistinct(means, weights, next);
			for (int c = 0; c < clusters; c++) {
				if (memcmp(&next[c], &out[c], sizeof(Pixel)) != 0) moved = true;
				out[c] = next[c];
			}
			if (!moved) break;
		}
	}

	// Fewer colors than entries: the rest get grays (or any color) the palette does not have yet, all different.
	for (int c = clusters; c < QuantizeColors; c++) {
		int pick = -1;
		for (int k = 0; k < 64 * 64 * 64 && pick < 0; k++) {
			// grays first, spread out, then every other color
			int key = k < 64 ? Key6((k * 37) & 63, (k * 37) & 63, (k * 37) & 63) : k;
			Pixel p = KeyColor(key);
			bool taken = false;
			for (int i = 0; i < c && !taken; i++) taken = memcmp(&out[i], &p, sizeof(Pixel)) == 0;
			if (!taken) pick = key;
		}
		out[c] = KeyColor(pick);
	}
}

// ------------------------------------------------------------------------------------------------------------------
// Lookup
// ------------------------------------------------------------------------------------------------------------------

// The table is filled as the colors come: an image (also dithered) only meets a few thousand of the 262144 colors, so
// most pixels are one read and the table costs nothing to make. That matters on a slow machine (MS-DOS), where filling all
// of it, or searching the palette for every pixel, takes seconds. The results are the same as a full table.
static const unsigned char Unknown = 0xFF;

struct QuantizeLookup {
	Pixel Palette[QuantizeColors];
	unsigned char *Table; // 64 * 64 * 64 entries, Unknown until looked up; 0 without memory (then every lookup searches)
};

QuantizeLookup *QuantizeLookup_Create(const Pixel *palette) {
	QuantizeLookup *l = (QuantizeLookup*)malloc(sizeof(QuantizeLookup));
	if (!l) return 0;
	memcpy(l->Palette, palette, sizeof(l->Palette));
	l->Table = (unsigned char*)malloc(64 * 64 * 64);
	if (l->Table) {
		memset(l->Table, Unknown, 64 * 64 * 64);
	}
	return l;
}

void QuantizeLookup_Free(QuantizeLookup *lookup) {
	if (lookup) {
		free(lookup->Table);
		free(lookup);
	}
}

int QuantizeLookup_Nearest(const QuantizeLookup *lookup, int r, int g, int b) {
	int key = Key6(r >> 2, g >> 2, b >> 2);
	if (lookup->Table && lookup->Table[key] != Unknown) {
		return lookup->Table[key];
	}
	Pixel c = KeyColor(key);
	int index = Quantize_NearestDirect(lookup->Palette, &c);
	if (lookup->Table) {
		lookup->Table[key] = (unsigned char)index; // the entries change, not the lookup: what it answers stays the same
	}
	return index;
}

// ------------------------------------------------------------------------------------------------------------------
// Mapping
// ------------------------------------------------------------------------------------------------------------------

const char *Dither_ModeName(int mode) {
	switch (mode) {
	case DITHER_FLOYD:   return "FLOYD";
	case DITHER_ORDERED: return "ORDERED";
	case DITHER_NONE:    return "NONE";
	}
	return "";
}

void Dither_Defaults(DitherSettings *s, DitherMode mode) {
	s->Mode = mode;
	s->Serpentine = true;
	s->ErrorStrength = 80;
	s->MatrixSize = 4;
	s->OrderedStrength = 60;
}

// Bayer matrix of size n (2, 4 or 8), values 0 .. n*n-1.
static void Bayer(int n, int *m) {
	m[0] = 0;
	for (int size = 1; size < n; size *= 2) {
		int next = size * 2;
		std::vector<int> old(m, m + size * size);
		for (int y = 0; y < size; y++) {
			for (int x = 0; x < size; x++) {
				int v = old[y * size + x] * 4;
				m[y * next + x] = v;
				m[y * next + x + size] = v + 2;
				m[(y + size) * next + x] = v + 3;
				m[(y + size) * next + x + size] = v + 1;
			}
		}
	}
}

// The spread of the ordered dither at 100%, in 8 bit steps: about the distance between neighbor colors of a 16 color
// palette.
static const int OrderedSpread = 96;

static void MapOrdered(const Pixel *pixels, int width, int height, const QuantizeLookup *l, const DitherSettings *s,
	unsigned char *out) {
	int n = s->MatrixSize == 2 || s->MatrixSize == 8 ? s->MatrixSize : 4;
	int m[64];
	Bayer(n, m);
	int strength = s->OrderedStrength < 0 ? 0 : (s->OrderedStrength > 100 ? 100 : s->OrderedStrength);
	// offset = ((m + 0.5) / (n*n) - 0.5) * spread * strength / 100, in integers
	int offset[64];
	for (int i = 0; i < n * n; i++) {
		offset[i] = ((2 * m[i] + 1 - n * n) * OrderedSpread * strength) / (2 * n * n * 100);
	}
	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++) {
			const Pixel &p = pixels[y * width + x];
			int o = offset[(y % n) * n + (x % n)];
			out[y * width + x] = (unsigned char)QuantizeLookup_Nearest(l, Clamp255(p.red + o), Clamp255(p.green + o),
				Clamp255(p.blue + o));
		}
	}
}

// Integer division by 16 rounding to nearest, also for negative values.
static int Div16(int v) { return v >= 0 ? (v + 8) >> 4 : -((-v + 8) >> 4); }

static void MapFloyd(const Pixel *pixels, int width, int height, const Pixel *palette, const QuantizeLookup *l,
	const DitherSettings *s, unsigned char *out) {
	int strength = s->ErrorStrength < 0 ? 0 : (s->ErrorStrength > 100 ? 100 : s->ErrorStrength);
	// error in 1/16 steps, one pixel of margin on each side: index x + 1
	std::vector<int> cur((width + 2) * 3, 0), next((width + 2) * 3, 0);
	for (int y = 0; y < height; y++) {
		bool back = s->Serpentine && (y & 1);
		int dir = back ? -1 : 1;
		for (int k = 0; k < width; k++) {
			int x = back ? width - 1 - k : k;
			const Pixel &p = pixels[y * width + x];
			int *e = &cur[(x + 1) * 3];
			int v[3] = { Clamp255(p.red + Div16(e[0])), Clamp255(p.green + Div16(e[1])), Clamp255(p.blue + Div16(e[2])) };
			int idx = QuantizeLookup_Nearest(l, v[0], v[1], v[2]);
			out[y * width + x] = (unsigned char)idx;
			const Pixel &q = palette[idx];
			int err[3] = { (v[0] - q.red) * strength / 100, (v[1] - q.green) * strength / 100,
				(v[2] - q.blue) * strength / 100 };
			for (int c = 0; c < 3; c++) {
				cur[(x + 1 + dir) * 3 + c] += err[c] * 7;
				next[(x + 1 - dir) * 3 + c] += err[c] * 3;
				next[(x + 1) * 3 + c] += err[c] * 5;
				next[(x + 1 + dir) * 3 + c] += err[c] * 1;
			}
		}
		cur.swap(next);
		std::fill(next.begin(), next.end(), 0);
	}
}

void Quantize_Map(const Pixel *pixels, int width, int height, const Pixel *palette, const QuantizeLookup *lookup,
	const DitherSettings *settings, unsigned char *out) {
	QuantizeLookup *own = 0;
	if (!lookup) {
		lookup = own = QuantizeLookup_Create(palette);
		if (!own) return;
	}
	DitherMode mode = settings ? settings->Mode : DITHER_NONE;
	switch (mode) {
	case DITHER_FLOYD:
		MapFloyd(pixels, width, height, palette, lookup, settings, out);
		break;
	case DITHER_ORDERED:
		MapOrdered(pixels, width, height, lookup, settings, out);
		break;
	default:
		for (int i = 0; i < width * height; i++) {
			out[i] = (unsigned char)QuantizeLookup_Nearest(lookup, pixels[i].red, pixels[i].green, pixels[i].blue);
		}
		break;
	}
	QuantizeLookup_Free(own);
}
