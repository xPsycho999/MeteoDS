#pragma once
#include <nds.h>

// Text rendering through GL2D using the public-domain font8x8 bitmap font
// (Daniel Hepper / IBM VGA, Public Domain) — a uniform 8x8 pixel font that
// includes the German letters and °, µ, ², ³. Input is UTF-8.

// Build the font texture in VRAM. Call once, after glScreen2D() and after a
// texture VRAM bank is assigned (gfxInit does both).
void fontInit(void);

// Draw a UTF-8 string at (x, y) in white, 8 px per glyph. Returns the width.
// Must be called between glBegin2D()/glEnd2D().
int fontText(int x, int y, const char *utf8);

// Pixel width a string would occupy (8 px per glyph).
int fontWidth(const char *utf8);

// Software-blit a UTF-8 string into a 16bpp framebuffer (for the bottom screen's
// 2D bitmap UI). `fbw` is the framebuffer stride in pixels; `color` is RGB15
// (the opaque bit is added). Pixels outside [0,fbw) x [0,192) are clipped.
void fontBlit(u16 *fb, int fbw, int x, int y, int color, const char *utf8);
