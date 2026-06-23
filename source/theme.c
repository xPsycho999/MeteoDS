#include "theme.h"
#include "gfx.h"   // C15()

// Coarse weather "family" used for theming and icon selection.
typedef enum {
	FAM_CLEAR, FAM_PARTLY, FAM_CLOUD, FAM_FOG,
	FAM_RAIN, FAM_SNOW, FAM_THUNDER
} WxFamily;

static WxFamily familyOf(int code) {
	switch (code) {
		case 0:                          return FAM_CLEAR;
		case 1: case 2:                  return FAM_PARTLY;
		case 3:                          return FAM_CLOUD;
		case 45: case 48:                return FAM_FOG;
		case 51: case 53: case 55:
		case 56: case 57:
		case 61: case 63: case 65:
		case 66: case 67:
		case 80: case 81: case 82:       return FAM_RAIN;
		case 71: case 73: case 75:
		case 77: case 85: case 86:       return FAM_SNOW;
		case 95: case 96: case 99:       return FAM_THUNDER;
		default:                         return FAM_CLOUD;
	}
}

Theme themeFor(int code, int is_day) {
	Theme t;
	t.textPrimary   = C15(0xFF, 0xFF, 0xFF);
	t.textSecondary = C15(0xD7, 0xE0, 0xEC);

	WxFamily fam = familyOf(code);

	if (!is_day) {
		switch (fam) {
			case FAM_CLEAR:
				t.skyTop = C15(0x0b, 0x1b, 0x44); t.skyBottom = C15(0x1d, 0x2e, 0x5e); break;
			case FAM_THUNDER:
				t.skyTop = C15(0x16, 0x14, 0x28); t.skyBottom = C15(0x2a, 0x27, 0x3f); break;
			case FAM_RAIN: case FAM_SNOW: case FAM_FOG: case FAM_CLOUD:
			default:
				t.skyTop = C15(0x13, 0x1c, 0x33); t.skyBottom = C15(0x26, 0x30, 0x49); break;
		}
		t.textSecondary = C15(0xC2, 0xCC, 0xDC);
		return t;
	}

	switch (fam) {
		case FAM_CLEAR:
			t.skyTop = C15(0x2f, 0x80, 0xd6); t.skyBottom = C15(0x8f, 0xc7, 0xf0); break;
		case FAM_PARTLY:
			t.skyTop = C15(0x4c, 0x84, 0xbf); t.skyBottom = C15(0x9a, 0xc0, 0xdc); break;
		case FAM_CLOUD:
			t.skyTop = C15(0x6b, 0x79, 0x8c); t.skyBottom = C15(0xa7, 0xb2, 0xc1); break;
		case FAM_FOG:
			t.skyTop = C15(0x82, 0x8b, 0x96); t.skyBottom = C15(0xbe, 0xc4, 0xcb); break;
		case FAM_RAIN:
			t.skyTop = C15(0x44, 0x55, 0x6b); t.skyBottom = C15(0x77, 0x88, 0x9e); break;
		case FAM_SNOW:
			t.skyTop = C15(0x7d, 0x8f, 0xa6); t.skyBottom = C15(0xc9, 0xd6, 0xe4); break;
		case FAM_THUNDER:
			t.skyTop = C15(0x39, 0x36, 0x52); t.skyBottom = C15(0x67, 0x63, 0x82); break;
	}
	return t;
}
