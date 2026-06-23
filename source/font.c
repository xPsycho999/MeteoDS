#include "font.h"
#include <nds.h>
#include <gl2d.h>
#include <string.h>

// Public-domain 8x8 bitmap font (Daniel Hepper / IBM VGA). Bit order is LSB =
// leftmost pixel. Included here only (one translation unit).
#include "font8x8_basic.h"        // font8x8_basic[128][8]   (ASCII 0x00-0x7F)
#include "font8x8_ext_latin.h"    // font8x8_ext_latin[96][8] (U+00A0-U+00FF)

#define CW   8
#define CH   8
#define COLS 16
#define TEXW 128
#define TEXH 128

static glImage g_glyph[256];      // 16x16 tiles of 8x8 in a 128x128 sheet
static u16     s_tex[TEXW * TEXH];

// Specials we expose, mapped to tiles 128.. (in this order). Index into
// font8x8_ext_latin is (codepoint - 0xA0).
static const unsigned short SPEC_CP[] = {
	0x00B0, 0x00B5, 0x00B2, 0x00B3,                 // ° µ ² ³
	0x00C4, 0x00D6, 0x00DC, 0x00E4, 0x00F6, 0x00FC, // Ä Ö Ü ä ö ü
	0x00DF                                          // ß
};
#define NSPEC ((int)(sizeof(SPEC_CP) / sizeof(SPEC_CP[0])))

static void blitGlyph(const char glyph[8], int tile) {
	int ox = (tile % COLS) * CW;
	int oy = (tile / COLS) * CH;
	for (int y = 0; y < 8; y++) {
		unsigned char b = (unsigned char)glyph[y];
		for (int x = 0; x < 8; x++)
			if (b & (1 << x))
				s_tex[(oy + y) * TEXW + (ox + x)] = 0x8000 | 0x7FFF; // opaque white
	}
}

void fontInit(void) {
	memset(s_tex, 0, sizeof(s_tex));
	for (int c = 0; c < 128; c++)
		blitGlyph(font8x8_basic[c], c);
	for (int i = 0; i < NSPEC; i++)
		blitGlyph(font8x8_ext_latin[SPEC_CP[i] - 0xA0], 128 + i);

	glLoadTileSet(g_glyph, CW, CH, TEXW, TEXH,
	              GL_RGBA, TEXTURE_SIZE_128, TEXTURE_SIZE_128,
	              TEXGEN_TEXCOORD | GL_TEXTURE_WRAP_S | GL_TEXTURE_WRAP_T,
	              0, NULL, s_tex);
}

static int tileOf(unsigned int cp) {
	if (cp < 128) return (int)cp;
	for (int i = 0; i < NSPEC; i++)
		if (SPEC_CP[i] == cp) return 128 + i;
	return '?';
}

int fontText(int x, int y, const char *utf8) {
	const unsigned char *p = (const unsigned char *)utf8;
	int startx = x;
	while (*p) {
		unsigned int cp;
		if (*p < 0x80) {
			cp = *p; p++;
		} else if ((*p & 0xE0) == 0xC0 && p[1]) {
			cp = ((unsigned int)(*p & 0x1F) << 6) | (p[1] & 0x3F); p += 2;
		} else {
			cp = '?'; p++;
		}
		if (cp != ' ')
			glSprite(x, y, GL_FLIP_NONE, &g_glyph[tileOf(cp)]);
		x += CW;
	}
	return x - startx;
}

// Raw 8-byte glyph rows for a code point (for software blitting).
static const char *glyphRow(unsigned int cp) {
	if (cp < 128) return font8x8_basic[cp];
	for (int i = 0; i < NSPEC; i++)
		if (SPEC_CP[i] == cp) return font8x8_ext_latin[SPEC_CP[i] - 0xA0];
	return font8x8_basic['?'];
}

void fontBlit(u16 *fb, int fbw, int x, int y, int color, const char *utf8) {
	u16 v = 0x8000 | (u16)color;
	const unsigned char *p = (const unsigned char *)utf8;
	while (*p) {
		unsigned int cp;
		if (*p < 0x80) {
			cp = *p; p++;
		} else if ((*p & 0xE0) == 0xC0 && p[1]) {
			cp = ((unsigned int)(*p & 0x1F) << 6) | (p[1] & 0x3F); p += 2;
		} else {
			cp = '?'; p++;
		}
		const char *g = glyphRow(cp);
		for (int row = 0; row < 8; row++) {
			unsigned char bits = (unsigned char)g[row];
			int py = y + row;
			if (py < 0 || py >= 192) continue;
			for (int col = 0; col < 8; col++) {
				if (bits & (1 << col)) {
					int px = x + col;
					if (px >= 0 && px < fbw) fb[py * fbw + px] = v;
				}
			}
		}
		x += CW;
	}
}

int fontWidth(const char *utf8) {
	const unsigned char *p = (const unsigned char *)utf8;
	int n = 0;
	while (*p) {
		if (*p < 0x80) p++;
		else if ((*p & 0xE0) == 0xC0 && p[1]) p += 2;
		else p++;
		n++;
	}
	return n * CW;
}
