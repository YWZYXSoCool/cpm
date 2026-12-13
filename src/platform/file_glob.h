#ifndef CPM_FILE_GLOB_H
#define CPM_FILE_GLOB_H

#include "common/strings.h"

int glob_expand(const char *pattern, Strings *out);

#endif
