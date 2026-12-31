#define _GNU_SOURCE   // strcasestr
#include "http.h"
#include "wifi.h"

#include <nds.h>
#include <dswifi9.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <sys/ioctl.h>
#include <sys/select.h>

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define RECV_CHUNK 1024
// Longest wait without any progress, in frames (60 per second). The app has one
// thread, so a server that never answers would otherwise freeze it for good.
#define TIMEOUT_FRAMES (15 * 60)

// Error codes (negative). Kept distinct so a failure can be diagnosed on screen.
enum {
	HERR_DNS     = -10,
	HERR_SOCKET  = -11,
	HERR_CONNECT = -12,
	HERR_SEND    = -13,
	HERR_OOM     = -14,
	HERR_TIMEOUT = -15,
	HERR_PARTIAL = -16,
	HERR_NOHDR   = -20,
	HERR_STATUS  = -21,
};

// Connect a non-blocking socket, giving up after TIMEOUT_FRAMES.
static int connectTimeout(int s, const struct sockaddr_in *sa) {
	if (connect(s, (const struct sockaddr *)sa, sizeof(*sa)) == 0) return 0;
	if (errno != EINPROGRESS) return HERR_CONNECT;

	for (int waited = 0; waited < TIMEOUT_FRAMES; waited++) {
		cothread_yield_irq(IRQ_VBLANK);       // lets the WiFi thread run
		fd_set wr;
		FD_ZERO(&wr);
		FD_SET(s, &wr);
		struct timeval now = { 0, 0 };
		int r = select(s + 1, NULL, &wr, NULL, &now);
		if (r < 0) return HERR_CONNECT;
		if (r > 0) {
			int err = 0;
			socklen_t errlen = sizeof(err);
			if (getsockopt(s, SOL_SOCKET, SO_ERROR, &err, &errlen) < 0 || err != 0)
				return HERR_CONNECT;
			return 0;
		}
	}
	return HERR_TIMEOUT;
}

// Read the full raw HTTP response (headers + body) from host:80 path into a
// malloc'd, NUL-terminated buffer. Reads until the connection ends: *closed is
// true when the server closed it, false when it broke.
static int rawGet(const char *host, const char *path, char **out, size_t *out_len, bool *closed) {
	struct hostent *he = gethostbyname(host);
	if (!he || !he->h_addr_list || !he->h_addr_list[0]) return HERR_DNS;

	int s = socket(AF_INET, SOCK_STREAM, 0);
	if (s < 0) return HERR_SOCKET;

	struct sockaddr_in sa;
	memset(&sa, 0, sizeof(sa));
	sa.sin_family = AF_INET;
	sa.sin_port   = htons(80);
	sa.sin_addr.s_addr = *(unsigned long *)(he->h_addr_list[0]);

	int nonblocking = 1;
	if (ioctl(s, FIONBIO, &nonblocking) < 0) {
		closesocket(s);
		return HERR_SOCKET;
	}

	int rc = connectTimeout(s, &sa);
	if (rc != 0) {
		closesocket(s);
		return rc;
	}

	char req[1024];
	int rl = snprintf(req, sizeof(req),
		"GET %s HTTP/1.1\r\n"
		"Host: %s\r\n"
		"User-Agent: MeteoDS/1.0\r\n"
		"Connection: close\r\n\r\n",
		path, host);
	if (send(s, req, rl, 0) < 0) {
		shutdown(s, 0);
		closesocket(s);
		return HERR_SEND;
	}

	size_t cap = 4096, len = 0;
	char *buf = (char *)malloc(cap);
	if (!buf) { shutdown(s, 0); closesocket(s); return HERR_OOM; }

	int waited = 0;                 // frames since the last received byte
	for (;;) {
		if (len + RECV_CHUNK + 1 > cap) {
			cap *= 2;
			char *g = (char *)realloc(buf, cap);
			if (!g) { free(buf); shutdown(s, 0); closesocket(s); return HERR_OOM; }
			buf = g;
		}
		int r = recv(s, buf + len, RECV_CHUNK, 0);
		if (r < 0 && errno == EWOULDBLOCK) {
			if (++waited > TIMEOUT_FRAMES) {
				free(buf);
				shutdown(s, 0);
				closesocket(s);
				return HERR_TIMEOUT;
			}
			cothread_yield_irq(IRQ_VBLANK);
			continue;
		}
		if (r <= 0) { *closed = (r == 0); break; }
		len += (size_t)r;
		waited = 0;
	}
	buf[len] = '\0';

	shutdown(s, 0);
	closesocket(s);

	*out = buf;
	*out_len = len;
	return 0;
}

static int httpGetOnce(const char *url, char **out, size_t *out_len) {
	*out = NULL;
	if (out_len) *out_len = 0;

	// --- parse url: skip scheme, split host / path ---
	const char *p = url;
	if (strncmp(p, "http://", 7) == 0) p += 7;

	char host[256];
	const char *slash = strchr(p, '/');
	size_t hlen = slash ? (size_t)(slash - p) : strlen(p);
	if (hlen >= sizeof(host)) hlen = sizeof(host) - 1;
	memcpy(host, p, hlen);
	host[hlen] = '\0';
	const char *path = slash ? slash : "/";

	char  *raw    = NULL;
	size_t rawlen = 0;
	bool   closed = false;
	int rc = rawGet(host, path, &raw, &rawlen, &closed);
	if (rc != 0) return rc;

	// --- split headers / body at the blank line ---
	char *hdrend = strstr(raw, "\r\n\r\n");
	if (!hdrend) { free(raw); return HERR_NOHDR; }
	*hdrend = '\0';                       // terminate the header block for searching
	char  *body    = hdrend + 4;
	size_t bodylen = rawlen - (size_t)(body - raw);

	// expect "HTTP/1.x 200" at the very start, not a 200 in some other header
	if (strncmp(raw, "HTTP/1.", 7) != 0 || strncmp(raw + 8, " 200", 4) != 0) { free(raw); return HERR_STATUS; }

	// chunked transfer-encoding? (Open-Meteo always uses it). The value is
	// lower-case "chunked"; we only searched the (NUL-terminated) headers.
	bool chunked = (strstr(raw, "chunked") != NULL);

	char  *result;
	size_t resultlen;
	bool   complete = false;

	if (chunked) {
		result = (char *)malloc(bodylen + 1);
		if (!result) { free(raw); return HERR_OOM; }
		size_t o = 0;
		char *c   = body;
		char *end = body + bodylen;
		while (c < end) {
			char *nl = strstr(c, "\r\n");        // end of the chunk-size line
			if (!nl) break;
			char *szend;
			long sz = strtol(c, &szend, 16);     // hex chunk size
			if (szend == c || sz < 0) break;
			c = nl + 2;
			if (sz == 0) { complete = true; break; } // final chunk
			if (sz > end - c) break;
			memcpy(result + o, c, (size_t)sz);
			o += (size_t)sz;
			c += sz;
			if (c + 2 <= end && c[0] == '\r' && c[1] == '\n') c += 2; // trailing CRLF
		}
		result[o] = '\0';
		resultlen = o;
	} else {
		result = (char *)malloc(bodylen + 1);
		if (!result) { free(raw); return HERR_OOM; }
		memcpy(result, body, bodylen);
		result[bodylen] = '\0';
		resultlen = bodylen;
		// Without a length, only the server's close marks the end of the body.
		const char *cl = strcasestr(raw, "\r\nContent-Length:");
		complete = cl ? bodylen >= strtoul(cl + 17, NULL, 10) : closed;
	}

	free(raw);
	if (!complete) { free(result); return HERR_PARTIAL; }
	*out = result;
	if (out_len) *out_len = resultlen;
	return 0;
}

int httpGet(const char *url, char **out, size_t *out_len) {
	*out = NULL;
	if (out_len) *out_len = 0;

	int rc = HTTP_ERR_NOWIFI;
	for (int attempt = 0; attempt < 3; attempt++) {
		// After a stalled transfer, a new request on the same connection usually
		// works. After other network errors, or a second stall, reconnect first.
		bool reconnect = attempt == 2 || (attempt == 1 && rc != HERR_TIMEOUT);
		if ((reconnect || !wifiConnected()) && !wifiConnect()) return HTTP_ERR_NOWIFI;

		rc = httpGetOnce(url, out, out_len);
		if (rc != HERR_DNS && rc != HERR_CONNECT && rc != HERR_SEND && rc != HERR_TIMEOUT &&
		    rc != HERR_PARTIAL)
			break;
	}
	return rc;
}
