/*---------------------------------------------------------------------------------

    MeteoDS - a weather app for the Nintendo DS/DSi.
    Port of the 3DS app Meteo3DS (libctru/citro2d) to libnds + BlocksDS.

    Copyright (C) 2026 xPsycho999
    GPL-3.0-or-later. See <https://www.gnu.org/licenses/>.

    TOP (GL2D, animated): weather view of the active city, units applied at draw
    time. BOTTOM (software 2D bitmap, touch): tabs Heute / 7 Tage / Luft /
    Staedte, a custom QWERTY touch keyboard for city search, and a SELECT
    settings overlay (degC/degF, km/h <-> m/s). Cities + units persist to SD.
    D-pad Left/Right switches city; L/R switches tabs; A = refetch; SELECT =
    settings; START = exit.

---------------------------------------------------------------------------------*/

#include <nds.h>
#include <fat.h>

#include <stdio.h>
#include <string.h>
#include <math.h>

#include "weather.h"
#include "geocode.h"
#include "config.h"
#include "wifi.h"
#include "i18n.h"
#include "gfx.h"
#include "theme.h"
#include "bignum.h"
#include "icons.h"
#include "font.h"

#define MAX_CITIES 6
#define CITY_Y0    30
#define CITY_ROWH  22

typedef enum { TAB_TODAY, TAB_HOURLY, TAB_DAILY, TAB_AIR, TAB_CITIES, TAB_COUNT } Tab;

typedef struct {
	City     cities[MAX_CITIES];
	int      nCities;
	int      active;
	Forecast fc;
	int      tab;
	float    anim;
	bool     unitF, windMs;
	bool     kbActive;
	bool     settingsOpen;
	bool     creditsOpen;
	char     kbBuf[40];
	char     status[48];
} AppState;

static const char *g_topMsg = NULL;

#define COL_BG     C15(0x1c, 0x24, 0x33)
#define COL_WHITE  C15(0xFF, 0xFF, 0xFF)
#define COL_FAINT  C15(0xB8, 0xC4, 0xD4)
#define COL_ACCENT C15(0x6f, 0xb0, 0xf0)
#define COL_ACTIVE C15(0x2f, 0x80, 0xd6)
#define COL_TAB    C15(0x26, 0x2f, 0x3d)
#define COL_KEY    C15(0x33, 0x3d, 0x4e)
#define COL_DEL    C15(0xe0, 0x6c, 0x6c)
#define COL_OK     C15(0x4c, 0xc1, 0x6a)

static int ri(double v) { return (int)lround(v); }

// Unit-aware display (data stored metric, converted at draw time).
static int tDisp(AppState *s, double c) { return ri(s->unitF ? c * 9.0 / 5.0 + 32.0 : c); }
static const char *tU(AppState *s)      { return s->unitF ? "\xC2\xB0""F" : "\xC2\xB0""C"; }
static int wDisp(AppState *s, double k)  { return ri(s->windMs ? k / 3.6 : k); }
static const char *wU(AppState *s)      { return s->windMs ? "m/s" : "km/h"; }

static void fmtHM(long utc, long off, char *out, size_t cap) {
	long l = utc + off, h = (l / 3600) % 24, m = (l / 60) % 60;
	if (h < 0) h += 24;
	if (m < 0) m += 60;
	snprintf(out, cap, "%02ld:%02ld", h, m);
}

static const char *weekday(long utc, long off) {
	static const char *de[7] = { "So", "Mo", "Di", "Mi", "Do", "Fr", "Sa" };
	static const char *en[7] = { "Su", "Mo", "Tu", "We", "Th", "Fr", "Sa" };
	long days = (utc + off) / 86400;
	int i = (int)(((days + 4) % 7 + 7) % 7);
	return (g_lang == LANG_DE ? de : en)[i];
}

static int aqiColor(int aqi) {
	if (aqi < 0)   return C15(0x8a, 0x97, 0xa8);
	if (aqi <= 20) return C15(0x4c, 0xc1, 0x6a);
	if (aqi <= 40) return C15(0xa8, 0xc8, 0x4c);
	if (aqi <= 60) return C15(0xe6, 0xc2, 0x3c);
	if (aqi <= 80) return C15(0xe6, 0x8a, 0x3c);
	if (aqi <= 100) return C15(0xe0, 0x4c, 0x4c);
	return C15(0xa0, 0x3c, 0x8c);
}

static void redrawBottom(AppState *s);   // fwd

// --- city store actions -------------------------------------------------------
static void persist(AppState *s) {
	bool ok = configSave(s->cities, s->nCities, s->active, s->unitF, s->windMs, g_lang);
	snprintf(s->status, sizeof(s->status), "%s", ok ? "" : tr("Speichern fehlgeschlagen", "Could not save"));
}

static void drawTopMsg(const char *msg, const char *hint) {
	gfxBeginTop();
	gfxGradientV(0, 0, 255, 191, C15(0x14, 0x1e, 0x3c), C15(0x26, 0x30, 0x49));
	fontText(8, 90, msg);
	if (hint) fontText(8, 108, hint);
	gfxEndFrame();
}

static bool wifiProgress(int attempt, int attempts) {
	char msg[48];
	snprintf(msg, sizeof(msg), tr("Verbinde WLAN... (%d/%d)", "Connecting WiFi... (%d/%d)"), attempt, attempts);
	drawTopMsg(msg, tr("B = Abbrechen", "B = cancel"));
	scanKeys();
	return !(keysDown() & KEY_B);
}

static void fetchActive(AppState *s) {
	g_topMsg = tr("Lade Wetter...", "Loading weather...");
	redrawBottom(s);
	drawTopMsg(g_topMsg, NULL);
	weatherFetch(&s->cities[s->active], &s->fc);
	if (s->fc.now.ok) airFetch(&s->cities[s->active], &s->fc.air);
	g_topMsg = NULL;
}

static void citySwitch(AppState *s, int idx) {
	if (idx < 0 || idx >= s->nCities || idx == s->active) return;
	s->active = idx;
	persist(s);
	fetchActive(s);
}

static void cityAdd(AppState *s, const City *c) {
	if (s->nCities >= MAX_CITIES) { snprintf(s->status, sizeof(s->status), "%s", tr("Liste voll", "List full")); return; }
	s->cities[s->nCities] = *c;
	s->active = s->nCities;
	s->nCities++;
	persist(s);
	fetchActive(s);
}

static void cityDelete(AppState *s, int idx) {
	if (idx < 0 || idx >= s->nCities || s->nCities <= 1) return;
	for (int i = idx; i < s->nCities - 1; i++) s->cities[i] = s->cities[i + 1];
	s->nCities--;
	if (s->active >= s->nCities) s->active = s->nCities - 1;
	else if (s->active > idx)    s->active--;
	persist(s);
	fetchActive(s);
}

// --- TOP screen ---------------------------------------------------------------
static void drawTop(AppState *s) {
	const Forecast *fc = &s->fc;
	const int dark = C15(0x10, 0x16, 0x24);

	if (!fc->now.ok) {
		gfxGradientV(0, 0, 255, 191, C15(0x2b, 0x2f, 0x3a), C15(0x40, 0x45, 0x52));
		fontText(8, 86, g_topMsg ? g_topMsg : tr("Fehler beim Abruf", "Fetch error"));
		if (!g_topMsg && fc->now.err[0]) fontText(8, 104, fc->now.err);
		return;
	}

	const CurrentWx *n = &fc->now;
	Theme th = themeFor(n->weather_code, n->is_day);
	gfxGradientV(0, 0, 255, 191, th.skyTop, th.skyBottom);

	gfxBox(0, 0, 256, 16, dark);
	fontText(6, 4, s->cities[s->active].name);
	if (s->nCities > 1) {
		char idx[8];
		snprintf(idx, sizeof(idx), "%d/%d", s->active + 1, s->nCities);
		fontText(224, 4, idx);
	}

	iconDraw(n->weather_code, n->is_day, 198.0f, 74.0f, 42.0f, s->anim);
	drawBigTemp(14.0f, 48.0f, 72.0f, th.textPrimary, th.skyTop, tDisp(s, n->temp));

	gfxBox(0, 138, 256, 54, dark);
	char l[32], r[32];
	fontText(8, 143, wmoText(n->weather_code, n->is_day));
	snprintf(l, sizeof(l), tr("Gef\xC3\xBChlt %d%s", "Feels %d%s"), tDisp(s, n->feels), tU(s));
	snprintf(r, sizeof(r), tr("Luftf. %d%%", "Humid. %d%%"), ri(n->humidity));
	fontText(8, 161, l);
	fontText(148, 161, r);
	snprintf(l, sizeof(l), "Wind %d %s %s", wDisp(s, n->wind), wU(s), windDir(n->wind_dir));
	snprintf(r, sizeof(r), "UV %d", n->uv);
	fontText(8, 177, l);
	fontText(148, 177, r);
}

// --- hourly graph tab -----------------------------------------------------------
static void tabHourly(AppState *s, u16 *fb) {
	const Forecast *fc = &s->fc;
	fontBlit(fb, 256, 8, 8, COL_WHITE, tr("St\xC3\xBCndlich", "Hourly"));
	int n = fc->n_hours; if (n > 6) n = 6;
	if (n <= 0) { fontBlit(fb, 256, 8, 40, COL_FAINT, tr("Keine Daten", "No data")); return; }

	const int barCol  = C15(0x33, 0x5d, 0x86);
	const int rainCol = C15(0x57, 0xB2, 0xF2);
	const int lineCol = C15(0xFF, 0xC8, 0x4a);

	int x0 = 24, x1 = 232;   // leaves room for a 4-char label ("-12°", "100%") at both ends
	int colW = (n > 1) ? (x1 - x0) / (n - 1) : 0;
	int baseY = 148, graphTop = 46, graphH = 64;

	// Keep the curve above the rain labels: they sit on top of the bars.
	for (int i = 0; i < n; i++) {
		int prob = fc->hours[i].precip_prob;
		if (prob < 20) continue;
		int room = baseY - (prob * 40) / 100 - 12 - 6 - graphTop;
		if (room < graphH) graphH = room;
	}

	double tmn = 1e9, tmx = -1e9;
	for (int i = 0; i < n; i++) {
		double t = fc->hours[i].temp;
		if (t < tmn) tmn = t;
		if (t > tmx) tmx = t;
	}
	double range = tmx - tmn; if (range < 1.0) range = 1.0;

	for (int i = 0; i < n; i++) {
		const HourWx *h = &fc->hours[i];
		int cx = x0 + i * colW;
		int bh = (h->precip_prob * 40) / 100;
		if (bh > 0) gfxBotRect(cx - 6, baseY - bh, 12, bh, barCol);
		if (h->precip_prob >= 20) {
			char pp[8]; snprintf(pp, sizeof(pp), "%d%%", h->precip_prob);
			fontBlit(fb, 256, cx - fontWidth(pp) / 2, baseY - bh - 12, rainCol, pp);
		}
		char hm[8]; fmtHM(h->t, fc->utc_offset, hm, sizeof(hm)); hm[2] = '\0';
		fontBlit(fb, 256, cx - 8, baseY + 6, COL_FAINT, hm);
	}
	gfxBotRect(x0 - 8, baseY, x1 - x0 + 16, 1, COL_FAINT);

	int px = 0, py = 0;
	for (int i = 0; i < n; i++) {
		int cx = x0 + i * colW;
		int cy = graphTop + (int)((1.0 - (fc->hours[i].temp - tmn) / range) * graphH);
		if (i > 0) {
			gfxBotLine(px, py, cx, cy, lineCol);
			gfxBotLine(px, py + 1, cx, cy + 1, lineCol);
		}
		px = cx; py = cy;
	}
	for (int i = 0; i < n; i++) {
		int cx = x0 + i * colW;
		int cy = graphTop + (int)((1.0 - (fc->hours[i].temp - tmn) / range) * graphH);
		gfxBotRect(cx - 2, cy - 2, 5, 5, lineCol);
		char tb[8]; snprintf(tb, sizeof(tb), "%d\xC2\xB0", tDisp(s, fc->hours[i].temp));
		fontBlit(fb, 256, cx - fontWidth(tb) / 2, cy - 18, COL_WHITE, tb);
	}
}

// --- on-screen keyboard (QWERTY) ----------------------------------------------
static const char *KB_ROW[3][10] = {
	{ "Q","W","E","R","T","Y","U","I","O","P" },
	{ "A","S","D","F","G","H","J","K","L","\xC3\x84" },              // ..Ä
	{ "Z","X","C","V","B","N","M","\xC3\x96","\xC3\x9C","\xC3\x9F" }, // ..ÖÜß
};
#define KB_X0  3
#define KB_KW  25
#define KB_KH  22
static const int KB_ROWY[3] = { 36, 62, 88 };
#define KB_FY  116

static void kbAppend(AppState *s, const char *str) {
	if (strlen(s->kbBuf) + strlen(str) < sizeof(s->kbBuf) - 1) strcat(s->kbBuf, str);
}
static void kbBackspace(AppState *s) {
	int n = strlen(s->kbBuf);
	if (n == 0) return;
	n--;
	while (n > 0 && ((unsigned char)s->kbBuf[n] & 0xC0) == 0x80) n--;
	s->kbBuf[n] = '\0';
}

static void drawKeyboard(AppState *s, u16 *fb) {
	fontBlit(fb, 256, 8, 6, COL_FAINT, tr("Stadt suchen:", "Search city:"));
	gfxBotRect(8, 18, 240, 12, C15(0x12, 0x18, 0x24));
	fontBlit(fb, 256, 10, 20, COL_WHITE, s->kbBuf[0] ? s->kbBuf : "_");
	for (int r = 0; r < 3; r++)
		for (int k = 0; k < 10; k++) {
			int x = KB_X0 + k * KB_KW, y = KB_ROWY[r];
			gfxBotRect(x, y, KB_KW - 2, KB_KH - 2, COL_KEY);
			fontBlit(fb, 256, x + 8, y + 7, COL_WHITE, KB_ROW[r][k]);
		}
	gfxBotRect(KB_X0,       KB_FY, 96, KB_KH - 2, COL_KEY); fontBlit(fb, 256, KB_X0 + 36,  KB_FY + 7, COL_WHITE, tr("Leer", "Space"));
	gfxBotRect(KB_X0 + 100, KB_FY, 44, KB_KH - 2, COL_KEY); fontBlit(fb, 256, KB_X0 + 116, KB_FY + 7, COL_WHITE, "<-");
	gfxBotRect(KB_X0 + 148, KB_FY, 44, KB_KH - 2, COL_OK);  fontBlit(fb, 256, KB_X0 + 160, KB_FY + 7, COL_WHITE, "OK");
	gfxBotRect(KB_X0 + 196, KB_FY, 54, KB_KH - 2, COL_DEL); fontBlit(fb, 256, KB_X0 + 202, KB_FY + 7, COL_WHITE, tr("Abbr", "Esc"));
	if (s->status[0]) fontBlit(fb, 256, 8, 150, COL_ACCENT, s->status);
}

static int kbTouch(AppState *s, int px, int py) {
	for (int r = 0; r < 3; r++)
		if (py >= KB_ROWY[r] && py < KB_ROWY[r] + KB_KH - 2) {
			int k = (px - KB_X0) / KB_KW;
			if (k >= 0 && k < 10) { kbAppend(s, KB_ROW[r][k]); return 0; }
		}
	if (py >= KB_FY && py < KB_FY + KB_KH - 2) {
		if (px < KB_X0 + 96)       kbAppend(s, " ");
		else if (px < KB_X0 + 144) kbBackspace(s);
		else if (px < KB_X0 + 192) return 1;
		else                       return 2;
	}
	return 0;
}

// --- settings overlay ---------------------------------------------------------
static void drawSettings(AppState *s, u16 *fb) {
	fontBlit(fb, 256, 8, 8, COL_WHITE, tr("Einstellungen", "Settings"));
	fontBlit(fb, 256, 8, 44, COL_FAINT, tr("Temperatur", "Temperature"));
	gfxBotRect(180, 40, 60, 18, COL_ACTIVE);
	fontBlit(fb, 256, 198, 42, COL_WHITE, s->unitF ? "\xC2\xB0""F" : "\xC2\xB0""C");
	fontBlit(fb, 256, 8, 80, COL_FAINT, "Wind");
	gfxBotRect(180, 76, 60, 18, COL_ACTIVE);
	fontBlit(fb, 256, 190, 78, COL_WHITE, s->windMs ? "m/s" : "km/h");

	fontBlit(fb, 256, 8, 116, COL_FAINT, tr("Sprache", "Language"));
	gfxBotRect(180, 112, 60, 18, COL_ACTIVE);
	fontBlit(fb, 256, 200, 114, COL_WHITE, g_lang == LANG_DE ? "DE" : "EN");

	fontBlit(fb, 256, 8, 146, COL_ACCENT, tr("Standort per IP hinzuf\xC3\xBCgen", "Add location by IP"));
	fontBlit(fb, 256, 8, 168, COL_ACCENT, tr("\xC3\x9C""ber / Credits", "About / Credits"));

	if (s->status[0]) fontBlit(fb, 256, 8, 182, COL_FAINT, s->status);
}

static void drawCredits(AppState *s, u16 *fb) {
	(void)s;
	fontBlit(fb, 256, 8, 8,   COL_WHITE, "MeteoDS");
	fontBlit(fb, 256, 8, 26,  COL_FAINT, "v1.0.0");
	fontBlit(fb, 256, 8, 46,  COL_FAINT, tr("Wetter-App f\xC3\xBCr DS/DSi", "Weather app for DS/DSi"));

	fontBlit(fb, 256, 8, 72,   COL_FAINT, tr("Autor", "Author"));
	fontBlit(fb, 256, 120, 72, COL_WHITE, "xPsycho999");

	fontBlit(fb, 256, 8, 92,   COL_FAINT, tr("Daten", "Data"));
	fontBlit(fb, 256, 120, 92, COL_WHITE, "Open-Meteo");

	fontBlit(fb, 256, 8, 112,   COL_FAINT, tr("Lizenz", "License"));
	fontBlit(fb, 256, 120, 112, COL_WHITE, "GPL-3.0");

	fontBlit(fb, 256, 8, 132,   COL_FAINT, tr("Basiert auf", "Based on"));
	fontBlit(fb, 256, 120, 132, COL_WHITE, "Meteo3DS (3DS)");

	fontBlit(fb, 256, 8, 168, COL_ACCENT, tr("B / Tippen = zur\xC3\xBC""ck", "B / tap = back"));
}

static void doIpAdd(AppState *s) {
	if (s->nCities >= MAX_CITIES) { snprintf(s->status, sizeof(s->status), "%s", tr("Liste voll", "List full")); return; }
	snprintf(s->status, sizeof(s->status), "%s", tr("Standort wird ermittelt...", "Detecting location..."));
	redrawBottom(s);
	City found;
	if (geoLocateByIP(&found)) {
		cityAdd(s, &found);
		s->settingsOpen = false;
	} else {
		snprintf(s->status, sizeof(s->status), "%s", tr("Standort nicht gefunden", "Location not found"));
	}
}

static int settingsTouch(AppState *s, int px, int py) {
	(void)px;
	if (py >= 40 && py < 60)   { s->unitF  = !s->unitF;  persist(s); return 1; }
	if (py >= 76 && py < 96)   { s->windMs = !s->windMs; persist(s); return 1; }
	if (py >= 112 && py < 132) { g_lang = (g_lang == LANG_DE) ? LANG_EN : LANG_DE; persist(s); return 1; }
	if (py >= 140 && py < 162) { doIpAdd(s); return 1; }
	if (py >= 164 && py < 186) { s->creditsOpen = true; s->status[0] = '\0'; return 1; }
	return 0;
}

// --- BOTTOM tab contents ------------------------------------------------------
static void tabToday(AppState *s, u16 *fb) {
	const Forecast *fc = &s->fc;
	const DayWx *d = &fc->days[0];
	char b[32];
	fontBlit(fb, 256, 8, 8, COL_WHITE, tr("Heute", "Today"));
	if (fc->n_days < 1) { fontBlit(fb, 256, 8, 40, COL_FAINT, tr("Keine Daten", "No data")); return; }
	fontBlit(fb, 256, 8, 44, COL_FAINT, tr("H\xC3\xB6""chst / Tiefst", "High / Low"));
	snprintf(b, sizeof(b), "%d\xC2\xB0 / %d\xC2\xB0", tDisp(s, d->tmax), tDisp(s, d->tmin));
	fontBlit(fb, 256, 150, 44, COL_WHITE, b);
	fontBlit(fb, 256, 8, 68, COL_FAINT, tr("Regenwahrsch.", "Chance of rain"));
	snprintf(b, sizeof(b), "%d%%", d->precip_prob);
	fontBlit(fb, 256, 150, 68, COL_WHITE, b);
	fontBlit(fb, 256, 8, 92, COL_FAINT, tr("Sonnenaufgang", "Sunrise"));
	fmtHM(d->sunrise, fc->utc_offset, b, sizeof(b));
	fontBlit(fb, 256, 150, 92, COL_WHITE, b);
	fontBlit(fb, 256, 8, 116, COL_FAINT, tr("Sonnenuntergang", "Sunset"));
	fmtHM(d->sunset, fc->utc_offset, b, sizeof(b));
	fontBlit(fb, 256, 150, 116, COL_WHITE, b);
}

static void tabDaily(AppState *s, u16 *fb) {
	const Forecast *fc = &s->fc;
	char b[16];
	fontBlit(fb, 256, 8, 4, COL_WHITE, tr("7 Tage", "7 Days"));
	for (int i = 0; i < fc->n_days; i++) {
		const DayWx *d = &fc->days[i];
		int y = 24 + i * 20;
		fontBlit(fb, 256, 8, y, COL_WHITE, (i == 0) ? tr("Heute", "Today") : weekday(d->day, fc->utc_offset));
		snprintf(b, sizeof(b), "%d\xC2\xB0", tDisp(s, d->tmax)); fontBlit(fb, 256, 96,  y, COL_WHITE, b);
		snprintf(b, sizeof(b), "%d\xC2\xB0", tDisp(s, d->tmin)); fontBlit(fb, 256, 140, y, COL_FAINT, b);
		snprintf(b, sizeof(b), "%d%%", d->precip_prob);          fontBlit(fb, 256, 200, y, COL_ACCENT, b);
	}
}

static void fmtPm(double v, char *out, size_t cap) {
	if (v < 0) snprintf(out, cap, "%s", tr("k. A.", "n/a"));
	else       snprintf(out, cap, "%d \xC2\xB5g/m\xC2\xB3", ri(v));
}

static void tabAir(AppState *s, u16 *fb) {
	const AirWx *a = &s->fc.air;
	char b[32];
	fontBlit(fb, 256, 8, 8, COL_WHITE, tr("Luftqualit\xC3\xA4t", "Air quality"));
	if (!a->ok) { fontBlit(fb, 256, 8, 40, COL_FAINT, tr("Keine Luftdaten", "No air data")); return; }

	gfxBotRect(8, 34, 10, 18, aqiColor(a->eu_aqi));
	if (a->eu_aqi >= 0) { snprintf(b, sizeof(b), "AQI %d  %s", a->eu_aqi, aqiLabel(a->eu_aqi)); fontBlit(fb, 256, 26, 38, COL_WHITE, b); }
	else                fontBlit(fb, 256, 26, 38, COL_FAINT, tr("AQI k. A.", "AQI n/a"));

	fontBlit(fb, 256, 8, 62, COL_FAINT, tr("Feinstaub PM2.5", "Fine dust PM2.5"));
	fmtPm(a->pm25, b, sizeof(b)); fontBlit(fb, 256, 160, 62, COL_WHITE, b);
	fontBlit(fb, 256, 8, 82, COL_FAINT, tr("Feinstaub PM10", "Fine dust PM10"));
	fmtPm(a->pm10, b, sizeof(b)); fontBlit(fb, 256, 160, 82, COL_WHITE, b);

	fontBlit(fb, 256, 8, 108, COL_WHITE, "Pollen");
	fontBlit(fb, 256, 8, 126, COL_FAINT, tr("Gr\xC3\xA4ser", "Grass")); fontBlit(fb, 256, 120, 126, COL_WHITE, pollenLevel(a->grass));
	fontBlit(fb, 256, 8, 142, COL_FAINT, tr("Birke", "Birch"));         fontBlit(fb, 256, 120, 142, COL_WHITE, pollenLevel(a->birch));
	fontBlit(fb, 256, 8, 158, COL_FAINT, tr("Beifu\xC3\x9F", "Mugwort")); fontBlit(fb, 256, 120, 158, COL_WHITE, pollenLevel(a->mugwort));
}

static void tabCities(AppState *s, u16 *fb) {
	fontBlit(fb, 256, 8, 8, COL_WHITE, tr("St\xC3\xA4""dte", "Cities"));
	for (int i = 0; i < s->nCities; i++) {
		int y = CITY_Y0 + i * CITY_ROWH;
		if (i == s->active) gfxBotRect(6, y - 2, 244, CITY_ROWH - 2, COL_ACTIVE);
		fontBlit(fb, 256, 12, y, (i == s->active) ? COL_WHITE : COL_FAINT, s->cities[i].name);
		if (s->nCities > 1) fontBlit(fb, 256, 230, y, COL_DEL, "X");
	}
	if (s->nCities < MAX_CITIES)
		fontBlit(fb, 256, 12, CITY_Y0 + s->nCities * CITY_ROWH, COL_ACCENT, tr("+ Stadt suchen", "+ Search city"));
	if (s->status[0])
		fontBlit(fb, 256, 8, 150, COL_FAINT, s->status);
}

static void redrawBottom(AppState *s) {
	u16 *fb = gfxBottomFB();
	gfxBotClear(COL_BG);

	if (s->settingsOpen) {
		if (s->creditsOpen) drawCredits(s, fb);
		else                drawSettings(s, fb);
		return;
	}
	if (s->kbActive) { drawKeyboard(s, fb); return; }

	// The city list reacts to touch, so it must be visible without a forecast too.
	if (s->fc.now.ok || s->tab == TAB_CITIES) {
		switch (s->tab) {
			case TAB_TODAY:  tabToday(s, fb);  break;
			case TAB_HOURLY: tabHourly(s, fb); break;
			case TAB_DAILY:  tabDaily(s, fb);  break;
			case TAB_AIR:    tabAir(s, fb);    break;
			case TAB_CITIES: tabCities(s, fb); break;
			default: break;
		}
	} else {
		fontBlit(fb, 256, 8, 12, COL_WHITE, g_topMsg ? g_topMsg : tr("Keine Daten", "No data"));
	}

	const char *labels[TAB_COUNT] = {
		tr("Heute", "Today"), tr("Std.", "Hr."), tr("7Tage", "7Day"),
		tr("Luft", "Air"), tr("St\xC3\xA4""dte", "Cities")
	};
	int bw = 256 / TAB_COUNT;
	for (int i = 0; i < TAB_COUNT; i++) {
		gfxBotRect(i * bw + 1, 170, bw - 2, 22, (s->tab == i) ? COL_ACTIVE : COL_TAB);
		fontBlit(fb, 256, i * bw + 4, 176, COL_WHITE, labels[i]);
	}
}

static void topFrame(AppState *s) {
	gfxBeginTop();
	drawTop(s);
	gfxEndFrame();
}

static void doSearch(AppState *s) {
	if (!s->kbBuf[0]) return;
	snprintf(s->status, sizeof(s->status), tr("Suche \"%.18s\"...", "Searching \"%.18s\"..."), s->kbBuf);
	redrawBottom(s);
	City found;
	switch (geoSearchCity(s->kbBuf, &found)) {
	case GEO_FOUND:
		cityAdd(s, &found);
		break;
	case GEO_NOT_FOUND:
		snprintf(s->status, sizeof(s->status), tr("\"%.18s\" nicht gefunden", "\"%.18s\" not found"), s->kbBuf);
		break;
	case GEO_NO_CONNECTION:
		snprintf(s->status, sizeof(s->status), "%s", tr("Keine Verbindung", "No connection"));
		break;
	}
}

int main(void) {
	gfxInit();
	fontInit();
	i18nInit();
	fatInitDefault();

	static AppState st;
	memset(&st, 0, sizeof(st));
	st.tab = TAB_TODAY;

	g_topMsg = tr("Starte WLAN...", "Starting WiFi...");
	redrawBottom(&st);
	topFrame(&st);
	wifiInit(wifiProgress);

	Lang lang = g_lang;
	if (configLoad(st.cities, MAX_CITIES, &st.nCities, &st.active, &st.unitF, &st.windMs, &lang) && st.nCities > 0) {
		g_lang = lang;
	} else {
		City c;
		bool located = geoLocateByIP(&c);
		if (!located) { strcpy(c.name, "Berlin"); c.lat = 52.5200; c.lon = 13.4050; }
		st.cities[0] = c; st.nCities = 1; st.active = 0;
		if (located) persist(&st);     // else detect the location again next time
	}

	fetchActive(&st);
	redrawBottom(&st);

	while (1) {
		scanKeys();
		u32 kd = keysDown();

		bool dirty = false;

		if (st.settingsOpen) {
			if (st.creditsOpen) {
				if (kd & (KEY_B | KEY_TOUCH)) { st.creditsOpen = false; dirty = true; }
			} else {
				if (kd & (KEY_SELECT | KEY_B)) { st.settingsOpen = false; st.creditsOpen = false; dirty = true; }
				if (kd & KEY_TOUCH) { touchPosition t; touchRead(&t); if (settingsTouch(&st, t.px, t.py)) dirty = true; }
			}
		} else if (st.kbActive) {
			if (kd & KEY_B) { st.kbActive = false; st.status[0] = '\0'; dirty = true; }
			if (kd & KEY_TOUCH) {
				touchPosition t; touchRead(&t);
				int res = kbTouch(&st, t.px, t.py);
				if (res == 1)      { st.kbActive = false; doSearch(&st); dirty = true; }
				else if (res == 2) { st.kbActive = false; st.status[0] = '\0'; dirty = true; }
				else dirty = true;
			}
		} else {
			if (kd & KEY_START) break;
			if (kd & KEY_SELECT) { st.settingsOpen = true; dirty = true; }
			if (kd & KEY_A) { fetchActive(&st); dirty = true; }
			if (kd & KEY_R) { st.tab = (st.tab + 1) % TAB_COUNT; dirty = true; }
			if (kd & KEY_L) { st.tab = (st.tab + TAB_COUNT - 1) % TAB_COUNT; dirty = true; }
			if (st.nCities > 1) {
				if (kd & KEY_RIGHT) { citySwitch(&st, (st.active + 1) % st.nCities); dirty = true; }
				if (kd & KEY_LEFT)  { citySwitch(&st, (st.active + st.nCities - 1) % st.nCities); dirty = true; }
			}
			if (kd & KEY_TOUCH) {
				touchPosition t; touchRead(&t);
				if (t.py >= 170) {
					int nt = (t.px * TAB_COUNT) / 256;
					if (nt != st.tab) { st.tab = nt; dirty = true; }
				} else if (st.tab == TAB_CITIES) {
					int rel = (int)t.py - CITY_Y0;
					int idx = (rel >= 0) ? rel / CITY_ROWH : -1;
					if (idx >= 0 && idx < st.nCities) {
						if (t.px >= 224 && st.nCities > 1) cityDelete(&st, idx);
						else                                citySwitch(&st, idx);
						dirty = true;
					} else if (idx == st.nCities && st.nCities < MAX_CITIES) {
						st.kbActive = true; st.kbBuf[0] = '\0'; st.status[0] = '\0'; dirty = true;
					}
				}
			}
		}

		if (dirty) redrawBottom(&st);

		st.anim += 1.0f;
		topFrame(&st);
	}

	return 0;
}
