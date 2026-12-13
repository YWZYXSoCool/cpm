#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "common/strings.h"

static int strings_grow(Strings *list, size_t extra) {
    if (extra > SIZE_MAX - list->len)
        return -1;
    if (list->len + extra <= list->cap)
        return 0;

    size_t cap = list->cap ? list->cap : 8;
    while (cap < list->len + extra) {
        if (cap > SIZE_MAX / 2)
            return -1;
        cap *= 2;
    }
    if (cap > SIZE_MAX / sizeof(char *))
        return -1;

    char **items = realloc(list->items, cap * sizeof(char *));
    if (!items)
        return -1;

    list->items = items;
    list->cap = cap;
    return 0;
}

static char *duplicate_string(const char *string) {
    size_t size = strlen(string) + 1;
    char *copy = malloc(size);
    if (!copy)
        return NULL;
    memcpy(copy, string, size);
    return copy;
}

Strings *ss_new(void) {
    Strings *list = malloc(sizeof(*list));
    if (!list)
        return NULL;

    list->items = NULL;
    list->len = 0;
    list->cap = 0;
    return list;
}

int ss_add(Strings *list, const char *item) {
    if (!list || !item)
        return -1;
    if (strings_grow(list, 1) != 0)
        return -1;

    char *copy = duplicate_string(item);
    if (!copy)
        return -1;

    list->items[list->len++] = copy;
    return 0;
}

int ss_adopt(Strings *list, char *item) {
    if (!list)
        return -1;
    if (strings_grow(list, 1) != 0)
        return -1;

    list->items[list->len++] = item;
    return 0;
}

int ss_finalize(Strings *list) {
    if (!list)
        return -1;
    if (list->len > 0 && list->items[list->len - 1] == NULL)
        return 0;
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
    free(list);
}
