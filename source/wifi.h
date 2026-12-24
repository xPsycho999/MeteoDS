#pragma once
#include <stdbool.h>

// WiFi connection handling on top of dswifi.
//
// One connection attempt often fails on real DSi hardware, and dswifi does not
// try again by itself. This module repeats the attempt and reconnects when the
// connection is lost.

// Called once per frame while connecting. It must wait for the next frame.
// Return false to cancel.
typedef bool (*WifiProgress)(int attempt, int attempts);

// Start dswifi without connecting. Call once.
void wifiInit(WifiProgress progress);

bool wifiConnected(void);

// Join a network from the console's WFC settings, also when already connected.
// Returns false when all attempts fail or the user cancels.
bool wifiConnect(void);
