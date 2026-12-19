#ifndef CTUFF_ERROR_H
#define CTUFF_ERROR_H

#include <assert.h>
#include <stdarg.h>

enum {
    CTUFF_ERR_SEGMENT_SIZE = 100
};

typedef enum {
    CTUFF_OK = 0,
    CTUFF_ERR_NOMEM = 1,
    CTUFF_ERR_INVALID_ARG = 2,

    CTUFF_ERR_CONFIG = 100,
    CTUFF_ERR_CONFIG_OPEN,
    CTUFF_ERR_CONFIG_PARSE,
    CTUFF_ERR_CONFIG_MISSING_FIELD,

    CTUFF_ERR_DEP = 200,
    CTUFF_ERR_DEP_NOT_INSTALLED,
    CTUFF_ERR_DEP_ALREADY_DECLARED,
    CTUFF_ERR_DEP_NOT_DECLARED,
    CTUFF_ERR_DEP_INSTALL_FAILED,
    CTUFF_ERR_DEP_NO_BUILD_CONFIG,

    CTUFF_ERR_PLATFORM = 300,
    CTUFF_ERR_PLATFORM_FILE,
    CTUFF_ERR_PLATFORM_DIR,
    CTUFF_ERR_PLATFORM_GLOB,
    CTUFF_ERR_PLATFORM_PROCESS,

    CTUFF_ERR_CLI = 400,
    CTUFF_ERR_CLI_NO_SOURCE,
    CTUFF_ERR_CLI_CC_UNSET,
    CTUFF_ERR_CLI_ALREADY_EXISTS,
    CTUFF_ERR_CLI_BUILD_FAILED,
} CtuffErr;

typedef enum {
    CTUFF_EXIT_OK = 0,
    CTUFF_EXIT_GENERAL = 1,
    CTUFF_EXIT_CONFIG = 2,
    CTUFF_EXIT_DEP = 3,
    CTUFF_EXIT_PLATFORM = 4,
    CTUFF_EXIT_CLI = 5,
    CTUFF_EXIT_UNKNOWN = 6,
} CtuffExitCode;

static_assert(CTUFF_EXIT_UNKNOWN < 256, "exit codes must fit in 8 bits");
static_assert(CTUFF_ERR_CLI_BUILD_FAILED <
                  CTUFF_ERR_CLI + CTUFF_ERR_SEGMENT_SIZE,
              "last error segment overflowed");

#define CTUFF_ERR_MSG_SIZE 512

extern CtuffErr g_last_err;

const char *ctuff_err_msg(CtuffErr err);
CtuffErr ctuff_err_set(CtuffErr err);
CtuffErr ctuff_err_fmt(CtuffErr err, const char *fmt, ...);
const char *ctuff_last_msg(void);
CtuffExitCode ctuff_exit_code(CtuffErr err);

#endif
