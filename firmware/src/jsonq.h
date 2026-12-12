#pragma once
#include <stdbool.h>
#include <stddef.h>

/* Minimal read-only JSON lookup (ESP-IDF 6 no longer ships cJSON).
 * Paths are dot separated object keys; array elements by index:
 *   "payload.event.type", "payload.authorizations.0.user_id"
 * Keys are compared without unescaping. Nesting is limited to 32 levels. */

/* Points to the raw value (string with its quotes, object, number...). */
const char *jsonq_find(const char *json, size_t len, const char *path, size_t *vlen);
bool jsonq_has(const char *json, size_t len, const char *path);
/* Copies a string value, unescaping \" \\ \/ \n \t; \uXXXX becomes '?'. */
bool jsonq_str(const char *json, size_t len, const char *path, char *out, size_t n);
/* true only for the literal true */
bool jsonq_true(const char *json, size_t len, const char *path);
/* Escapes a string for use inside JSON quotes (truncates to fit). */
void jsonq_escape(char *out, size_t n, const char *in);
