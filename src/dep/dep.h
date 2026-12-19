#ifndef DEP_H
#define DEP_H

#include "error.h"
#include "strings.h"

#define VENDOR_DIR "vendor"

CtuffErr dep_add(const char *name, const char *url);
CtuffErr dep_remove(const char *name);
/// Invoke git to clone dep
CtuffErr dep_install(const char *name, const char *url);
CtuffErr dep_install_all(void);
CtuffErr dep_uninstall(const char *name);
CtuffErr dep_compile_args(Strings *args);

#endif
