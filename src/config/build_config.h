#ifndef CTUFF_BUILD_CONFIG_H
#define CTUFF_BUILD_CONFIG_H

#include "cJSON.h"
#include "error.h"
#include "strings.h"

typedef struct {
    char *cc;
    Strings cflags;
    Strings defines;
    Strings include_dirs;
    Strings sources;
} BuildConfig;

CtuffErr build_config_from_json(const cJSON *json, BuildConfig *out);
void build_config_free(BuildConfig *config);

DEFINE_CLEANUP(BuildConfig) {
    build_config_free(ptr);
}

#endif
