#define _CRT_SECURE_NO_WARNINGS

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "cli/command.h"
#include "common/log.h"
#include "common/str.h"
#include "common/strings.h"
#include "config/build_config.h"
#include "dep/dep.h"
#include "platform/file_glob.h"
#include "platform/fs.h"
#include "platform/platform.h"
#include "platform/process.h"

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
        return 0;
    error("Invalid dependency name: %s\n", name ? name : "(null)");
    return -1;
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
        error("Cannot open '" CTUFF_NAME ".json'\n");
        return NULL;
    }

    cJSON *config = cJSON_Parse(content);
    free(content);
    if (!config)
        error("Cannot parse '" CTUFF_NAME ".json'\n");
    return config;
}

static int save_config(const cJSON *config) {
    char *text = cJSON_Print(config);
    if (!text)
        return -1;

    FILE *file = fopen(CTUFF_NAME ".json", "wb");
    if (!file) {
        free(text);
        return -1;
    }

    size_t len = strlen(text);
    int ret = fwrite(text, 1, len, file) == len ? 0 : -1;
    if (fclose(file) != 0)
        ret = -1;
    free(text);
    return ret;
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
        return -1;
    if (!url || !*url) {
        error("A git url is required\n");
        return -1;
    }

    cJSON *config = load_config();
    if (!config)
        return -1;

    cJSON *deps = deps_object(config, 1);
    if (!deps) {
        error("Cannot read 'deps' in '" CTUFF_NAME ".json'\n");
        cJSON_Delete(config);
        return -1;
    }

    if (cJSON_GetObjectItem(deps, name)) {
        error("Dependency '%s' is already declared\n", name);
        cJSON_Delete(config);
        return -1;
    }

    cJSON *entry = cJSON_AddObjectToObject(deps, name);
    if (!entry || !cJSON_AddStringToObject(entry, "url", url) ||
        save_config(config) != 0) {
        error("Cannot declare dependency '%s'\n", name);
        cJSON_Delete(config);
        return -1;
    }

    cJSON_Delete(config);
    info("Added '%s' to deps\n", name);

    if (dep_install(name, url) != 0)
        return -1;

    char *manifest = vendor_file(name, CTUFF_NAME ".json");
    if (!manifest)
        return -1;
    if (!path_exists(manifest))
        warn("Dependency '%s' has no '" CTUFF_NAME
             ".json'; add a 'ctuff' build config in deps\n",
             name);
    free(manifest);
    return 0;
}

int dep_remove(const char *name) {
    if (check_name(name) != 0)
        return -1;

    cJSON *config = load_config();
    if (!config)
        return -1;

    cJSON *deps = deps_object(config, 0);
    if (!deps || !cJSON_GetObjectItem(deps, name)) {
        error("Dependency '%s' is not declared\n", name);
        cJSON_Delete(config);
        return -1;
    }

    cJSON_DeleteItemFromObject(deps, name);
    if (save_config(config) != 0) {
        error("Cannot write '" CTUFF_NAME ".json'\n");
        cJSON_Delete(config);
        return -1;
    }

    cJSON_Delete(config);
    info("Removed '%s' from deps; run '" CTUFF_NAME
         " uninstall %s' to delete its files\n",
         name, name);
    return 0;
}

int dep_install(const char *name, const char *url) {
    if (check_name(name) != 0)
        return -1;
    if (!url || !*url) {
        error("A git url is required\n");
        return -1;
    }

    if (ensure_dir(VENDOR_DIR) != 0) {
        return -1;
    }

    char *dest = vendor_path(name);
    if (!dest)
        return -1;

    if (path_exists(dest)) {
        debug("Dependency '%s' is already installed\n", name);
        free(dest);
        return 0;
    }

    int ret = RUN_CMD("git", "clone", "--depth", "1", url, dest);

    free(dest);
    return ret;
}

int dep_install_all(void) {
    cJSON *config = load_config();
    if (!config)
        return -1;

    int ret = 0;
    cJSON *deps = deps_object(config, 0);
    if (!deps)
        goto cleanup;

    cJSON *entry;
    cJSON_ArrayForEach(entry, deps) {
        const char *url = dep_url(entry);
        if (!url) {
            error("Dependency '%s' has no url\n", entry->string);
            ret = -1;
            break;
        }
        if (dep_install(entry->string, url) != 0) {
            ret = -1;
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
        return -1;

    if (!path_exists(dest)) {
        debug("Nothing to uninstall: %s\n", dest);
        free(dest);
        return 0;
    }

    if (remove_path(dest) != 0) {
        error("Cannot remove '%s'\n", dest);
        free(dest);
        return -1;
    }

    info("Removed '%s'\n", dest);
    free(dest);
    return 0;
}

int dep_uninstall(const char *name) {
    if (name)
        return check_name(name) == 0 ? uninstall_one(name) : -1;

    cJSON *config = load_config();
    if (!config)
        return -1;

    int ret = 0;
    cJSON *deps = deps_object(config, 0);
    if (!deps)
        goto cleanup;

    cJSON *entry;
    cJSON_ArrayForEach(entry, deps) {
        if (check_name(entry->string) != 0 ||
            uninstall_one(entry->string) != 0) {
            ret = -1;
            break;
        }
    }

cleanup:
    cJSON_Delete(config);
    return ret;
}

static int append_config_args(Strings *args, const char *name,
                              const BuildConfig *config) {
    int ret = 0;
    for (size_t i = 0; i < ss_len(config->include_dirs); i++) {
        const char *dir = ss_get(config->include_dirs, i);
        char *arg;
        if (!dir || !*dir || streq(dir, "."))
            arg = str_format("-I%s%s%s", VENDOR_DIR, CTUFF_PATH_SEP, name);
        else
            arg = str_format("-I%s%s%s%s%s", VENDOR_DIR, CTUFF_PATH_SEP, name,
                             CTUFF_PATH_SEP, dir);
        if (!arg || ss_add(args, arg) != 0) {
            free(arg);
            ret = -1;
            goto cleanup;
        }
        free(arg);
    }

    for (size_t i = 0; i < ss_len(config->defines); i++) {
        char *arg = str_format("-D%s", ss_get(config->defines, i));
        if (!arg || ss_add(args, arg) != 0) {
            free(arg);
            ret = -1;
            goto cleanup;
        }
        free(arg);
    }

    for (size_t i = 0; i < ss_len(config->cflags); i++) {
        if (ss_add(args, ss_get(config->cflags, i)) != 0) {
            ret = -1;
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
        return -1;

    Strings *files = ss_new();
    int ret = 0;
    if (!files) {
        ret = -1;
    } else if (glob_expand(full, files) != 0) {
        error("Cannot enumerate source files of '%s'\n", name);
        ret = -1;
    } else {
        for (size_t i = 0; i < ss_len(files); i++) {
            if (ss_add(args, ss_get(files, i)) != 0) {
                ret = -1;
                break;
            }
        }
    }

    ss_free(files);
    free(full);
    return ret;
}

static int append_dep_sources(Strings *args, const char *name,
                              const BuildConfig *config) {
    if (ss_len(config->sources) == 0)
        return append_glob_sources(args, name, "src" CTUFF_PATH_SEP "*.c");

    for (size_t i = 0; i < ss_len(config->sources); i++) {
        if (append_glob_sources(args, name, ss_get(config->sources, i)) != 0)
            return -1;
    }
    return 0;
}

int dep_compile_args(Strings *args) {
    if (!args)
        return -1;

    cJSON *config = load_config();
    if (!config)
        return -1;

    int ret = 0;
    cJSON *deps = deps_object(config, 0);
    if (!deps)
        goto cleanup;

    cJSON *entry;
    cJSON_ArrayForEach(entry, deps) {
        const char *name = entry->string;
        if (check_name(name) != 0) {
            ret = -1;
            break;
        }

        char *vendor = vendor_path(name);
        if (!vendor) {
            ret = -1;
            break;
        }
        if (!path_exists(vendor)) {
            error("Dependency '%s' not installed; run '" CTUFF_NAME " install'\n",
                  name);
            free(vendor);
            ret = -1;
            break;
        }
        free(vendor);

        char *manifest = vendor_file(name, CTUFF_NAME ".json");
        if (!manifest) {
            ret = -1;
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
                error("Missing 'build' section in '%s'\n", manifest);
                ret = -1;
            } else if (build_config_from_json(own_build, &build) != 0) {
                ret = -1;
            }
            cJSON_Delete(own);
        } else if (cJSON_IsObject(inline_config)) {
            if (build_config_from_json(inline_config, &build) != 0)
                ret = -1;
        } else {
            error("Dependency '%s' has no build configuration\n", name);
            ret = -1;
        }

        if (ret == 0)
            ret = append_config_args(args, name, &build);
        if (ret == 0)
            ret = append_dep_sources(args, name, &build);
        build_config_free(&build);

        free(manifest);
        if (ret != 0)
            break;
    }

cleanup:
    cJSON_Delete(config);
    return ret;
}
