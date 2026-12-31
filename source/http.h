#pragma once
#include <stdbool.h>
#include <stddef.h>

// Plain-HTTP GET for the Nintendo DS/DSi, built on dswifi's BSD sockets.
//
// Downloads the body of `url` (must be "http://host[:80]/path?query"; HTTPS is
// NOT supported on DS hardware) into a freshly malloc'd, NUL-terminated buffer.
// On success returns 0, sets *out to the buffer (caller frees) and *out_len to
// the body length (excluding the terminating NUL). On failure returns a negative
// error code and leaves *out = NULL.
//
// Handles chunked transfer-encoding (Open-Meteo always uses it) by de-chunking
// the body before returning, and reads until the server closes the connection
// (the request sends "Connection: close"). A response that ends early is an error.
//
// Gives up with a negative error code after 15 s without progress, so a dead
// connection cannot freeze the app.
//
// Connects to WiFi first if needed. After a network error it tries again, at most
// 3 times in total, and reconnects if needed. Requires wifiInit().

#define HTTP_ERR_NOWIFI (-9)   // no WiFi connection

int httpGet(const char *url, char **out, size_t *out_len);
