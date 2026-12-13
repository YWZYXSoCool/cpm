#ifndef CPM_COMMAND_H
#define CPM_COMMAND_H

#include "argparse.h"

#define CPM_NAME "cpm"
#define CPM_VERSION "0.0.1"

typedef struct {
    char *cwd;
    const char *cc;
    int verbose;
} Global;

extern Global global;

typedef int (*CommandFn)(int argc, const char **argv);

typedef struct {
    const char *name;
    const char *brief;
    CommandFn fn;
} Command;

extern Command commands[];
extern int command_count;

int parse_options(struct argparse_option *options, int flags, int argc,
                  const char **argv);

#endif
