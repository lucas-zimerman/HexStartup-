#include <string.h>

#include "EditorModel.h"

const char *EditorTab_Name(int tab) {
	switch (tab) {
	case EDITOR_TAB_TITLE:    return "TITLE";
	case EDITOR_TAB_NOTCH:    return "NOTCH";
	case EDITOR_TAB_NETNOTCH: return "NETNOTCH";
	case EDITOR_TAB_PREVIEW:  return "PREVIEW";
	}
	return "";
}

int EditorTab_Next(int current, const bool available[EDITOR_TAB_COUNT]) {
	for (int i = 1; i <= EDITOR_TAB_COUNT; i++) {
		int tab = (current + i) % EDITOR_TAB_COUNT;
		if (available[tab]) {
			return tab;
		}
	}
	return current;
}

static int Clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

static const int ZoomLevels[] = { 30, 50, 80, 100, 200, 300, 400, 500, 600, 700, 800 };
static const int ZoomLevelCount = sizeof(ZoomLevels) / sizeof(ZoomLevels[0]);

void EditorView_Visible(const EditorView *v, int *w, int *h) {
	*w = v->AreaW * 100 / v->Zoom;
	*h = v->AreaH * 100 / v->Zoom;
	if (*w > v->ImageW) *w = v->ImageW;
	if (*h > v->ImageH) *h = v->ImageH;
}

void EditorView_ScreenRect(const EditorView *v, int *x, int *y, int *w, int *h) {
	int vw, vh;
	EditorView_Visible(v, &vw, &vh);
	*w = vw * v->Zoom / 100;
	*h = vh * v->Zoom / 100;
	*x = v->AreaX + (vw == v->ImageW ? (v->AreaW - *w) / 2 : 0);
	*y = v->AreaY + (vh == v->ImageH ? (v->AreaH - *h) / 2 : 0);
}

// Keeps the view inside the image and, with keepCursor, the cursor inside the view.
static void FixView(EditorView *v, bool keepCursor) {
	int vw, vh;
	EditorView_Visible(v, &vw, &vh);
	if (keepCursor) {
		if (v->CursorX < v->ViewX) v->ViewX = v->CursorX;
		if (v->CursorY < v->ViewY) v->ViewY = v->CursorY;
		if (v->CursorX >= v->ViewX + vw) v->ViewX = v->CursorX - vw + 1;
		if (v->CursorY >= v->ViewY + vh) v->ViewY = v->CursorY - vh + 1;
	}
	v->ViewX = Clamp(v->ViewX, 0, v->ImageW - vw);
	v->ViewY = Clamp(v->ViewY, 0, v->ImageH - vh);
}

void EditorView_Init(EditorView *v, int imageW, int imageH, int areaX, int areaY, int areaW, int areaH) {
	v->ImageW = imageW;
	v->ImageH = imageH;
	v->AreaX = areaX;
	v->AreaY = areaY;
	v->AreaW = areaW;
	v->AreaH = areaH;
	int fit = 100;
	if (imageW > 0 && imageH > 0) {
		int fx = areaW * 100 / imageW, fy = areaH * 100 / imageH;
		fit = fx < fy ? fx : fy;
	}
	v->MinZoom = Clamp(fit, 1, 100);
	v->Zoom = v->MinZoom;
	for (int i = 0; i < ZoomLevelCount; i++) {
		if (ZoomLevels[i] <= fit && ZoomLevels[i] > v->Zoom) v->Zoom = ZoomLevels[i];
	}
	v->ViewX = v->ViewY = 0;
	v->CursorX = v->CursorY = 0;
	FixView(v, true);
}

void EditorView_SetCursor(EditorView *v, int x, int y) {
	v->CursorX = Clamp(x, 0, v->ImageW - 1);
	v->CursorY = Clamp(y, 0, v->ImageH - 1);
	FixView(v, true);
}

void EditorView_MoveCursor(EditorView *v, int dx, int dy) {
	EditorView_SetCursor(v, v->CursorX + dx, v->CursorY + dy);
}

void EditorView_Pan(EditorView *v, int dx, int dy) {
	v->ViewX += dx;
	v->ViewY += dy;
	FixView(v, false);
}

void EditorView_SetZoom(EditorView *v, int zoom) {
	v->Zoom = Clamp(zoom, v->MinZoom, EditorZoomMax);
	FixView(v, true);
}

void EditorView_StepZoom(EditorView *v, int dir) {
	int next = dir > 0 ? EditorZoomMax : v->MinZoom;
	for (int i = 0; i < ZoomLevelCount; i++) {
		int z = ZoomLevels[i];
		if (dir > 0 && z > v->Zoom && z < next) next = z;
		if (dir < 0 && z < v->Zoom && z > next) next = z;
	}
	EditorView_SetZoom(v, next);
}

void EditorView_PixelSpan(const EditorView *v, int p, int *start, int *end) {
	*start = p * v->Zoom / 100;
	*end = (p + 1) * v->Zoom / 100;
	if (*end <= *start) *end = *start + 1;
}

void Hexen_NotchLayout(int notchWidth, int *x, int *y, int *count) {
	if (notchWidth == 4) {
		*x = 288;
		*y = 32;
		*count = (4 * 8) / notchWidth;
	}
	else {
		*x = 64;
		*y = 441;
		*count = notchWidth > 0 ? (16 * 32) / notchWidth : 0;
	}
}

static void DrawNotches(unsigned char *out, const Image *notch, int notches) {
	if (!notch || !notch->ImagePointer) {
		return;
	}
	int x0, y0, count;
	Hexen_NotchLayout(notch->Width, &x0, &y0, &count);
	if (notches > count) notches = count;
	const unsigned char *src = (const unsigned char*)notch->ImagePointer;
	for (int n = 0; n < notches; n++) {
		for (unsigned int y = 0; y < notch->Height; y++) {
			int sy = y0 + (int)y;
			if (sy < 0 || sy >= 480) continue;
			for (unsigned int x = 0; x < notch->Width; x++) {
				int sx = x0 + n * (int)notch->Width + (int)x;
				if (sx < 0 || sx >= 640) continue;
				out[sy * 640 + sx] = src[y * notch->Width + x];
			}
		}
	}
}

void Editor_ComposeStartup(unsigned char *out, const Image *startup, const Image *notch, int notches, const Image *netNotch,
	int netNotches) {
	if (startup && startup->ImagePointer && startup->Width == 640 && startup->Height == 480) {
		memcpy(out, startup->ImagePointer, 640 * 480);
	}
	else {
		memset(out, 0, 640 * 480);
	}
	DrawNotches(out, notch, notches);
	DrawNotches(out, netNotch, netNotches);
}
