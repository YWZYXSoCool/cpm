#ifndef CTUFF_FS_H
#define CTUFF_FS_H

#include "error.h"

char *read_file(const char *path);
CtuffErr write_file(const char *path, const char *content);
char *get_cwd(void);
int path_exists(const char *path);
CtuffErr ensure_dir(const char *dir);
CtuffErr remove_path(const char *path);

#endif
