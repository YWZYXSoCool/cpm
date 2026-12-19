#ifndef CTUFF_COMMAND_H
#define CTUFF_COMMAND_H

#include "argparse.h"
#include "error.h"

#define CTUFF_NAME "ctuff"
#define CTUFF_VERSION "0.0.1"

typedef struct {
    char *cwd;
    const char *cc;
    int verbose;
} Global;

extern Global global;

typedef CtuffErr (*CommandHandler)(int argc, const char **argv);

typedef struct {
    const char *name;
    const char *brief;
    CommandHandler handler;
} Command;

extern Command commands[];
extern int command_count;

int parse_options(struct argparse_option *options, int flags, int argc,
                  const char **argv);

CtuffErr new_handler(int argc, const char **argv);
CtuffErr init_handler(int argc, const char **argv);

#endif
