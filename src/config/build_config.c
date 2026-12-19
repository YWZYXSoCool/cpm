#define _CRT_SECURE_NO_WARNINGS

#include <stdlib.h>

#include "config/build_config.h"
#include "error.h"
#include "str.h"

static _Bool get_str_prop(const cJSON *const from, const char *key,
                          const char **out) {
    cJSON *object = cJSON_GetObjectItem(from, key);
    if (!cJSON_IsString(object))
        return 0;

    *out = object->valuestring;
    return 1;
}

static CtuffErr load_string_array(Strings *out, const cJSON *from,
                                  const char *key) {
    cJSON *array = cJSON_GetObjectItem(from, key);
    if (!array)
        return CTUFF_OK;

    cJSON *item;
    cJSON_ArrayForEach(item, array) {
        if (cJSON_IsString(item)) {
            if (ss_add(out, item->valuestring) != 0)
                return g_last_err;
        }
    }
    return CTUFF_OK;
}

CtuffErr build_config_from_json(const cJSON *json, BuildConfig *out) {
    if (!json || !out)
        return ctuff_err_set(CTUFF_ERR_INVALID_ARG);

    AUTO(BuildConfig) BuildConfig config = {0};

    const char *cc;
    if (get_str_prop(json, "cc", &cc)) {
        config.cc = str_dup(cc);
        if (!config.cc)
            return ctuff_err_set(CTUFF_ERR_NOMEM);
    }

    if (load_string_array(&config.cflags, json, "cflags") != 0 ||
        load_string_array(&config.defines, json, "defines") != 0 ||
        load_string_array(&config.include_dirs, json, "include_dirs") != 0 ||
        load_string_array(&config.sources, json, "sources") != 0)
        return g_last_err;

    *out = config;
    config = (BuildConfig){0};
    return CTUFF_OK;
}

void build_config_free(BuildConfig *config) {
    if (!config)
        return;

    ss_free(&config->cflags);
    ss_free(&config->defines);
    ss_free(&config->include_dirs);
    ss_free(&config->sources);
    free(config->cc);
    config->cc = NULL;
}
