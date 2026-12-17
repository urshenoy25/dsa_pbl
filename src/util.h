/* util.h - small portable helpers (memory, strings, folders, timing). */
#ifndef UTIL_H
#define UTIL_H

#include <stddef.h>

/* malloc/calloc/realloc that print an error and exit instead of returning NULL. */
void *xmalloc(size_t size);
void *xcalloc(size_t count, size_t size);
void *xrealloc(void *ptr, size_t size);

/* Copy src into dst (size bytes), always NUL-terminated. */
void copy_str(char *dst, const char *src, size_t size);

/* Case-insensitive string compare (strcasecmp is not portable). */
int compare_ignore_case(const char *a, const char *b);
int compare_ignore_case_n(const char *a, const char *b, size_t n);

int file_exists(const char *path);
void make_dir(const char *path);    /* works on Windows, Linux and macOS */
double now_ms(void);                /* milliseconds, for benchmarks */

#endif
