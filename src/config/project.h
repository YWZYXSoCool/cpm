#ifndef CTUFF_PROJECT_H
#define CTUFF_PROJECT_H

#include "config/build_config.h"

typedef struct {
    char *name;
    char *version;
    BuildConfig build;
} Project;

Project *project_load(const char *path);
void project_free(Project *project);

#endif
