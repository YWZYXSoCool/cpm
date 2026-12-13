#define _CRT_SECURE_NO_WARNINGS

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#    include <direct.h>
#    include <windows.h>
#    undef ERROR
#    define getcwd_local _getcwd
#    define stat_local _stat
#    define stat_t struct _stat
#else
#    include <dirent.h>
#    include <ftw.h>
#    include <glob.h>
#    include <sys/types.h>
#    include <unistd.h>
#    define getcwd_local getcwd
#    define stat_local stat
#    define stat_t struct stat
#endif

#include "log.h"
#include "util.h"

char *str_format(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    va_list copy;
    va_copy(copy, args);
    int len = vsnprintf(NULL, 0, fmt, args);
    va_end(args);
    if (len < 0) {
        va_end(copy);
        return NULL;
    }

    size_t size = (size_t)len + 1;
    char *buf = malloc(size);
    if (buf)
        vsnprintf(buf, size, fmt, copy);
    va_end(copy);
    return buf;
}

char *str_dup(const char *s) {
    if (!s)
        return NULL;
    size_t len = strlen(s) + 1;
    char *copy = malloc(len);
    if (copy)
        memcpy(copy, s, len);
    return copy;
}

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

int streq(const char *s1, const char *s2) {
    return strcmp(s1, s2) == 0;
}

char *get_cwd(void) {
    char *cwd = getcwd_local(NULL, 0);
    if (!cwd)
        error("getcwd: %s\n", strerror(errno));
    return cwd;
}

int path_exists(const char *path) {
    stat_t st;
    return stat_local(path, &st) == 0;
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
static int remove_entry(const char *path) {
    DWORD attributes = GetFileAttributesA(path);
    if (attributes == INVALID_FILE_ATTRIBUTES)
        return -1;

    if (attributes & FILE_ATTRIBUTE_READONLY)
        SetFileAttributesA(path, attributes & ~FILE_ATTRIBUTE_READONLY);

    if (!(attributes & FILE_ATTRIBUTE_DIRECTORY))
        return DeleteFileA(path) ? 0 : -1;

    char *pattern = str_format("%s\\*", path);
    if (!pattern)
        return -1;

    WIN32_FIND_DATAA entry;
    HANDLE handle = FindFirstFileA(pattern, &entry);
    free(pattern);
    if (handle == INVALID_HANDLE_VALUE)
        return -1;

    int result = 0;
    do {
        if (streq(entry.cFileName, ".") || streq(entry.cFileName, ".."))
            continue;

        char *child = str_format("%s\\%s", path, entry.cFileName);
        if (!child) {
            result = -1;
            break;
        }

        int removed = remove_entry(child);
        free(child);
        if (removed != 0) {
            result = -1;
            break;
        }
    } while (FindNextFileA(handle, &entry));

    FindClose(handle);
    if (result != 0)
        return -1;

    return RemoveDirectoryA(path) ? 0 : -1;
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

int remove_path(const char *path) {
#ifdef _WIN32
    return remove_entry(path);
#else
    return nftw(path, remove_callback, 64, FTW_DEPTH | FTW_PHYS);
#endif
}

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
static int collect_files(const char *dir, const char *file_pattern,
                         Strings *out) {
    char *sub_pattern = str_format("%s%s*", dir, CPM_PATH_SEP);
    if (!sub_pattern)
        return -1;

    WIN32_FIND_DATAA entry;
    HANDLE handle = FindFirstFileA(sub_pattern, &entry);
    free(sub_pattern);
    if (handle == INVALID_HANDLE_VALUE)
        return 0;

    int ret = 0;
    do {
        if (streq(entry.cFileName, ".") || streq(entry.cFileName, ".."))
            continue;

        char *path = str_format("%s%s%s", dir, CPM_PATH_SEP, entry.cFileName);
        if (!path) {
            ret = -1;
            break;
        }

        if (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            ret = collect_files(path, file_pattern, out);
            free(path);
        } else if (wildcard_match(file_pattern, entry.cFileName)) {
            if (ss_adopt(out, path) != 0) {
                free(path);
                ret = -1;
            }
        } else {
            free(path);
        }

        if (ret != 0)
            break;
    } while (FindNextFileA(handle, &entry));

    FindClose(handle);
    return ret;
}
#else
static int collect_files(const char *dir, const char *file_pattern,
                         Strings *out) {
    DIR *dp = opendir(dir);
    if (!dp)
        return 0;

    int ret = 0;
    struct dirent *entry;
    while ((entry = readdir(dp)) != NULL) {
        if (streq(entry->d_name, ".") || streq(entry->d_name, ".."))
            continue;

        char *path = str_format("%s%s%s", dir, CPM_PATH_SEP, entry->d_name);
        if (!path) {
            ret = -1;
            break;
        }

        stat_t st;
        if (stat_local(path, &st) == 0 && S_ISDIR(st.st_mode)) {
            ret = collect_files(path, file_pattern, out);
            free(path);
        } else if (wildcard_match(file_pattern, entry->d_name)) {
            if (ss_adopt(out, path) != 0) {
                free(path);
                ret = -1;
            }
        } else {
            free(path);
        }

        if (ret != 0)
            break;
    }

    closedir(dp);
    return ret;
}
#endif

int glob_expand(const char *pattern, Strings *out) {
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
            return 0;

        int ret = 0;
        do {
            if (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                continue;

            size_t name_len = strlen(entry.cFileName);
            size_t size = dir_len + (dir_len ? 1 : 0) + name_len + 1;
            char *path = malloc(size);
            if (!path) {
                ret = -1;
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
                ret = -1;
            }
        } while (FindNextFileA(handle, &entry) && ret == 0);

        FindClose(handle);
        return ret;
#else
        glob_t glob_result;
        int result = glob(pattern, 0, NULL, &glob_result);
        if (result == GLOB_NOMATCH)
            return 0;
        if (result != 0)
            return -1;

        for (size_t i = 0; i < glob_result.gl_pathc; i++) {
            if (ss_add(out, glob_result.gl_pathv[i]) != 0) {
                globfree(&glob_result);
                return -1;
            }
        }
        globfree(&glob_result);
        return 0;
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
        return -1;

    int ret = collect_files(root, file_pattern, out);
    free(root);
    return ret;
}

int ensure_dir(const char *dir) {
    if (!dir || !*dir)
        return -1;

    if (path_exists(dir))
        return 0;

    char *tmp = str_dup(dir);
    if (!tmp)
        return -1;

    int result = 0;
    for (char *p = tmp + 1; *p; p++) {
        if (!is_separator(*p))
            continue;

        char separator = *p;
        *p = '\0';

        if (!path_exists(tmp)) {
            if (make_dir(tmp) != 0 && errno != EEXIST) {
                result = -1;
                break;
            }
        }

        *p = separator;
    }

    if (result == 0 && !path_exists(tmp)) {
        if (make_dir(tmp) != 0 && errno != EEXIST)
            result = -1;
    }

    free(tmp);
    return result;
}
