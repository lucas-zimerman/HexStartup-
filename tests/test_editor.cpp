// The editor logic of EditorModel.cpp: the views TAB goes through, the part of the image shown in the trimmed area, the
// cursor and the zoom, and the preview screen with the notches drawn over the STARTUP image.
#include <cstring>
#include <vector>

#include "EditorModel.h"
#include "lump_check.h"

// The image area of a 320x240 screen with 25 text rows: below the 3 header rows, left of the panel at column 62.
static const int AreaX = 0, AreaY = 28, AreaW = 248, AreaH = 212;

static void TestTabs() {
	bool all[EDITOR_TAB_COUNT] = { true, true, true, true };
	CHECK(EditorTab_Next(EDITOR_TAB_TITLE, all) == EDITOR_TAB_NOTCH, "TITLE -> NOTCH");
	CHECK(EditorTab_Next(EDITOR_TAB_PREVIEW, all) == EDITOR_TAB_TITLE, "PREVIEW wraps to TITLE");

	// No NOTCH nor NETNOTCH loaded: their views are skipped.
	bool titleOnly[EDITOR_TAB_COUNT] = { true, false, false, true };
	CHECK(EditorTab_Next(EDITOR_TAB_TITLE, titleOnly) == EDITOR_TAB_PREVIEW, "TITLE -> PREVIEW without notches");
	CHECK(EditorTab_Next(EDITOR_TAB_PREVIEW, titleOnly) == EDITOR_TAB_TITLE, "PREVIEW -> TITLE without notches");

	bool noNet[EDITOR_TAB_COUNT] = { true, true, false, true };
	CHECK(EditorTab_Next(EDITOR_TAB_NOTCH, noNet) == EDITOR_TAB_PREVIEW, "NOTCH -> PREVIEW without NETNOTCH");

	bool one[EDITOR_TAB_COUNT] = { true, false, false, false };
	CHECK(EditorTab_Next(EDITOR_TAB_TITLE, one) == EDITOR_TAB_TITLE, "the only view stays");
}

static void TestStartupView() {
	EditorView v;
	EditorView_Init(&v, 640, 480, AreaX, AreaY, AreaW, AreaH);
	// 248 / 640 = 38%: the lowest zoom, the whole image in the area. It starts there.
	CHECK(v.MinZoom == 38 && v.Zoom == 38, "640x480 fits at 38%%: min %d, zoom %d", v.MinZoom, v.Zoom);
	int w, h;
	EditorView_Visible(&v, &w, &h);
	CHECK(w == 640 && h == 480, "the whole image at 38%%: %dx%d", w, h);
	int x, y, sw, sh;
	EditorView_ScreenRect(&v, &x, &y, &sw, &sh);
	CHECK(sw <= AreaW && sh <= AreaH && x >= AreaX && y >= AreaY, "38%% inside the area: %d,%d %dx%d", x, y, sw, sh);

	// The levels: 30% is below the fit, so 38 takes its place, then 50, 80, 100, 200 ...
	const int up[] = { 50, 80, 100, 200, 300, 400, 500, 600, 700, 800, 800 };
	for (int z : up) {
		EditorView_StepZoom(&v, 1);
		CHECK(v.Zoom == z, "zoom in: %d, wanted %d", v.Zoom, z);
	}
	const int down[] = { 700, 600, 500, 400, 300, 200, 100, 80, 50, 38, 38 };
	for (int z : down) {
		EditorView_StepZoom(&v, -1);
		CHECK(v.Zoom == z, "zoom out: %d, wanted %d", v.Zoom, z);
	}

	EditorView_SetZoom(&v, 100);
	EditorView_Visible(&v, &w, &h);
	CHECK(w == AreaW && h == AreaH, "visible %dx%d", w, h);

	// Trimmed to the area: never drawn over the header or the panel.
	EditorView_ScreenRect(&v, &x, &y, &sw, &sh);
	CHECK(x == AreaX && y == AreaY && sw == AreaW && sh == AreaH, "screen rect %d,%d %dx%d", x, y, sw, sh);

	// The view follows the cursor and stops at the edges of the image.
	EditorView_MoveCursor(&v, -5, -5);
	CHECK(v.CursorX == 0 && v.CursorY == 0, "cursor clamped to 0,0: %d,%d", v.CursorX, v.CursorY);
	EditorView_SetCursor(&v, AreaW, 0);
	CHECK(v.ViewX == 1, "view scrolled to keep x %d in sight: %d", AreaW, v.ViewX);
	EditorView_SetCursor(&v, 10000, 10000);
	CHECK(v.CursorX == 639 && v.CursorY == 479, "cursor clamped to the image: %d,%d", v.CursorX, v.CursorY);
	CHECK(v.ViewX == 640 - AreaW && v.ViewY == 480 - AreaH, "view at the bottom right: %d,%d", v.ViewX, v.ViewY);

	// Zooming in keeps the cursor in sight.
	EditorView_SetZoom(&v, 400);
	EditorView_Visible(&v, &w, &h);
	CHECK(v.CursorX >= v.ViewX && v.CursorX < v.ViewX + w, "cursor x in view after zoom");
	CHECK(v.CursorY >= v.ViewY && v.CursorY < v.ViewY + h, "cursor y in view after zoom");
	EditorView_SetZoom(&v, 10000);
	CHECK(v.Zoom == EditorZoomMax, "zoom clamped to %d: %d", EditorZoomMax, v.Zoom);

	// Below 100% a pixel is still at least one screen pixel wide.
	EditorView_SetZoom(&v, 38);
	int a, b;
	EditorView_PixelSpan(&v, 2, &a, &b);
	CHECK(b == a + 1, "pixel span at 38%%: %d..%d", a, b);
	EditorView_SetZoom(&v, 300);
	EditorView_PixelSpan(&v, 2, &a, &b);
	CHECK(a == 6 && b == 9, "pixel span at 300%%: %d..%d", a, b);

	// Panning (the preview) moves the view only, inside the image.
	EditorView_SetZoom(&v, 100);
	EditorView_Pan(&v, -10000, -10000);
	CHECK(v.ViewX == 0 && v.ViewY == 0, "pan clamped to 0,0: %d,%d", v.ViewX, v.ViewY);
	CHECK(v.CursorX == 639, "pan does not move the cursor");
}

static void TestNotchViews() {
	EditorView v;
	EditorView_Init(&v, 16, 23, AreaX, AreaY, AreaW, AreaH);
	CHECK(v.Zoom == 800, "NOTCH fits at 800%%: %d", v.Zoom);
	CHECK(v.MinZoom == 100, "NOTCH zooms out to 100%%: %d", v.MinZoom);
	int x, y, w, h;
	EditorView_ScreenRect(&v, &x, &y, &w, &h);
	CHECK(w == 16 * 8 && h == 23 * 8, "NOTCH drawn %dx%d", w, h);
	CHECK(x == AreaX + (AreaW - w) / 2 && y == AreaY + (AreaH - h) / 2, "NOTCH centered in the area: %d,%d", x, y);
	CHECK(x >= AreaX && y >= AreaY && x + w <= AreaX + AreaW && y + h <= AreaY + AreaH, "NOTCH inside the area");

	// The 320x200 MS-DOS VGA screen: 176 pixels under the header.
	EditorView_Init(&v, 4, 16, 0, 24, 248, 176);
	CHECK(v.Zoom == 800, "NETNOTCH fits at 800%% on VGA: %d", v.Zoom);
	EditorView_SetCursor(&v, 3, 15);
	CHECK(v.ViewX == 0 && v.ViewY == 0, "a whole image never scrolls");
}

static Image MakeIndexed(int w, int h, unsigned char fill, std::vector<unsigned char> &store) {
	store.assign(w * h, fill);
	Image img;
	std::memset(&img, 0, sizeof(img));
	img.Width = w;
	img.Height = h;
	img.ImagePointer = &store[0];
	img.Loaded = true;
	return img;
}

static void TestCompose() {
	std::vector<unsigned char> s, n, nn, out(640 * 480);
	Image startup = MakeIndexed(640, 480, 1, s);
	Image notch = MakeIndexed(16, 23, 2, n);
	Image net = MakeIndexed(4, 16, 3, nn);

	Editor_ComposeStartup(&out[0], &startup, &notch, 0, &net, 0);
	CHECK(out == s, "no notches: the STARTUP image");

	Editor_ComposeStartup(&out[0], &startup, &notch, 2, &net, 1);
	CHECK(out[441 * 640 + 64] == 2, "first NOTCH at 64,441");
	CHECK(out[441 * 640 + 64 + 31] == 2, "second NOTCH ends at x 95");
	CHECK(out[441 * 640 + 64 + 32] == 1, "no third NOTCH");
	CHECK(out[(441 + 22) * 640 + 64] == 2, "NOTCH is 23 rows high");
	CHECK(out[32 * 640 + 288] == 3 && out[32 * 640 + 292] == 1, "one NETNOTCH at 288,32");

	// More than Hexen draws: clamped to 32 NOTCHes and 8 NETNOTCHes.
	Editor_ComposeStartup(&out[0], &startup, &notch, 1000, &net, 1000);
	CHECK(out[441 * 640 + 64 + 32 * 16 - 1] == 2 && out[441 * 640 + 64 + 32 * 16] == 1, "32 NOTCHes");
	CHECK(out[32 * 640 + 288 + 8 * 4 - 1] == 3 && out[32 * 640 + 288 + 8 * 4] == 1, "8 NETNOTCHes");

	Editor_ComposeStartup(&out[0], &startup, 0, 5, 0, 5);
	CHECK(out == s, "no notch images");
}

int main() {
	TestTabs();
	TestStartupView();
	TestNotchViews();
	TestCompose();
	if (g_failures) {
		std::fprintf(stderr, "%d failure(s)\n", g_failures);
		return 1;
	}
	std::printf("editor: ok\n");
	return 0;
}
