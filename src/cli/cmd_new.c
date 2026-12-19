#define _CRT_SECURE_NO_WARNINGS

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "argparse.h"
#include "cJSON.h"
#include "cli/command.h"
#include "error.h"
#include "log.h"
#include "platform/fs.h"
#include "platform/platform.h"
#include "str.h"

static char *dir_name(const char *path) {
    if (!path || !*path)
        return NULL;

    size_t len = strlen(path);
    while (len > 0 && (path[len - 1] == '/' || path[len - 1] == '\\'))
        len--;
    if (len == 0)
        return NULL;

    const char *start = path;
    for (size_t i = 0; i < len; i++) {
        if (path[i] == '/' || path[i] == '\\')
            start = path + i + 1;
    }

    return str_format("%.*s", (int)(len - (size_t)(start - path)), start);
}

static int valid_dir_name(const char *name) {
    if (!name || !*name)
        return 0;
    if (streq(name, ".") || streq(name, "..") || strstr(name, ".."))
        return 0;
    for (const char *p = name; *p; p++) {
        if (*p == '/' || *p == '\\' || *p == ':')
            return 0;
    }
    return 1;
}

static int create_default_config(const char *dir, const char *name) {
    char *path = str_format("%s%s" CTUFF_NAME ".json", dir, CTUFF_PATH_SEP);
    if (!path)
        return ctuff_err_set(CTUFF_ERR_NOMEM);

    if (path_exists(path)) {
        ctuff_err_fmt(CTUFF_ERR_CLI_ALREADY_EXISTS, "'%s' already exists",
                      path);
        free(path);
        return g_last_err;
    }

    cJSON *config = cJSON_CreateObject();
    char *text = NULL;
    ctuff_err_set(CTUFF_ERR_NOMEM);
    if (!config)
        goto cleanup;

    if (!cJSON_AddStringToObject(config, "name", name) ||
        !cJSON_AddStringToObject(config, "version", "0.1.0"))
        goto cleanup;

    cJSON *build = cJSON_AddObjectToObject(config, "build");
    if (!build || !cJSON_AddStringToObject(build, "cc", "clang") ||
        !cJSON_AddArrayToObject(build, "cflags") ||
        !cJSON_AddArrayToObject(build, "defines"))
        goto cleanup;

    cJSON *includes = cJSON_AddArrayToObject(build, "include_dirs");
    cJSON *sources = cJSON_AddArrayToObject(build, "sources");
    if (!includes || !sources)
        goto cleanup;

    cJSON *item = cJSON_CreateString("src");
    if (!item)
        goto cleanup;
    if (!cJSON_AddItemToArray(includes, item)) {
        cJSON_Delete(item);
        goto cleanup;
    }

    item = cJSON_CreateString("src/**/*.c");
    if (!item)
        goto cleanup;
    if (!cJSON_AddItemToArray(sources, item)) {
        cJSON_Delete(item);
        goto cleanup;
    }

    if (!cJSON_AddObjectToObject(config, "deps"))
        goto cleanup;

    text = cJSON_Print(config);
    if (!text)
        goto cleanup;

    char *output = str_format("%s\n", text);
    if (!output)
        goto cleanup;

    if (write_file(path, output) != CTUFF_OK) {
        free(output);
        goto cleanup;
    }
    free(output);

    ctuff_err_set(CTUFF_OK);
    info("Created '%s'\n", path);

cleanup:
    free(text);
    cJSON_Delete(config);
    free(path);
    return g_last_err;
}

static int init_in_dir(const char *dir, const char *name) {
    char *src = str_format("%s%ssrc", dir, CTUFF_PATH_SEP);
    if (!src)
        return ctuff_err_set(CTUFF_ERR_NOMEM);

    if (ensure_dir(dir) != 0 || ensure_dir(src) != 0) {
        ctuff_err_fmt(CTUFF_ERR_PLATFORM_DIR,
                      "Cannot create project directories in '%s'", dir);
    } else {
        create_default_config(dir, name);
    }

    free(src);
    return g_last_err;
}

int init_handler(int argc, const char **argv) {
    struct argparse_option options[] = {
        OPT_END(),
    };
    argc = parse_options(options, 0, argc, argv);
    if (argc != 0)
        return ctuff_err_fmt(CTUFF_ERR_INVALID_ARG,
                             "Usage: " CTUFF_NAME " init");

    char *name = dir_name(global.cwd);
    if (!name)
        return ctuff_err_fmt(CTUFF_ERR_INVALID_ARG,
                             "Cannot determine the project name");

    int ret = init_in_dir(global.cwd, name);
    free(name);
    return ret;
}

int new_handler(int argc, const char **argv) {
    struct argparse_option options[] = {
        OPT_END(),
    };
    argc = parse_options(options, 0, argc, argv);
    if (argc != 1)
        return ctuff_err_fmt(CTUFF_ERR_INVALID_ARG,
                             "Usage: " CTUFF_NAME " new <name>");

    const char *name = argv[0];
    if (!valid_dir_name(name))
        return ctuff_err_fmt(CTUFF_ERR_INVALID_ARG, "Invalid project name: %s",
                             name);

    char *dir = str_format("%s%s%s", global.cwd, CTUFF_PATH_SEP, name);
    if (!dir)
        return ctuff_err_set(CTUFF_ERR_NOMEM);

    if (path_exists(dir)) {
        ctuff_err_fmt(CTUFF_ERR_CLI_ALREADY_EXISTS, "'%s' already exists", dir);
    } else {
        init_in_dir(dir, name);
    }

    free(dir);
    return g_last_err;
}
