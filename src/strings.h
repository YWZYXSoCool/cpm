#ifndef CTUFF_STRINGS_H
#define CTUFF_STRINGS_H

#include <stddef.h>

#include "cleanup.h"
#include "error.h"

typedef struct {
    char **items;
    size_t len;
    size_t cap;
} Strings;

void ss_init(Strings *list);
CtuffErr ss_add(Strings *list, const char *item);
CtuffErr ss_adopt(Strings *list, char *item);
CtuffErr ss_finalize(Strings *list);
const char *const *ss_argv(const Strings *list);
size_t ss_len(const Strings *list);
const char *ss_get(const Strings *list, size_t index);
void ss_free(Strings *list);

DEFINE_CLEANUP(Strings) {
    ss_free(ptr);
}

#endif
