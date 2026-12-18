#ifndef CTUFF_FILE_GLOB_H
#define CTUFF_FILE_GLOB_H

#include "common/strings.h"

int glob_expand(const char *pattern, Strings *out);

#endif
