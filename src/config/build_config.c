#define _CRT_SECURE_NO_WARNINGS

#include <stdlib.h>

#include "common/str.h"
#include "config/build_config.h"

static _Bool get_str_prop(const cJSON *const from, const char *key,
                          const char **out) {
    cJSON *object = cJSON_GetObjectItem(from, key);
    if (!cJSON_IsString(object))
        return 0;

    *out = object->valuestring;
    return 1;
}

static int load_string_array(Strings *out, const cJSON *from, const char *key) {
    cJSON *array = cJSON_GetObjectItem(from, key);
    if (!array)
        return 0;

    cJSON *item;
    cJSON_ArrayForEach(item, array) {
        if (cJSON_IsString(item)) {
            if (ss_add(out, item->valuestring) != 0)
                return -1;
        }
    }
    return 0;
}

int build_config_from_json(const cJSON *json, BuildConfig *out) {
    if (!json || !out)
        return -1;

    out->cc = NULL;
    out->cflags = ss_new();
    out->defines = ss_new();
    out->include_dirs = ss_new();
    out->sources = ss_new();
    if (!out->cflags || !out->defines || !out->include_dirs || !out->sources)
        goto fail;

    const char *cc;
    if (get_str_prop(json, "cc", &cc)) {
        out->cc = str_dup(cc);
        if (!out->cc)
            goto fail;
    }

    if (load_string_array(out->cflags, json, "cflags") != 0 ||
        load_string_array(out->defines, json, "defines") != 0 ||
        load_string_array(out->include_dirs, json, "include_dirs") != 0 ||
        load_string_array(out->sources, json, "sources") != 0)
        goto fail;

    return 0;

fail:
    build_config_free(out);
    return -1;
}

void build_config_free(BuildConfig *config) {
    if (!config)
        return;

    if (config->cflags)
        ss_free(config->cflags);
    if (config->defines)
        ss_free(config->defines);
    if (config->include_dirs)
        ss_free(config->include_dirs);
    if (config->sources)
        ss_free(config->sources);
    free(config->cc);

    config->cc = NULL;
    config->cflags = NULL;
    config->defines = NULL;
    config->include_dirs = NULL;
    config->sources = NULL;
}
