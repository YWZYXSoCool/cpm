#ifndef _WIN32
#    define _XOPEN_SOURCE 500
#endif
#define _CRT_SECURE_NO_WARNINGS

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#    include <direct.h>
#    include <windows.h>
#    undef ERROR
#    define getcwd_local _getcwd
#else
#    include <ftw.h>
#    include <unistd.h>
#    define getcwd_local getcwd
#endif

#include "error.h"
#include "platform/fs.h"
#include "platform/platform.h"
#include "str.h"

char *read_file(const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file)
        return NULL;

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return NULL;
    }
    long size = ftell(file);
    if (size < 0 || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }

    char *content = malloc((size_t)size + 1);
    if (!content) {
        fclose(file);
        return NULL;
    }

    size_t n = fread(content, 1, (size_t)size, file);
    content[n] = '\0';
    fclose(file);
    return content;
}

CtuffErr write_file(const char *path, const char *content) {
    if (!path || !content)
        return ctuff_err_set(CTUFF_ERR_INVALID_ARG);

    FILE *file = fopen(path, "wb");
    if (!file)
        return ctuff_err_fmt(CTUFF_ERR_PLATFORM_FILE, "Cannot open '%s'", path);

    size_t len = strlen(content);
    int failed = fwrite(content, 1, len, file) != len;
    if (fclose(file) != 0)
        failed = 1;
    if (failed)
        return ctuff_err_fmt(CTUFF_ERR_PLATFORM_FILE, "Cannot write '%s'",
                             path);
    return CTUFF_OK;
}

char *get_cwd(void) {
    char *cwd = getcwd_local(NULL, 0);
    if (!cwd)
        ctuff_err_fmt(CTUFF_ERR_PLATFORM_DIR, "getcwd: %s", strerror(errno));
    return cwd;
}

int path_exists(const char *path) {
    CTUFF_STAT_TYPE st;
    return CTUFF_STAT_FUNC(path, &st) == 0;
}

static int is_separator(char c) {
    if (c == '/')
        return 1;
#ifdef _WIN32
    if (c == '\\')
        return 1;
#endif
    return 0;
}

static int make_dir(const char *path) {
#ifdef _WIN32
    return _mkdir(path);
#else
    return mkdir(path, 0755);
#endif
}

#ifdef _WIN32
static CtuffErr remove_entry(const char *path) {
    DWORD attributes = GetFileAttributesA(path);
    if (attributes == INVALID_FILE_ATTRIBUTES)
        return ctuff_err_fmt(CTUFF_ERR_PLATFORM_FILE, "Cannot access '%s'",
                             path);

    if (attributes & FILE_ATTRIBUTE_READONLY)
        SetFileAttributesA(path, attributes & ~FILE_ATTRIBUTE_READONLY);

    if (!(attributes & FILE_ATTRIBUTE_DIRECTORY))
        return DeleteFileA(path) ? CTUFF_OK
                                 : ctuff_err_fmt(CTUFF_ERR_PLATFORM_FILE,
                                                 "Cannot delete '%s'", path);

    char *pattern = str_format("%s\\*", path);
    if (!pattern)
        return ctuff_err_set(CTUFF_ERR_NOMEM);

    WIN32_FIND_DATAA entry;
    HANDLE handle = FindFirstFileA(pattern, &entry);
    free(pattern);
    if (handle == INVALID_HANDLE_VALUE)
        return ctuff_err_fmt(CTUFF_ERR_PLATFORM_DIR, "Cannot enumerate '%s'",
                             path);

    CtuffErr result = CTUFF_OK;
    do {
        if (streq(entry.cFileName, ".") || streq(entry.cFileName, ".."))
            continue;

        char *child = str_format("%s\\%s", path, entry.cFileName);
        if (!child) {
            result = ctuff_err_set(CTUFF_ERR_NOMEM);
            break;
        }

        CtuffErr removed = remove_entry(child);
        free(child);
        if (removed != CTUFF_OK) {
            result = g_last_err;
            break;
        }
    } while (FindNextFileA(handle, &entry));

    FindClose(handle);
    if (result != CTUFF_OK)
        return result;

    return RemoveDirectoryA(path) ? CTUFF_OK
                                  : ctuff_err_fmt(CTUFF_ERR_PLATFORM_DIR,
                                                  "Cannot remove '%s'", path);
}
#else
static int remove_callback(const char *path, const struct stat *sb, int type,
                           struct FTW *ftw) {
    (void)sb;
    (void)type;
    (void)ftw;
    return remove(path);
}
#endif

CtuffErr remove_path(const char *path) {
#ifdef _WIN32
    return remove_entry(path);
#else
    int ret = nftw(path, remove_callback, 64, FTW_DEPTH | FTW_PHYS);
    if (ret != 0)
        return ctuff_err_fmt(CTUFF_ERR_PLATFORM_FILE, "Cannot remove '%s'",
                             path);
    return CTUFF_OK;
#endif
}

CtuffErr ensure_dir(const char *dir) {
    if (!dir || !*dir)
        return ctuff_err_set(CTUFF_ERR_INVALID_ARG);

    if (path_exists(dir))
        return CTUFF_OK;

    char *tmp = str_dup(dir);
    if (!tmp)
        return ctuff_err_set(CTUFF_ERR_NOMEM);

    CtuffErr result = CTUFF_OK;
    for (char *p = tmp + 1; *p; p++) {
        if (!is_separator(*p))
            continue;

        char separator = *p;
        *p = '\0';

        if (!path_exists(tmp)) {
            if (make_dir(tmp) != 0 && errno != EEXIST) {
                result = CTUFF_ERR_PLATFORM_DIR;
                break;
            }
        }

        *p = separator;
    }

    if (result == CTUFF_OK && !path_exists(tmp)) {
        if (make_dir(tmp) != 0 && errno != EEXIST)
            result = CTUFF_ERR_PLATFORM_DIR;
    }

    free(tmp);
    if (result != CTUFF_OK)
        return ctuff_err_fmt(CTUFF_ERR_PLATFORM_DIR, "Cannot create '%s'", dir);
    return CTUFF_OK;
}
