#pragma once

// Colour palette derived from the current weather + time of day. Drives the
// top-screen background gradient and text colours. Colours are GL2D RGB15.
typedef struct {
	int skyTop;        // background gradient (top edge)
	int skyBottom;     // background gradient (bottom edge)
	int textPrimary;   // headings, big temperature
	int textSecondary; // labels, secondary info
} Theme;

// Pick a theme for a WMO weather code and day/night flag.
Theme themeFor(int weather_code, int is_day);
