/* strbuf.h - A string that grows as you append to it.
 * Used to write a whole network out as text, and to collect the lines you
 * type in the reaction editor, without guessing a buffer size up front. */
#ifndef STRBUF_H
#define STRBUF_H

#include <stddef.h>

typedef struct {
    char *data;     /* always NUL-terminated */
    size_t len;
    size_t capacity;
} StrBuf;

void sb_init(StrBuf *sb);
void sb_add(StrBuf *sb, const char *text);
void sb_addf(StrBuf *sb, const char *fmt, ...);   /* printf style */
void sb_free(StrBuf *sb);

#endif
