#include "wifi.h"

#include <nds.h>
#include <dswifi9.h>
#include <netinet/in.h>

#define ATTEMPTS       6
#define SCAN_FRAMES    (2 * 60)    // time to hear all access points in range
#define ATTEMPT_FRAMES (20 * 60)   // dswifi has no timeout for the scan or for DHCP

static WifiProgress g_progress;
static bool         g_ready = false;

void wifiInit(WifiProgress progress) {
	g_progress = progress;
	g_ready = Wifi_InitDefault(INIT_ONLY | WIFI_ATTEMPT_DSI_MODE);
}

bool wifiConnected(void) {
	if (!g_ready || Wifi_AssocStatus() != ASSOCSTATUS_ASSOCIATED) return false;

	// dswifi also reports ASSOCIATED when only IPv6 is ready, or when the
	// connection was lost later. The requests need IPv4.
	u32 ip = Wifi_GetIP();
	return ip != 0 && ip != INADDR_NONE;
}

// Find the strongest access point that the console has WFC settings for.
static bool strongestAp(Wifi_AccessPoint *best) {
	int best_rssi = 0;
	bool found = false;
	int count = Wifi_GetNumAP();
	for (int i = 0; i < count; i++) {
		Wifi_AccessPoint ap;
		if (Wifi_GetAPData(i, &ap) != WIFI_RETURN_OK) continue;
		if (!(ap.flags & WFLAG_APDATA_CONFIG_IN_WFC) || ap.ssid_len == 0) continue;

		// In DSi mode the value is in dBm, but weak signals can arrive as an
		// unsigned byte (160 is -96 dBm).
		int rssi = ap.rssi;
		if (isDSiMode() && rssi > 0) rssi -= 256;

		if (!found || rssi > best_rssi) {
			*best = ap;
			best_rssi = rssi;
			found = true;
		}
	}
	return found;
}

bool wifiConnect(void) {
	if (!g_ready) return false;

	for (int attempt = 1; attempt <= ATTEMPTS; attempt++) {
		Wifi_DisconnectAP();
		Wifi_InternetMode();
		Wifi_ScanMode();
		for (int f = 0; f < SCAN_FRAMES; f++)
			if (!g_progress(attempt, ATTEMPTS)) return false;

		// Wifi_AutoConnect() takes the first known access point, which can be a
		// weak one. But only Wifi_AutoConnect() applies a fixed IP address from
		// the WFC settings, so alternate between the two.
		Wifi_AccessPoint ap;
		if (attempt % 2 == 1 && strongestAp(&ap)) Wifi_ConnectWfcAP(&ap);
		else Wifi_AutoConnect();

		for (int f = 0; f < ATTEMPT_FRAMES; f++) {
			if (!g_progress(attempt, ATTEMPTS)) return false;
			if (wifiConnected()) return true;
			if (Wifi_AssocStatus() == ASSOCSTATUS_CANNOTCONNECT) break;
		}
	}
	return false;
}
