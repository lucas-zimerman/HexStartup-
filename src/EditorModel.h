#pragma once
#include "Image.h"

// The editor without the screen: which views exist, what part of the image is shown and where the cursor is. Kept apart
// from Editor.cpp (the MT2D drawing and keys) so the tests can run it.

// The views of the editor, in the order TAB goes through them.
enum EditorTab {
	EDITOR_TAB_TITLE,    // the STARTUP image, editable
	EDITOR_TAB_NOTCH,    // the NOTCH image, editable (only when there is one)
	EDITOR_TAB_NETNOTCH, // the NETNOTCH image, editable (only when there is one)
	EDITOR_TAB_PREVIEW,  // the STARTUP screen with the notches filling in, like Hexen
	EDITOR_TAB_COUNT
};

const char *EditorTab_Name(int tab);

// The view after current that is available, wrapping around. current itself when it is the only one.
int EditorTab_Next(int current, const bool available[EDITOR_TAB_COUNT]);

// Zoom, in percent: screen pixels (of the 320x240 MT2D sprite screen) per 100 image pixels. The levels are 30, 50, 80,
// 100, 200 ... 800, but a view never goes below the zoom that shows the whole image (MinZoom): an image that only fits
// at 35% gets 35, 50, 80 ...
static const int EditorZoomMax = 800;

// The part of an image shown in an area of the screen, and the pixel under the cursor.
struct EditorView {
	int ImageW, ImageH;           // size of the image
	int AreaX, AreaY, AreaW, AreaH; // the screen area the image is trimmed to
	int Zoom;                     // percent
	int MinZoom;                  // percent, the zoom that shows the whole image (100 at most)
	int ViewX, ViewY;             // top left image pixel shown
	int CursorX, CursorY;         // image pixel under the cursor
};

// Starts with the cursor at the top left pixel and the largest zoom level (up to EditorZoomMax) that shows the whole
// image, MinZoom when only that one does.
void EditorView_Init(EditorView *v, int imageW, int imageH, int areaX, int areaY, int areaW, int areaH);

// How many image pixels are shown across and down (never more than the image).
void EditorView_Visible(const EditorView *v, int *w, int *h);

// Where the shown part goes on the screen: the top left corner of the area, centered when it is smaller than the area.
void EditorView_ScreenRect(const EditorView *v, int *x, int *y, int *w, int *h);

// Moves the cursor (clamped to the image) and scrolls the view so it stays in sight.
void EditorView_MoveCursor(EditorView *v, int dx, int dy);
void EditorView_SetCursor(EditorView *v, int x, int y);

// Moves the view without the cursor (the preview, which has no cursor), clamped to the image.
void EditorView_Pan(EditorView *v, int dx, int dy);

// Changes the zoom (clamped to MinZoom..EditorZoomMax), keeping the cursor in sight.
void EditorView_SetZoom(EditorView *v, int zoom);
// The next zoom level up (dir > 0) or down (dir < 0).
void EditorView_StepZoom(EditorView *v, int dir);

// The screen pixels [*start, *end) of image pixel p of the view along one axis (p relative to the view): at least one
// pixel wide, also when the zoom is below 100%.
void EditorView_PixelSpan(const EditorView *v, int p, int *start, int *end);

// Where the notches go on the 640x480 startup screen and how many fit, as in the ZDoom start screen
// (startscreen_hexen.cpp): 16 * 32 / 16 = 32 NOTCHes from (64,441), 4 * 8 / 4 = 8 NETNOTCHes from (288,32).
void Hexen_NotchLayout(int notchWidth, int *x, int *y, int *count);

// Writes into out (640 * 480 palette indexes) the STARTUP image with the first notches drawn over it: at most
// notches NOTCHes and netNotches NETNOTCHes, each clamped to how many Hexen draws. notch / netNotch can be 0.
void Editor_ComposeStartup(unsigned char *out, const Image *startup, const Image *notch, int notches, const Image *netNotch,
	int netNotches);
