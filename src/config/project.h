#ifndef CTUFF_PROJECT_H
#define CTUFF_PROJECT_H

#include "cleanup.h"
#include "config/build_config.h"
#include "error.h"

typedef struct {
    char *name;
    char *version;
    BuildConfig build;
} Project;

CtuffErr project_load(const char *path, Project *out);
void project_free(Project *project);

DEFINE_CLEANUP(Project) {
    project_free(ptr);
}

#endif
