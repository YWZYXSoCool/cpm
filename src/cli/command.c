#define _CRT_SECURE_NO_WARNINGS

#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "argparse.h"
#include "cJSON.h"
#include "cleanup.h"
#include "cli/command.h"
#include "config/project.h"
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
#define DEBUG_DIR "debug"
#define RELEASE_DIR "release"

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

static int collect_project_sources(const BuildConfig *build, Strings *sources) {
    if (ss_len(&build->sources) == 0)
        return glob_expand("src" CTUFF_PATH_SEP "**" CTUFF_PATH_SEP "*.c",
                           sources);

    for (size_t i = 0; i < ss_len(&build->sources); i++) {
        if (glob_expand(ss_get(&build->sources, i), sources) != 0)
            return g_last_err;
    }
    return CTUFF_OK;
}

static int run_build(int use_release, char **artifact) {
    int ret = CTUFF_OK;
    const char *cwd = global.cwd;

    AUTO(Project) Project project = {0};
    AUTO(Strings) Strings sources = {0};
    AUTO(Strings) Strings compile_args = {0};
    char *artifact_path = NULL;
    char *target_dir = NULL;

    target_dir = str_format("%s" CTUFF_PATH_SEP BUILD_DIR CTUFF_PATH_SEP "%s",
                            cwd, use_release ? RELEASE_DIR : DEBUG_DIR);
    if (!target_dir) {
        ctuff_err_fmt(CTUFF_ERR_NOMEM, "Cannot build target directory path");
        goto cleanup;
    }

    if (ensure_dir(target_dir) != 0)
        goto cleanup;

    if (project_load(CTUFF_NAME ".json", &project) != 0)
        goto cleanup;

    info("Building '%s'\n", project.name);

    artifact_path = str_format("%s" CTUFF_PATH_SEP "%s" CTUFF_EXE_SUFFIX,
                               target_dir, project.name);
    if (!artifact_path) {
        ctuff_err_fmt(CTUFF_ERR_NOMEM, "Cannot build artifact path");
        goto cleanup;
    }

    const char *cc = global.cc ? global.cc : project.build.cc;
    if (!cc) {
        ctuff_err_set(CTUFF_ERR_CLI_CC_UNSET);
        goto cleanup;
    }

    if (collect_project_sources(&project.build, &sources) != 0)
        goto cleanup;

    if (ss_len(&sources) == 0) {
        ctuff_err_set(CTUFF_ERR_CLI_NO_SOURCE);
        goto cleanup;
    }

    ss_init(&compile_args);

    ss_add(&compile_args, cc);
    ss_add(&compile_args, "-std=c23");
    ss_add(&compile_args, "-Wall");
    ss_add(&compile_args, "-Wextra");
    ss_add(&compile_args, "-o");
    ss_add(&compile_args, artifact_path);
    if (use_release)
        ss_add(&compile_args, "-DNDEBUG");

    for (size_t i = 0; i < ss_len(&sources); i++)
        ss_add(&compile_args, ss_get(&sources, i));

    for (size_t i = 0; i < ss_len(&project.build.include_dirs); i++) {
        char *include =
            str_format("-I%s", ss_get(&project.build.include_dirs, i));
        if (!include) {
            ctuff_err_fmt(CTUFF_ERR_NOMEM, "Cannot build include argument");
            goto cleanup;
        }
        ss_add(&compile_args, include);
        free(include);
    }

    for (size_t i = 0; i < ss_len(&project.build.defines); i++) {
        char *define = str_format("-D%s", ss_get(&project.build.defines, i));
        if (!define) {
            ctuff_err_fmt(CTUFF_ERR_NOMEM, "Cannot build define argument");
            goto cleanup;
        }
        ss_add(&compile_args, define);
        free(define);
    }

    for (size_t i = 0; i < ss_len(&project.build.cflags); i++)
        ss_add(&compile_args, ss_get(&project.build.cflags, i));

    if (dep_compile_args(&compile_args) != 0)
        goto cleanup;

    ss_finalize(&compile_args);

    ret = run_command(ss_argv(&compile_args));
    if (ret != 0) {
        ctuff_err_fmt(CTUFF_ERR_CLI_BUILD_FAILED, "Compiler exited with %d",
                      ret);
        goto cleanup;
    }

    if (artifact) {
        *artifact = str_dup(artifact_path);
        if (!*artifact) {
            ctuff_err_fmt(CTUFF_ERR_NOMEM, "Cannot duplicate artifact path");
            goto cleanup;
        }
    }

    ctuff_err_set(CTUFF_OK);
    info("Building '%s' successfully!\n", project.name);

cleanup:
    free(artifact_path);
    free(target_dir);
    return g_last_err != CTUFF_OK ? g_last_err : ret;
}

static int build_handler(int argc, const char **argv) {
    int use_release = 0;

    struct argparse_option options[] = {
        OPT_BOOLEAN(0, "release", &use_release, "build in release mode", NULL,
                    0, 0),
        OPT_END(),
    };
    parse_options(options, 0, argc, argv);

    return run_build(use_release, NULL);
}

static int clean_hanlder(int argc, const char **argv) {
    struct argparse_option options[] = {
        OPT_END(),
    };
    parse_options(options, 0, argc, argv);

    char *build_dir = str_format("%s" CTUFF_PATH_SEP BUILD_DIR, global.cwd);
    if (!build_dir)
        return ctuff_err_fmt(CTUFF_ERR_NOMEM, "Cannot build clean path");

    int result = CTUFF_OK;
    if (!path_exists(build_dir)) {
        debug("Nothing to clean: %s\n", build_dir);
    } else if (remove_path(build_dir) != 0) {
        free(build_dir);
        return g_last_err;
    } else {
        info("Removed '%s'\n", build_dir);
    }

    free(build_dir);
    return result;
}

static int run_handler(int argc, const char **argv) {
    int ret = CTUFF_OK;
    int use_release = 0;

    AUTO(Strings) Strings run_args = {0};
    char *artifact = NULL;

    struct argparse_option options[] = {
        OPT_BOOLEAN(0, "release", &use_release, "run the release build", NULL,
                    0, 0),
        OPT_END(),
    };
    parse_options(options, 0, argc, argv);

    if (run_build(use_release, &artifact) != 0)
        goto cleanup;

    ss_add(&run_args, artifact);
    for (int i = 0; i < argc; i++)
        ss_add(&run_args, argv[i]);
    ss_finalize(&run_args);

    ret = run_command(ss_argv(&run_args));
    if (ret != 0)
        ctuff_err_set(CTUFF_ERR_CLI_BUILD_FAILED);

cleanup:
    free(artifact);
    return g_last_err != CTUFF_OK ? g_last_err : ret;
}

/// Command 'fmt' handler
static int fmt_handler(int argc, const char **argv) {
    int ret = CTUFF_OK;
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
            0) {
        goto cleanup;
    }

    if (ss_len(&sources) == 0) {
        info("No source files to format\n");
        goto cleanup;
    }

    ss_add(&fmt_args, "clang-format");
    ss_add(&fmt_args, check_only ? "--dry-run" : "-i");
    if (check_only)
        ss_add(&fmt_args, "--Werror");

    for (size_t i = 0; i < ss_len(&sources); i++)
        ss_add(&fmt_args, ss_get(&sources, i));
    ss_finalize(&fmt_args);

    ret = run_command(ss_argv(&fmt_args));
    if (ret != 0)
        ctuff_err_set(CTUFF_ERR_CLI_BUILD_FAILED);

cleanup:
    return g_last_err != CTUFF_OK ? g_last_err : ret;
}

static int add_handler(int argc, const char **argv) {
    struct argparse_option options[] = {
        OPT_END(),
    };
    argc = parse_options(options, 0, argc, argv);
    if (argc != 2)
        return ctuff_err_fmt(CTUFF_ERR_INVALID_ARG,
                             "Usage: " CTUFF_NAME " add <name> <url>");
    return dep_add(argv[0], argv[1]);
}

static int remove_handler(int argc, const char **argv) {
    struct argparse_option options[] = {
        OPT_END(),
    };
    argc = parse_options(options, 0, argc, argv);
    if (argc != 1)
        return ctuff_err_fmt(CTUFF_ERR_INVALID_ARG,
                             "Usage: " CTUFF_NAME " remove <name>");
    return dep_remove(argv[0]);
}

static int install_handler(int argc, const char **argv) {
    struct argparse_option options[] = {
        OPT_END(),
    };
    argc = parse_options(options, 0, argc, argv);
    if (argc != 0)
        return ctuff_err_fmt(CTUFF_ERR_INVALID_ARG,
                             "Usage: " CTUFF_NAME " install");
    return dep_install_all();
}

static int uninstall_handler(int argc, const char **argv) {
    struct argparse_option options[] = {
        OPT_END(),
    };
    argc = parse_options(options, 0, argc, argv);
    if (argc > 1)
        return ctuff_err_fmt(CTUFF_ERR_INVALID_ARG,
                             "Usage: " CTUFF_NAME " uninstall [name]");
    return dep_uninstall(argc == 1 ? argv[0] : NULL);
}

static char *dir_name(const char *path) {
    if (!path || !*path)
        return NULL;

    size_t len = strlen(path);
    while (len > 0 && (path[len - 1] == '/' || path[len - 1] == '\\'))
        len--;
    if (len == 0)
        return NULL;

    const char *start = path;
    for (size_t i = 0; i < len; i++) {
        if (path[i] == '/' || path[i] == '\\')
            start = path + i + 1;
    }

    return str_format("%.*s", (int)(len - (size_t)(start - path)), start);
}

static int valid_dir_name(const char *name) {
    if (!name || !*name)
        return 0;
    if (streq(name, ".") || streq(name, "..") || strstr(name, ".."))
        return 0;
    for (const char *p = name; *p; p++) {
        if (*p == '/' || *p == '\\' || *p == ':')
            return 0;
    }
    return 1;
}

static int create_default_config(const char *dir, const char *name) {
    char *path = str_format("%s%s" CTUFF_NAME ".json", dir, CTUFF_PATH_SEP);
    if (!path)
        return ctuff_err_set(CTUFF_ERR_NOMEM);

    if (path_exists(path)) {
        ctuff_err_fmt(CTUFF_ERR_CLI_ALREADY_EXISTS, "'%s' already exists",
                      path);
        free(path);
        return g_last_err;
    }

    cJSON *config = cJSON_CreateObject();
    char *text = NULL;
    ctuff_err_set(CTUFF_ERR_NOMEM);
    if (!config)
        goto cleanup;

    if (!cJSON_AddStringToObject(config, "name", name) ||
        !cJSON_AddStringToObject(config, "version", "0.1.0"))
        goto cleanup;

    cJSON *build = cJSON_AddObjectToObject(config, "build");
    if (!build || !cJSON_AddStringToObject(build, "cc", "clang") ||
        !cJSON_AddArrayToObject(build, "cflags") ||
        !cJSON_AddArrayToObject(build, "defines"))
        goto cleanup;

    cJSON *includes = cJSON_AddArrayToObject(build, "include_dirs");
    cJSON *sources = cJSON_AddArrayToObject(build, "sources");
    if (!includes || !sources)
        goto cleanup;

    cJSON *item = cJSON_CreateString("src");
    if (!item)
        goto cleanup;
    if (!cJSON_AddItemToArray(includes, item)) {
        cJSON_Delete(item);
        goto cleanup;
    }

    item = cJSON_CreateString("src/**/*.c");
    if (!item)
        goto cleanup;
    if (!cJSON_AddItemToArray(sources, item)) {
        cJSON_Delete(item);
        goto cleanup;
    }

    if (!cJSON_AddObjectToObject(config, "deps"))
        goto cleanup;

    text = cJSON_Print(config);
    if (!text)
        goto cleanup;

    char *output = str_format("%s\n", text);
    if (!output)
        goto cleanup;

    if (write_file(path, output) != CTUFF_OK) {
        free(output);
        goto cleanup;
    }
    free(output);

    ctuff_err_set(CTUFF_OK);
    info("Created '%s'\n", path);

cleanup:
    free(text);
    cJSON_Delete(config);
    free(path);
    return g_last_err;
}

static int init_in_dir(const char *dir, const char *name) {
    char *src = str_format("%s%ssrc", dir, CTUFF_PATH_SEP);
    if (!src)
        return ctuff_err_set(CTUFF_ERR_NOMEM);

    if (ensure_dir(dir) != 0 || ensure_dir(src) != 0) {
        ctuff_err_fmt(CTUFF_ERR_PLATFORM_DIR,
                      "Cannot create project directories in '%s'", dir);
    } else {
        create_default_config(dir, name);
    }

    free(src);
    return g_last_err;
}

static int init_handler(int argc, const char **argv) {
    struct argparse_option options[] = {
        OPT_END(),
    };
    argc = parse_options(options, 0, argc, argv);
    if (argc != 0)
        return ctuff_err_fmt(CTUFF_ERR_INVALID_ARG,
                             "Usage: " CTUFF_NAME " init");

    char *name = dir_name(global.cwd);
    if (!name)
        return ctuff_err_fmt(CTUFF_ERR_INVALID_ARG,
                             "Cannot determine the project name");

    int ret = init_in_dir(global.cwd, name);
    free(name);
    return ret;
}

static int new_handler(int argc, const char **argv) {
    struct argparse_option options[] = {
        OPT_END(),
    };
    argc = parse_options(options, 0, argc, argv);
    if (argc != 1)
        return ctuff_err_fmt(CTUFF_ERR_INVALID_ARG,
                             "Usage: " CTUFF_NAME " new <name>");

    const char *name = argv[0];
    if (!valid_dir_name(name))
        return ctuff_err_fmt(CTUFF_ERR_INVALID_ARG, "Invalid project name: %s",
                             name);

    char *dir = str_format("%s%s%s", global.cwd, CTUFF_PATH_SEP, name);
    if (!dir)
        return ctuff_err_set(CTUFF_ERR_NOMEM);

    if (path_exists(dir)) {
        ctuff_err_fmt(CTUFF_ERR_CLI_ALREADY_EXISTS, "'%s' already exists", dir);
    } else {
        init_in_dir(dir, name);
    }

    free(dir);
    return g_last_err;
}

Command commands[] = {
    {"build", "build the project", build_handler},
    {"clean", "remove build outputs", clean_hanlder},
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
