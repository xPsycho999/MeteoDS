#pragma once
#include <nds.h>
#include <gl2d.h>

// Rendering model (robust, no display-capture):
//   TOP screen  = 3D engine via GL2D (animated weather view), drawn every frame.
//   BOTTOM screen = sub 2D engine, a 16bpp bitmap background that we software-
//   draw into (tabs / lists / text). Redrawn only when the UI changes.
//
// Colours are 15-bit (RGB15); C15() converts from 8-bit-per-channel values.

#define C15(r, g, b) RGB15((r) >> 3, (g) >> 3, (b) >> 3)

// Set up video. Call once.
void gfxInit(void);

// --- TOP (GL2D) ---
void gfxBeginTop(void);   // begin 2D drawing on the top screen
void gfxEndFrame(void);   // end + flush + wait for VBlank

void gfxGradientV(int x1, int y1, int x2, int y2, int topColor, int bottomColor);
void gfxCircle(float cx, float cy, float r, int color);
void gfxThickLine(float x1, float y1, float x2, float y2, float thick, int color);

static inline void gfxBox(float x, float y, float w, float h, int color) {
	glBoxFilled((int)x, (int)y, (int)(x + w), (int)(y + h), color);
}
static inline void gfxTri(float x1, float y1, float x2, float y2,
                          float x3, float y3, int color) {
	glTriangleFilled((int)x1, (int)y1, (int)x2, (int)y2, (int)x3, (int)y3, color);
}

// --- BOTTOM (software 16bpp bitmap) ---
u16 *gfxBottomFB(void);                 // 256-wide framebuffer for the bottom screen
void gfxBotClear(int color);            // fill the whole bottom screen
void gfxBotRect(int x, int y, int w, int h, int color);
void gfxBotLine(int x1, int y1, int x2, int y2, int color);
