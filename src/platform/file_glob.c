#define _CRT_SECURE_NO_WARNINGS

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#    include <windows.h>
#    undef ERROR
#else
#    include <dirent.h>
#    include <glob.h>
#    include <sys/types.h>
#endif

#include "error.h"
#include "platform/file_glob.h"
#include "platform/platform.h"
#include "str.h"

static int wildcard_match(const char *pattern, const char *name) {
    const char *p = pattern;
    const char *n = name;
    const char *star = NULL;
    const char *retry = NULL;

    while (*n) {
        if (*p == '?' || *p == *n) {
            p++;
            n++;
        } else if (*p == '*') {
            star = p++;
            retry = n;
        } else if (star) {
            p = star + 1;
            n = ++retry;
        } else {
            return 0;
        }
    }
    while (*p == '*')
        p++;
    return *p == '\0';
}

static const char *find_recursive(const char *pattern) {
    for (const char *p = pattern; *p; p++) {
        if (p[0] == '*' && p[1] == '*' && (p[2] == '/' || p[2] == '\\'))
            return p;
    }
    return NULL;
}

#ifdef _WIN32
static CtuffErr collect_files(const char *dir, const char *file_pattern,
                              Strings *out) {
    char *sub_pattern = str_format("%s%s*", dir, CTUFF_PATH_SEP);
    if (!sub_pattern)
        return ctuff_err_set(CTUFF_ERR_NOMEM);

    WIN32_FIND_DATAA entry;
    HANDLE handle = FindFirstFileA(sub_pattern, &entry);
    free(sub_pattern);
    if (handle == INVALID_HANDLE_VALUE)
        return CTUFF_OK;

    CtuffErr ret = CTUFF_OK;
    do {
        if (streq(entry.cFileName, ".") || streq(entry.cFileName, ".."))
            continue;

        char *path = str_format("%s%s%s", dir, CTUFF_PATH_SEP, entry.cFileName);
        if (!path) {
            ret = g_last_err;
            break;
        }

        if (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            ret = collect_files(path, file_pattern, out);
            free(path);
        } else if (wildcard_match(file_pattern, entry.cFileName)) {
            if (ss_adopt(out, path) != 0) {
                free(path);
                ret = g_last_err;
            }
        } else {
            free(path);
        }

        if (ret != CTUFF_OK)
            break;
    } while (FindNextFileA(handle, &entry));

    FindClose(handle);
    return ret;
}
#else
static CtuffErr collect_files(const char *dir, const char *file_pattern,
                              Strings *out) {
    DIR *dp = opendir(dir);
    if (!dp)
        return CTUFF_OK;

    CtuffErr ret = CTUFF_OK;
    struct dirent *entry;
    while ((entry = readdir(dp)) != NULL) {
        if (streq(entry->d_name, ".") || streq(entry->d_name, ".."))
            continue;

        char *path = str_format("%s%s%s", dir, CTUFF_PATH_SEP, entry->d_name);
        if (!path) {
            ret = g_last_err;
            break;
        }

        CTUFF_STAT_TYPE st;
        if (CTUFF_STAT_FUNC(path, &st) == 0 && S_ISDIR(st.st_mode)) {
            ret = collect_files(path, file_pattern, out);
            free(path);
        } else if (wildcard_match(file_pattern, entry->d_name)) {
            if (ss_adopt(out, path) != 0) {
                free(path);
                ret = g_last_err;
            }
        } else {
            free(path);
        }

        if (ret != CTUFF_OK)
            break;
    }

    closedir(dp);
    return ret;
}
#endif

CtuffErr glob_expand(const char *pattern, Strings *out) {
    const char *rec = find_recursive(pattern);
    if (!rec) {
#ifdef _WIN32
        size_t dir_len = 0;
        char separator = '\0';
        for (const char *p = pattern; *p; p++) {
            if (*p == '/' || *p == '\\') {
                dir_len = (size_t)(p - pattern);
                separator = *p;
            }
        }

        WIN32_FIND_DATAA entry;
        HANDLE handle = FindFirstFileA(pattern, &entry);
        if (handle == INVALID_HANDLE_VALUE)
            return CTUFF_OK;

        CtuffErr ret = CTUFF_OK;
        do {
            if (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                continue;

            size_t name_len = strlen(entry.cFileName);
            size_t size = dir_len + (dir_len ? 1 : 0) + name_len + 1;
            char *path = malloc(size);
            if (!path) {
                ret = ctuff_err_set(CTUFF_ERR_NOMEM);
                break;
            }
            if (dir_len) {
                memcpy(path, pattern, dir_len);
                path[dir_len] = separator;
                memcpy(path + dir_len + 1, entry.cFileName, name_len + 1);
            } else {
                memcpy(path, entry.cFileName, name_len + 1);
            }
            if (ss_adopt(out, path) != 0) {
                free(path);
                ret = g_last_err;
            }
        } while (FindNextFileA(handle, &entry) && ret == CTUFF_OK);

        FindClose(handle);
        return ret;
#else
        glob_t glob_result;
        int result = glob(pattern, 0, NULL, &glob_result);
        if (result == GLOB_NOMATCH)
            return CTUFF_OK;
        if (result != 0)
            return ctuff_err_fmt(CTUFF_ERR_PLATFORM_GLOB, "Cannot match '%s'",
                                 pattern);

        for (size_t i = 0; i < glob_result.gl_pathc; i++) {
            if (ss_add(out, glob_result.gl_pathv[i]) != 0) {
                globfree(&glob_result);
                return g_last_err;
            }
        }
        globfree(&glob_result);
        return CTUFF_OK;
#endif
    }

    size_t dir_len = (size_t)(rec - pattern);
    const char *file_pattern = rec + 3;

    char *root;
    if (dir_len == 0) {
        root = str_dup(".");
    } else {
        root = malloc(dir_len + 1);
        if (root) {
            memcpy(root, pattern, dir_len);
            if (root[dir_len - 1] == '/' || root[dir_len - 1] == '\\')
                root[dir_len - 1] = '\0';
            else
                root[dir_len] = '\0';
        }
    }
    if (!root)
        return ctuff_err_set(CTUFF_ERR_NOMEM);

    CtuffErr ret = collect_files(root, file_pattern, out);
    free(root);
    return ret;
}
