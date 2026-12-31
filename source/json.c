#include "json.h"
#include <stdlib.h>
#include <string.h>

bool jsonNum(const char *from, const char *key, double *out) {
	const char *p = strstr(from, key);
	if (!p) return false;
	p += strlen(key);
	char *end;
	double v = strtod(p, &end);
	if (end == p) return false;
	*out = v;
	return true;
}

bool jsonStr(const char *from, const char *key, char *out, size_t cap) {
	const char *p = strstr(from, key);
	if (!p) return false;
	p += strlen(key);
	while (*p == ' ') p++;
	if (*p++ != '\"') return false;             // null or another type
	size_t i = 0;
	while (*p && *p != '\"' && i + 1 < cap) {
		if (*p == '\\' && p[1]) p++;            // pass through escaped char
		out[i++] = *p++;
	}
	out[i] = '\0';
	return i > 0;
}

void jsonWriteStr(FILE *f, const char *str) {
	fputc('\"', f);
	for (; *str; str++) {
		if (*str == '\"' || *str == '\\') fputc('\\', f);
		fputc(*str, f);
	}
	fputc('\"', f);
}
