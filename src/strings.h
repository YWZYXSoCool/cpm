#ifndef CTUFF_STRINGS_H
#define CTUFF_STRINGS_H

#include <stddef.h>

typedef struct {
    char **items;
    size_t len;
    size_t cap;
} Strings;

Strings *ss_new(void);
int ss_add(Strings *list, const char *item);
int ss_adopt(Strings *list, char *item);
int ss_finalize(Strings *list);
const char *const *ss_argv(const Strings *list);
size_t ss_len(const Strings *list);
const char *ss_get(const Strings *list, size_t index);
void ss_free(Strings *list);

#endif
