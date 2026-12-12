#include "jsonq.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *p;
    const char *end;
} cur_t;

static void skip_ws(cur_t *c)
{
    while (c->p < c->end && (*c->p == ' ' || *c->p == '\n' || *c->p == '\r' || *c->p == '\t')) {
        c->p++;
    }
}

static bool skip_string(cur_t *c)
{
    if (c->p >= c->end || *c->p != '"') {
        return false;
    }
    for (c->p++; c->p < c->end; c->p++) {
        if (*c->p == '\\') {
            c->p++;
        } else if (*c->p == '"') {
            c->p++;
            return true;
        }
    }
    return false;
}

static bool skip_value(cur_t *c, int depth)
{
    skip_ws(c);
    if (c->p >= c->end) {
        return false;
    }
    char ch = *c->p;
    if (ch == '"') {
        return skip_string(c);
    }
    if (ch == '{' || ch == '[') {
        if (depth > 32) {
            return false;
        }
        char close = (ch == '{') ? '}' : ']';
        c->p++;
        skip_ws(c);
        if (c->p < c->end && *c->p == close) {
            c->p++;
            return true;
        }
        for (;;) {
            if (ch == '{') {
                skip_ws(c);
                if (!skip_string(c)) {
                    return false;
                }
                skip_ws(c);
                if (c->p >= c->end || *c->p != ':') {
                    return false;
                }
                c->p++;
            }
            if (!skip_value(c, depth + 1)) {
                return false;
            }
            skip_ws(c);
            if (c->p >= c->end) {
                return false;
            }
            if (*c->p == ',') {
                c->p++;
                continue;
            }
            if (*c->p == close) {
                c->p++;
                return true;
            }
            return false;
        }
    }
    /* number, true, false, null */
    const char *start = c->p;
    while (c->p < c->end && !strchr(",}] \t\r\n", *c->p)) {
        c->p++;
    }
    return c->p > start;
}

/* Moves c to the value of member/element `seg` of the container at c. */
static bool enter(cur_t *c, const char *seg, size_t seg_len)
{
    skip_ws(c);
    if (c->p >= c->end) {
        return false;
    }
    if (*c->p == '{') {
        c->p++;
        for (;;) {
            skip_ws(c);
            if (c->p >= c->end || *c->p == '}') {
                return false;
            }
            const char *k = c->p + 1;
            if (!skip_string(c)) {
                return false;
            }
            size_t klen = (size_t)(c->p - 1 - k);
            skip_ws(c);
            if (c->p >= c->end || *c->p != ':') {
                return false;
            }
            c->p++;
            if (klen == seg_len && memcmp(k, seg, seg_len) == 0) {
                skip_ws(c);
                return true;
            }
            if (!skip_value(c, 1)) {
                return false;
            }
            skip_ws(c);
            if (c->p < c->end && *c->p == ',') {
                c->p++;
            }
        }
    }
    if (*c->p == '[') {
        char num[12];
        if (seg_len == 0 || seg_len >= sizeof(num)) {
            return false;
        }
        memcpy(num, seg, seg_len);
        num[seg_len] = '\0';
        long idx = strtol(num, NULL, 10);
        c->p++;
        for (long i = 0;; i++) {
            skip_ws(c);
            if (c->p >= c->end || *c->p == ']') {
                return false;
            }
            if (i == idx) {
                return true;
            }
            if (!skip_value(c, 1)) {
                return false;
            }
            skip_ws(c);
            if (c->p < c->end && *c->p == ',') {
                c->p++;
            }
        }
    }
    return false;
}

const char *jsonq_find(const char *json, size_t len, const char *path, size_t *vlen)
{
    cur_t c = { json, json + len };
    while (*path) {
        const char *dot = strchr(path, '.');
        size_t seg = dot ? (size_t)(dot - path) : strlen(path);
        if (!enter(&c, path, seg)) {
            return NULL;
        }
        path += seg + (dot ? 1 : 0);
    }
    skip_ws(&c);
    const char *start = c.p;
    if (!skip_value(&c, 0)) {
        return NULL;
    }
    if (vlen) {
        *vlen = (size_t)(c.p - start);
    }
    return start;
}

bool jsonq_has(const char *json, size_t len, const char *path)
{
    return jsonq_find(json, len, path, NULL) != NULL;
}

bool jsonq_str(const char *json, size_t len, const char *path, char *out, size_t n)
{
    size_t vl;
    const char *v = jsonq_find(json, len, path, &vl);
    if (!v || vl < 2 || v[0] != '"' || n == 0) {
        return false;
    }
    size_t o = 0;
    for (size_t i = 1; i + 1 < vl && o + 1 < n; i++) {
        char ch = v[i];
        if (ch == '\\' && i + 2 < vl) {
            ch = v[++i];
            switch (ch) {
            case 'n': ch = '\n'; break;
            case 't': ch = '\t'; break;
            case 'r': ch = '\r'; break;
            case 'b': case 'f': ch = ' '; break;
            case 'u': ch = '?'; i += 4; break;
            default: break;   /* \" \\ \/ */
            }
        }
        out[o++] = ch;
    }
    out[o] = '\0';
    return true;
}

bool jsonq_true(const char *json, size_t len, const char *path)
{
    size_t vl;
    const char *v = jsonq_find(json, len, path, &vl);
    return v && vl == 4 && memcmp(v, "true", 4) == 0;
}

void jsonq_escape(char *out, size_t n, const char *in)
{
    size_t o = 0;
    if (n == 0) {
        return;
    }
    for (; *in && o + 7 < n; in++) {
        unsigned char c = (unsigned char)*in;
        if (c == '"' || c == '\\') {
            out[o++] = '\\';
            out[o++] = (char)c;
        } else if (c < 0x20) {
            o += snprintf(out + o, n - o, "\\u%04x", c);
        } else {
            out[o++] = (char)c;
        }
    }
    out[o] = '\0';
}
