#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

// Minimal JSON reading by key search, for the small known documents of this app.
// `key` includes the quotes and the colon ("\"lat\":"); the first match after
// `from` counts.

// Read a number. Returns false and leaves *out alone when the key is missing or
// its value is not a number (null: the API has no value).
bool jsonNum(const char *from, const char *key, double *out);

// Read a string into out (NUL-terminated, capped). Returns false when the key is
// missing or its value is empty or not a string.
bool jsonStr(const char *from, const char *key, char *out, size_t cap);

// Write a quoted string that jsonStr can read back.
void jsonWriteStr(FILE *f, const char *str);
