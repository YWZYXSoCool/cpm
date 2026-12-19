#ifndef CTUFF_FILE_GLOB_H
#define CTUFF_FILE_GLOB_H

#include "error.h"
#include "strings.h"

CtuffErr glob_expand(const char *pattern, Strings *out);

#endif
