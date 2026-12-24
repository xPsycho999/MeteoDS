#include "gfx.h"
#include <math.h>

#define PI 3.14159265f
#define BOT_W 256
#define BOT_H 192

static u16 *s_botfb;

void gfxInit(void) {
	videoSetMode(MODE_5_3D);          // main engine (top): 3D on BG0
	videoSetModeSub(MODE_5_2D);       // sub engine (bottom): 2D
	vramSetBankA(VRAM_A_TEXTURE);     // texture VRAM for the GL2D font sheet
	vramSetBankC(VRAM_C_SUB_BG);      // bottom bitmap background
	int bg = bgInitSub(2, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
	s_botfb = bgGetGfxPtr(bg);
	glScreen2D();
}

// --- TOP (GL2D) ---
void gfxBeginTop(void) { glBegin2D(); }

void gfxEndFrame(void) {
	glEnd2D();
	glFlush(0);
	// Not swiWaitForVBlank(): dswifi runs in its own thread on this CPU and gets
	// no time unless the main thread yields.
	cothread_yield_irq(IRQ_VBLANK);
}

void gfxGradientV(int x1, int y1, int x2, int y2, int topColor, int bottomColor) {
	glBoxFilledGradient(x1, y1, x2, y2, topColor, topColor, bottomColor, bottomColor);
}

void gfxCircle(float cx, float cy, float r, int color) {
	const int SEG = 12;
	float px = cx + r, py = cy;
	for (int i = 1; i <= SEG; i++) {
		float a = (float)i / SEG * 2.0f * PI;
		float nx = cx + cosf(a) * r;
		float ny = cy + sinf(a) * r;
		glTriangleFilled((int)cx, (int)cy, (int)px, (int)py, (int)nx, (int)ny, color);
		px = nx; py = ny;
	}
}

void gfxThickLine(float x1, float y1, float x2, float y2, float thick, int color) {
	float dx = x2 - x1, dy = y2 - y1;
	float len = sqrtf(dx * dx + dy * dy);
	if (len < 0.001f) return;
	float nx = -dy / len * thick * 0.5f;
	float ny =  dx / len * thick * 0.5f;
	glTriangleFilled((int)(x1 + nx), (int)(y1 + ny), (int)(x1 - nx), (int)(y1 - ny),
	                 (int)(x2 - nx), (int)(y2 - ny), color);
	glTriangleFilled((int)(x1 + nx), (int)(y1 + ny), (int)(x2 - nx), (int)(y2 - ny),
	                 (int)(x2 + nx), (int)(y2 + ny), color);
}

// --- BOTTOM (software 16bpp bitmap) ---
u16 *gfxBottomFB(void) { return s_botfb; }

void gfxBotClear(int color) {
	u16 v = 0x8000 | (u16)color;
	for (int i = 0; i < BOT_W * BOT_H; i++) s_botfb[i] = v;
}

void gfxBotRect(int x, int y, int w, int h, int color) {
	u16 v = 0x8000 | (u16)color;
	for (int yy = y; yy < y + h; yy++) {
		if (yy < 0 || yy >= BOT_H) continue;
		for (int xx = x; xx < x + w; xx++) {
			if (xx < 0 || xx >= BOT_W) continue;
			s_botfb[yy * BOT_W + xx] = v;
		}
	}
}

void gfxBotLine(int x1, int y1, int x2, int y2, int color) {
	u16 v = 0x8000 | (u16)color;
	int dx = x2 - x1, dy = y2 - y1;
	int steps = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
	if (steps == 0) {
		if (x1 >= 0 && x1 < BOT_W && y1 >= 0 && y1 < BOT_H) s_botfb[y1 * BOT_W + x1] = v;
		return;
	}
	for (int i = 0; i <= steps; i++) {
		int x = x1 + dx * i / steps;
		int y = y1 + dy * i / steps;
		if (x >= 0 && x < BOT_W && y >= 0 && y < BOT_H) s_botfb[y * BOT_W + x] = v;
	}
}
