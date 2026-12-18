#define _CRT_SECURE_NO_WARNINGS

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "error.h"
#include "str.h"

char *str_format(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    va_list copy;
    va_copy(copy, args);
    int len = vsnprintf(NULL, 0, fmt, args);
    va_end(args);
    if (len < 0) {
        va_end(copy);
        ctuff_err_set(CTUFF_ERR_NOMEM);
        return NULL;
    }

    size_t size = (size_t)len + 1;
    char *buf = malloc(size);
    if (buf)
        vsnprintf(buf, size, fmt, copy);
    va_end(copy);
    return buf;
}

char *str_dup(const char *s) {
    if (!s) {
        ctuff_err_set(CTUFF_ERR_INVALID_ARG);
        return NULL;
    }
    size_t len = strlen(s) + 1;
    char *copy = malloc(len);
    if (copy)
        memcpy(copy, s, len);
    return copy;
}

int streq(const char *s1, const char *s2) {
    return strcmp(s1, s2) == 0;
}
