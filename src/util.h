#ifndef CPM_UTIL_H
#define CPM_UTIL_H

#include <stddef.h>

#include "strings.h"

#ifdef _WIN32
#    define CPM_PATH_SEP "\\"
#    define CPM_EXE_SUFFIX ".exe"
#else
#    define CPM_PATH_SEP "/"
#    define CPM_EXE_SUFFIX ""
#endif

#define KB(x) ((x) * 1024)
#define MB(x) (KB(x) * 1024)

char *str_format(const char *fmt, ...);
char *str_dup(const char *s);
char *read_file(const char *path);
char *get_cwd(void);
int streq(const char *s1, const char *s2);
int path_exists(const char *path);
int ensure_dir(const char *dir);
int remove_path(const char *path);
int glob_expand(const char *pattern, Strings *out);

#endif
