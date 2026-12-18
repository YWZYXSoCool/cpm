#define _CRT_SECURE_NO_WARNINGS

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "cli/command.h"
#include "config/build_config.h"
#include "dep/dep.h"
#include "error.h"
#include "log.h"
#include "platform/file_glob.h"
#include "platform/fs.h"
#include "platform/platform.h"
#include "platform/process.h"
#include "str.h"
#include "strings.h"

static int valid_name(const char *name) {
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

static int check_name(const char *name) {
    if (valid_name(name))
        return CTUFF_OK;
    return ctuff_err_fmt(CTUFF_ERR_INVALID_ARG, "Invalid dependency name: %s",
                         name ? name : "(null)");
}

static char *vendor_path(const char *name) {
    return str_format("%s%s%s", VENDOR_DIR, CTUFF_PATH_SEP, name);
}

static char *vendor_file(const char *name, const char *file) {
    return str_format("%s%s%s%s%s", VENDOR_DIR, CTUFF_PATH_SEP, name,
                      CTUFF_PATH_SEP, file);
}

static cJSON *load_config(void) {
    char *content = read_file(CTUFF_NAME ".json");
    if (!content) {
        ctuff_err_fmt(CTUFF_ERR_CONFIG_OPEN,
                      "Cannot open '" CTUFF_NAME ".json'");
        return NULL;
    }

    cJSON *config = cJSON_Parse(content);
    free(content);
    if (!config)
        ctuff_err_fmt(CTUFF_ERR_CONFIG_PARSE,
                      "Cannot parse '" CTUFF_NAME ".json'");
    return config;
}

static int save_config(const cJSON *config) {
    char *text = cJSON_Print(config);
    if (!text)
        return ctuff_err_set(CTUFF_ERR_NOMEM);

    FILE *file = fopen(CTUFF_NAME ".json", "wb");
    if (!file) {
        free(text);
        return ctuff_err_fmt(CTUFF_ERR_CONFIG_OPEN,
                             "Cannot write '" CTUFF_NAME ".json'");
    }

    size_t len = strlen(text);
    int failed = fwrite(text, 1, len, file) != len;
    if (fclose(file) != 0)
        failed = 1;
    free(text);
    if (failed)
        return ctuff_err_fmt(CTUFF_ERR_CONFIG_OPEN,
                             "Cannot write '" CTUFF_NAME ".json'");
    return CTUFF_OK;
}

static cJSON *deps_object(cJSON *config, int create) {
    cJSON *deps = cJSON_GetObjectItem(config, "deps");
    if (!deps && create)
        deps = cJSON_AddObjectToObject(config, "deps");
    if (deps && !cJSON_IsObject(deps))
        return NULL;
    return deps;
}

static const char *dep_url(const cJSON *entry) {
    const cJSON *url = cJSON_GetObjectItem(entry, "url");
    return cJSON_IsString(url) ? url->valuestring : NULL;
}

int dep_add(const char *name, const char *url) {
    if (check_name(name) != 0)
        return g_last_err;
    if (!url || !*url)
        return ctuff_err_fmt(CTUFF_ERR_INVALID_ARG, "A git url is required");

    cJSON *config = load_config();
    if (!config)
        return g_last_err;

    cJSON *deps = deps_object(config, 1);
    if (!deps) {
        ctuff_err_fmt(CTUFF_ERR_CONFIG_MISSING_FIELD,
                      "Cannot read 'deps' in '" CTUFF_NAME ".json'");
        cJSON_Delete(config);
        return g_last_err;
    }

    if (cJSON_GetObjectItem(deps, name)) {
        ctuff_err_fmt(CTUFF_ERR_DEP_ALREADY_DECLARED,
                      "Dependency '%s' is already declared", name);
        cJSON_Delete(config);
        return g_last_err;
    }

    cJSON *entry = cJSON_AddObjectToObject(deps, name);
    if (!entry || !cJSON_AddStringToObject(entry, "url", url) ||
        save_config(config) != 0) {
        ctuff_err_fmt(CTUFF_ERR_DEP_INSTALL_FAILED,
                      "Cannot declare dependency '%s'", name);
        cJSON_Delete(config);
        return g_last_err;
    }

    cJSON_Delete(config);
    info("Added '%s' to deps\n", name);

    if (dep_install(name, url) != 0)
        return g_last_err;

    char *manifest = vendor_file(name, CTUFF_NAME ".json");
    if (!manifest)
        return g_last_err;
    if (!path_exists(manifest))
        warn("Dependency '%s' has no '" CTUFF_NAME
             ".json'; add a 'ctuff' build config in deps\n",
             name);
    free(manifest);
    return CTUFF_OK;
}

int dep_remove(const char *name) {
    if (check_name(name) != 0)
        return g_last_err;

    cJSON *config = load_config();
    if (!config)
        return g_last_err;

    cJSON *deps = deps_object(config, 0);
    if (!deps || !cJSON_GetObjectItem(deps, name)) {
        ctuff_err_fmt(CTUFF_ERR_DEP_NOT_DECLARED,
                      "Dependency '%s' is not declared", name);
        cJSON_Delete(config);
        return g_last_err;
    }

    cJSON_DeleteItemFromObject(deps, name);
    if (save_config(config) != 0) {
        cJSON_Delete(config);
        return g_last_err;
    }

    cJSON_Delete(config);
    info("Removed '%s' from deps; run '" CTUFF_NAME
         " uninstall %s' to delete its files\n",
         name, name);
    return CTUFF_OK;
}

int dep_install(const char *name, const char *url) {
    if (check_name(name) != 0)
        return g_last_err;
    if (!url || !*url)
        return ctuff_err_fmt(CTUFF_ERR_INVALID_ARG, "A git url is required");

    if (ensure_dir(VENDOR_DIR) != 0)
        return g_last_err;

    char *dest = vendor_path(name);
    if (!dest)
        return g_last_err;

    if (path_exists(dest)) {
        debug("Dependency '%s' is already installed\n", name);
        free(dest);
        return CTUFF_OK;
    }

    int ret = RUN_CMD("git", "clone", "--depth", "1", url, dest);
    free(dest);
    if (ret != CTUFF_OK)
        return ctuff_err_fmt(CTUFF_ERR_DEP_INSTALL_FAILED,
                             "Cannot install dependency '%s'", name);
    return CTUFF_OK;
}

int dep_install_all(void) {
    cJSON *config = load_config();
    if (!config)
        return g_last_err;

    int ret = CTUFF_OK;
    cJSON *deps = deps_object(config, 0);
    if (!deps) {
        ctuff_err_fmt(CTUFF_ERR_CONFIG_MISSING_FIELD,
                      "Cannot read 'deps' in '" CTUFF_NAME ".json'");
        ret = g_last_err;
        goto cleanup;
    }

    cJSON *entry;
    cJSON_ArrayForEach(entry, deps) {
        const char *url = dep_url(entry);
        if (!url) {
            ctuff_err_fmt(CTUFF_ERR_INVALID_ARG, "Dependency '%s' has no url",
                          entry->string);
            ret = g_last_err;
            break;
        }
        if (dep_install(entry->string, url) != 0) {
            ret = g_last_err;
            break;
        }
        info("Installed '%s'\n", entry->string);
    }

cleanup:
    cJSON_Delete(config);
    return ret;
}

static int uninstall_one(const char *name) {
    char *dest = vendor_path(name);
    if (!dest)
        return g_last_err;

    if (!path_exists(dest)) {
        debug("Nothing to uninstall: %s\n", dest);
        free(dest);
        return CTUFF_OK;
    }

    if (remove_path(dest) != 0) {
        free(dest);
        return g_last_err;
    }

    info("Removed '%s'\n", dest);
    free(dest);
    return CTUFF_OK;
}

int dep_uninstall(const char *name) {
    if (name)
        return check_name(name) == CTUFF_OK ? uninstall_one(name) : g_last_err;

    cJSON *config = load_config();
    if (!config)
        return g_last_err;

    int ret = CTUFF_OK;
    cJSON *deps = deps_object(config, 0);
    if (!deps) {
        ctuff_err_fmt(CTUFF_ERR_CONFIG_MISSING_FIELD,
                      "Cannot read 'deps' in '" CTUFF_NAME ".json'");
        ret = g_last_err;
        goto cleanup;
    }

    cJSON *entry;
    cJSON_ArrayForEach(entry, deps) {
        int r = check_name(entry->string);
        if (r == CTUFF_OK)
            r = uninstall_one(entry->string);
        if (r != CTUFF_OK) {
            ret = r;
            break;
        }
    }

cleanup:
    cJSON_Delete(config);
    return ret;
}

static int append_config_args(Strings *args, const char *name,
                              const BuildConfig *config) {
    int ret = CTUFF_OK;
    for (size_t i = 0; i < ss_len(&config->include_dirs); i++) {
        const char *dir = ss_get(&config->include_dirs, i);
        char *arg;
        if (!dir || !*dir || streq(dir, "."))
            arg = str_format("-I%s%s%s", VENDOR_DIR, CTUFF_PATH_SEP, name);
        else
            arg = str_format("-I%s%s%s%s%s", VENDOR_DIR, CTUFF_PATH_SEP, name,
                             CTUFF_PATH_SEP, dir);
        if (!arg || ss_add(args, arg) != 0) {
            free(arg);
            if (!arg)
                ctuff_err_set(CTUFF_ERR_NOMEM);
            ret = g_last_err;
            goto cleanup;
        }
        free(arg);
    }

    for (size_t i = 0; i < ss_len(&config->defines); i++) {
        char *arg = str_format("-D%s", ss_get(&config->defines, i));
        if (!arg || ss_add(args, arg) != 0) {
            free(arg);
            if (!arg)
                ctuff_err_set(CTUFF_ERR_NOMEM);
            ret = g_last_err;
            goto cleanup;
        }
        free(arg);
    }

    for (size_t i = 0; i < ss_len(&config->cflags); i++) {
        if (ss_add(args, ss_get(&config->cflags, i)) != 0) {
            ret = g_last_err;
            goto cleanup;
        }
    }

cleanup:
    return ret;
}

static int append_glob_sources(Strings *args, const char *name,
                               const char *pattern) {
    char *full = str_format("%s%s%s%s%s", VENDOR_DIR, CTUFF_PATH_SEP, name,
                            CTUFF_PATH_SEP, pattern);
    if (!full)
        return ctuff_err_set(CTUFF_ERR_NOMEM);

    AUTO(Strings) Strings files = {0};
    int ret = CTUFF_OK;
    if (glob_expand(full, &files) != 0) {
        ret = g_last_err;
    } else {
        for (size_t i = 0; i < ss_len(&files); i++) {
            if (ss_add(args, ss_get(&files, i)) != 0) {
                ret = g_last_err;
                break;
            }
        }
    }

    free(full);
    return ret;
}

static int append_dep_sources(Strings *args, const char *name,
                              const BuildConfig *config) {
    if (ss_len(&config->sources) == 0)
        return append_glob_sources(args, name, "src" CTUFF_PATH_SEP "*.c");

    for (size_t i = 0; i < ss_len(&config->sources); i++) {
        if (append_glob_sources(args, name, ss_get(&config->sources, i)) != 0)
            return g_last_err;
    }
    return CTUFF_OK;
}

int dep_compile_args(Strings *args) {
    if (!args)
        return ctuff_err_set(CTUFF_ERR_INVALID_ARG);

    cJSON *config = load_config();
    if (!config)
        return g_last_err;

    int ret = CTUFF_OK;
    cJSON *deps = deps_object(config, 0);
    if (!deps) {
        ctuff_err_fmt(CTUFF_ERR_CONFIG_MISSING_FIELD,
                      "Cannot read 'deps' in '" CTUFF_NAME ".json'");
        ret = g_last_err;
        goto cleanup;
    }

    cJSON *entry;
    cJSON_ArrayForEach(entry, deps) {
        const char *name = entry->string;
        if (check_name(name) != 0) {
            ret = g_last_err;
            break;
        }

        char *vendor = vendor_path(name);
        if (!vendor) {
            ret = g_last_err;
            break;
        }
        if (!path_exists(vendor)) {
            ctuff_err_fmt(CTUFF_ERR_DEP_NOT_INSTALLED,
                          "Dependency '%s' not installed; run '" CTUFF_NAME
                          " install'",
                          name);
            free(vendor);
            ret = g_last_err;
            break;
        }
        free(vendor);

        char *manifest = vendor_file(name, CTUFF_NAME ".json");
        if (!manifest) {
            ret = g_last_err;
            break;
        }

        const cJSON *inline_config = cJSON_GetObjectItem(entry, "ctuff");
        BuildConfig build = {0};
        if (path_exists(manifest)) {
            char *content = read_file(manifest);
            cJSON *own = content ? cJSON_Parse(content) : NULL;
            free(content);
            const cJSON *own_build =
                own ? cJSON_GetObjectItem(own, "build") : NULL;
            if (!cJSON_IsObject(own_build)) {
                ctuff_err_fmt(CTUFF_ERR_CONFIG_MISSING_FIELD,
                              "Missing 'build' section in '%s'", manifest);
                ret = g_last_err;
            } else if (build_config_from_json(own_build, &build) != 0) {
                ret = g_last_err;
            }
            cJSON_Delete(own);
        } else if (cJSON_IsObject(inline_config)) {
            if (build_config_from_json(inline_config, &build) != 0)
                ret = g_last_err;
        } else {
            ctuff_err_fmt(CTUFF_ERR_DEP_NO_BUILD_CONFIG,
                          "Dependency '%s' has no build configuration", name);
            ret = g_last_err;
        }

        if (ret == CTUFF_OK)
            ret = append_config_args(args, name, &build);
        if (ret == CTUFF_OK)
            ret = append_dep_sources(args, name, &build);
        build_config_free(&build);

        free(manifest);
        if (ret != CTUFF_OK)
            break;
    }

cleanup:
    cJSON_Delete(config);
    return ret;
}
