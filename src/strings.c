#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "error.h"
#include "strings.h"

static CtuffErr strings_grow(Strings *list, size_t extra) {
    if (extra > SIZE_MAX - list->len)
        return ctuff_err_set(CTUFF_ERR_NOMEM);
    if (list->len + extra <= list->cap)
        return CTUFF_OK;

    size_t cap = list->cap ? list->cap : 8;
    while (cap < list->len + extra) {
        if (cap > SIZE_MAX / 2)
            return ctuff_err_set(CTUFF_ERR_NOMEM);
        cap *= 2;
    }
    if (cap > SIZE_MAX / sizeof(char *))
        return ctuff_err_set(CTUFF_ERR_NOMEM);

    char **items = realloc(list->items, cap * sizeof(char *));
    if (!items)
        return ctuff_err_set(CTUFF_ERR_NOMEM);

    list->items = items;
    list->cap = cap;
    return CTUFF_OK;
}

static char *duplicate_string(const char *string) {
    size_t size = strlen(string) + 1;
    char *copy = malloc(size);
    if (!copy)
        return NULL;
    memcpy(copy, string, size);
    return copy;
}

void ss_init(Strings *list) {
    list->items = NULL;
    list->len = 0;
    list->cap = 0;
}

CtuffErr ss_add(Strings *list, const char *item) {
    if (!list || !item)
        return ctuff_err_set(CTUFF_ERR_INVALID_ARG);
    if (strings_grow(list, 1) != 0)
        return g_last_err;

    char *copy = duplicate_string(item);
    if (!copy)
        return ctuff_err_set(CTUFF_ERR_NOMEM);

    list->items[list->len++] = copy;
    return CTUFF_OK;
}

CtuffErr ss_adopt(Strings *list, char *item) {
    if (!list)
        return ctuff_err_set(CTUFF_ERR_INVALID_ARG);
    if (strings_grow(list, 1) != 0)
        return g_last_err;

    list->items[list->len++] = item;
    return CTUFF_OK;
}

CtuffErr ss_finalize(Strings *list) {
    if (!list)
        return ctuff_err_set(CTUFF_ERR_INVALID_ARG);
    if (list->len > 0 && list->items[list->len - 1] == NULL)
        return CTUFF_OK;
    return ss_adopt(list, NULL);
}

const char *const *ss_argv(const Strings *list) {
    if (!list || !list->items)
        return NULL;
    return (const char *const *)list->items;
}

size_t ss_len(const Strings *list) {
    return list ? list->len : 0;
}

const char *ss_get(const Strings *list, size_t index) {
    if (!list || index >= list->len)
        return NULL;
    return list->items[index];
}

void ss_free(Strings *list) {
    if (!list)
        return;

    for (size_t i = 0; i < list->len; i++)
        free(list->items[i]);
    free(list->items);
    list->items = NULL;
    list->len = 0;
    list->cap = 0;
}
