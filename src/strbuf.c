#include "strbuf.h"
#include "util.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void sb_init(StrBuf *sb) {
    sb->capacity = 256;
    sb->data = xmalloc(sb->capacity);
    sb->data[0] = '\0';
    sb->len = 0;
}

static void sb_reserve(StrBuf *sb, size_t extra) {
    if (sb->len + extra + 1 <= sb->capacity) return;
    while (sb->len + extra + 1 > sb->capacity) sb->capacity *= 2;
    sb->data = xrealloc(sb->data, sb->capacity);
}

void sb_add(StrBuf *sb, const char *text) {
    size_t n = strlen(text);
    sb_reserve(sb, n);
    memcpy(sb->data + sb->len, text, n + 1);
    sb->len += n;
}

void sb_addf(StrBuf *sb, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    char small[512];
    int n = vsnprintf(small, sizeof(small), fmt, args);
    va_end(args);
    if (n < 0) return;

    if ((size_t)n < sizeof(small)) {
        sb_add(sb, small);
        return;
    }
    /* too long for the stack buffer: format again straight into the string */
    sb_reserve(sb, (size_t)n);
    va_start(args, fmt);
    vsnprintf(sb->data + sb->len, (size_t)n + 1, fmt, args);
    va_end(args);
    sb->len += (size_t)n;
}

void sb_free(StrBuf *sb) {
    free(sb->data);
    sb->data = NULL;
    sb->len = sb->capacity = 0;
}
