#ifndef CPM_FS_H
#define CPM_FS_H

char *read_file(const char *path);
char *get_cwd(void);
int path_exists(const char *path);
int ensure_dir(const char *dir);
int remove_path(const char *path);

#endif
