#ifndef DEP_H
#define DEP_H

#include "common/strings.h"

#define VENDOR_DIR "vendor"

int dep_add(const char *name, const char *url);
int dep_remove(const char *name);
/// Invoke git to clone dep
int dep_install(const char *name, const char *url);
int dep_install_all(void);
int dep_uninstall(const char *name);
int dep_compile_args(Strings *args);

#endif
