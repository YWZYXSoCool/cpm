#define _CRT_SECURE_NO_WARNINGS

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "argparse.h"
#include "build/build.h"
#include "cleanup.h"
#include "cli/command.h"
#include "dep/dep.h"
#include "error.h"
#include "log.h"
#include "platform/file_glob.h"
#include "platform/fs.h"
#include "platform/platform.h"
#include "platform/process.h"
#include "str.h"
#include "strings.h"

#define BUILD_DIR "build"

Global global = {0};
int g_log_verbose = 0;

int parse_options(struct argparse_option *options, int flags, int argc,
                  const char **argv) {
    if (argc <= 0) {
        return argc;
    }

    struct argparse argparse;
    argparse_init(&argparse, options, NULL, flags);

    return argparse_parse(&argparse, argc, argv);
}

static CtuffErr build_handler(int argc, const char **argv) {
    int use_release = 0;

    struct argparse_option options[] = {
        OPT_BOOLEAN(0, "release", &use_release, "build in release mode", NULL,
                    0, 0),
        OPT_END(),
    };
    parse_options(options, 0, argc, argv);

    return ctuff_build(use_release, NULL);
}

static CtuffErr clean_handler(int argc, const char **argv) {
    struct argparse_option options[] = {
        OPT_END(),
    };
    parse_options(options, 0, argc, argv);

    AUTO_FREE char *build_dir =
        str_format("%s" CTUFF_PATH_SEP BUILD_DIR, global.cwd);
    if (!build_dir)
        return ctuff_err_fmt(CTUFF_ERR_NOMEM, "Cannot build clean path");

    if (!path_exists(build_dir))
        debug("Nothing to clean: %s\n", build_dir);
    else if (remove_path(build_dir) != 0)
        return g_last_err;
    else
        info("Removed '%s'\n", build_dir);

    return CTUFF_OK;
}

static CtuffErr run_handler(int argc, const char **argv) {
    int use_release = 0;

    AUTO(Strings) Strings run_args = {0};
    AUTO_FREE char *artifact = NULL;

    struct argparse_option options[] = {
        OPT_BOOLEAN(0, "release", &use_release, "run the release build", NULL,
                    0, 0),
        OPT_END(),
    };
    parse_options(options, 0, argc, argv);

    if (ctuff_build(use_release, &artifact) != 0)
        return g_last_err;

    ss_add(&run_args, artifact);
    for (int i = 0; i < argc; i++)
        ss_add(&run_args, argv[i]);
    ss_finalize(&run_args);

    if (run_command(ss_argv(&run_args)) != 0)
        return ctuff_err_set(CTUFF_ERR_CLI_BUILD_FAILED);

    return CTUFF_OK;
}

/// Command 'fmt' handler
static CtuffErr fmt_handler(int argc, const char **argv) {
    int check_only = 0;
    AUTO(Strings) Strings sources = {0};
    AUTO(Strings) Strings fmt_args = {0};

    struct argparse_option options[] = {
        OPT_BOOLEAN(0, "check", &check_only,
                    "check formatting without modifying files", NULL, 0, 0),
        OPT_END(),
    };
    parse_options(options, 0, argc, argv);

    if (glob_expand("src" CTUFF_PATH_SEP "**" CTUFF_PATH_SEP "*.c", &sources) <
            0 ||
        glob_expand("src" CTUFF_PATH_SEP "**" CTUFF_PATH_SEP "*.h", &sources) <
            0)
        return g_last_err;

    if (ss_len(&sources) == 0) {
        info("No source files to format\n");
        return CTUFF_OK;
    }

    ss_add(&fmt_args, "clang-format");
    ss_add(&fmt_args, check_only ? "--dry-run" : "-i");
    if (check_only)
        ss_add(&fmt_args, "--Werror");

    for (size_t i = 0; i < ss_len(&sources); i++)
        ss_add(&fmt_args, ss_get(&sources, i));
    ss_finalize(&fmt_args);

    if (run_command(ss_argv(&fmt_args)) != 0)
        return ctuff_err_set(CTUFF_ERR_CLI_BUILD_FAILED);

    return CTUFF_OK;
}

static CtuffErr add_handler(int argc, const char **argv) {
    struct argparse_option options[] = {
        OPT_END(),
    };
    argc = parse_options(options, 0, argc, argv);
    if (argc != 2)
        return ctuff_err_fmt(CTUFF_ERR_INVALID_ARG,
                             "Usage: " CTUFF_NAME " add <name> <url>");
    return dep_add(argv[0], argv[1]);
}

static CtuffErr remove_handler(int argc, const char **argv) {
    struct argparse_option options[] = {
        OPT_END(),
    };
    argc = parse_options(options, 0, argc, argv);
    if (argc != 1)
        return ctuff_err_fmt(CTUFF_ERR_INVALID_ARG,
                             "Usage: " CTUFF_NAME " remove <name>");
    return dep_remove(argv[0]);
}

static CtuffErr install_handler(int argc, const char **argv) {
    struct argparse_option options[] = {
        OPT_END(),
    };
    argc = parse_options(options, 0, argc, argv);
    if (argc != 0)
        return ctuff_err_fmt(CTUFF_ERR_INVALID_ARG,
                             "Usage: " CTUFF_NAME " install");
    return dep_install_all();
}

static CtuffErr uninstall_handler(int argc, const char **argv) {
    struct argparse_option options[] = {
        OPT_END(),
    };
    argc = parse_options(options, 0, argc, argv);
    if (argc > 1)
        return ctuff_err_fmt(CTUFF_ERR_INVALID_ARG,
                             "Usage: " CTUFF_NAME " uninstall [name]");
    return dep_uninstall(argc == 1 ? argv[0] : NULL);
}

Command commands[] = {
    {"build", "build the project", build_handler},
    {"clean", "remove build outputs", clean_handler},
    {"run", "build and run the project", run_handler},
    {"fmt", "format sources with clang-format", fmt_handler},
    {"add", "declare a dependency", add_handler},
    {"remove", "remove a dependency declaration", remove_handler},
    {"install", "install declared dependencies", install_handler},
    {"i", "alias for install", install_handler},
    {"uninstall", "delete installed dependency files", uninstall_handler},
    {"new", "create a new project directory", new_handler},
    {"init", "initialize a project in the current directory", init_handler},
};
int command_count = sizeof(commands) / sizeof(commands[0]);
