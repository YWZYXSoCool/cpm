#define _CRT_SECURE_NO_WARNINGS

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#include "build/build.h"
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

static CtuffErr collect_project_sources(const BuildConfig *build,
                                        Strings *sources) {
    if (ss_len(&build->sources) == 0)
        return glob_expand("src" CTUFF_PATH_SEP "**" CTUFF_PATH_SEP "*.c",
                           sources);

    for (size_t i = 0; i < ss_len(&build->sources); i++) {
        if (glob_expand(ss_get(&build->sources, i), sources) != 0)
            return g_last_err;
    }
    return CTUFF_OK;
}

CtuffErr ctuff_build(int use_release, char **artifact) {
    const char *cwd = global.cwd;

    AUTO(Project) Project project = {0};
    AUTO(Strings) Strings sources = {0};
    AUTO(Strings) Strings compile_args = {0};
    AUTO_FREE char *artifact_path = NULL;
    AUTO_FREE char *target_dir = NULL;

    target_dir = str_format("%s" CTUFF_PATH_SEP BUILD_DIR CTUFF_PATH_SEP "%s",
                            cwd, use_release ? RELEASE_DIR : DEBUG_DIR);
    if (!target_dir)
        return ctuff_err_fmt(CTUFF_ERR_NOMEM,
                             "Cannot build target directory path");

    if (ensure_dir(target_dir) != 0)
        return g_last_err;

    if (project_load(CTUFF_NAME ".json", &project) != 0)
        return g_last_err;

    info("Building '%s'\n", project.name);

    artifact_path = str_format("%s" CTUFF_PATH_SEP "%s" CTUFF_EXE_SUFFIX,
                               target_dir, project.name);
    if (!artifact_path)
        return ctuff_err_fmt(CTUFF_ERR_NOMEM, "Cannot build artifact path");

    const char *cc = global.cc ? global.cc : project.build.cc;
    if (!cc)
        return ctuff_err_set(CTUFF_ERR_CLI_CC_UNSET);

    if (collect_project_sources(&project.build, &sources) != 0)
        return g_last_err;

    if (ss_len(&sources) == 0)
        return ctuff_err_set(CTUFF_ERR_CLI_NO_SOURCE);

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
        AUTO_FREE char *include =
            str_format("-I%s", ss_get(&project.build.include_dirs, i));
        if (!include)
            return ctuff_err_fmt(CTUFF_ERR_NOMEM,
                                 "Cannot build include argument");
        ss_add(&compile_args, include);
    }

    for (size_t i = 0; i < ss_len(&project.build.defines); i++) {
        AUTO_FREE char *define =
            str_format("-D%s", ss_get(&project.build.defines, i));
        if (!define)
            return ctuff_err_fmt(CTUFF_ERR_NOMEM,
                                 "Cannot build define argument");
        ss_add(&compile_args, define);
    }

    for (size_t i = 0; i < ss_len(&project.build.cflags); i++)
        ss_add(&compile_args, ss_get(&project.build.cflags, i));

    if (dep_compile_args(&compile_args) != 0)
        return g_last_err;

    ss_finalize(&compile_args);

    int ret = run_command(ss_argv(&compile_args));
    if (ret != 0)
        return ctuff_err_fmt(CTUFF_ERR_CLI_BUILD_FAILED,
                             "Compiler exited with %d", ret);

    if (artifact) {
        *artifact = str_dup(artifact_path);
        if (!*artifact)
            return ctuff_err_fmt(CTUFF_ERR_NOMEM,
                                 "Cannot duplicate artifact path");
    }

    ctuff_err_set(CTUFF_OK);
    info("Building '%s' successfully!\n", project.name);
    return CTUFF_OK;
}
