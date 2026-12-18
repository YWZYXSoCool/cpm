#include <stdio.h>

#include "error.h"

CtuffErr g_last_err = CTUFF_OK;

static char last_msg_buf[CTUFF_ERR_MSG_SIZE];

const char *ctuff_err_msg(CtuffErr err) {
    switch (err) {
    case CTUFF_OK:
        return "Success";
    case CTUFF_ERR_NOMEM:
        return "Out of memory";
    case CTUFF_ERR_INVALID_ARG:
        return "Invalid argument";

    case CTUFF_ERR_CONFIG:
        return "Configuration error";
    case CTUFF_ERR_CONFIG_OPEN:
        return "Cannot open configuration file";
    case CTUFF_ERR_CONFIG_PARSE:
        return "Cannot parse configuration file";
    case CTUFF_ERR_CONFIG_MISSING_FIELD:
        return "Missing required field in configuration";

    case CTUFF_ERR_DEP:
        return "Dependency error";
    case CTUFF_ERR_DEP_NOT_INSTALLED:
        return "Dependency is not installed";
    case CTUFF_ERR_DEP_ALREADY_DECLARED:
        return "Dependency is already declared";
    case CTUFF_ERR_DEP_NOT_DECLARED:
        return "Dependency is not declared";
    case CTUFF_ERR_DEP_INSTALL_FAILED:
        return "Failed to install dependency";
    case CTUFF_ERR_DEP_NO_BUILD_CONFIG:
        return "Dependency has no build configuration";

    case CTUFF_ERR_PLATFORM:
        return "Platform error";
    case CTUFF_ERR_PLATFORM_FILE:
        return "File operation failed";
    case CTUFF_ERR_PLATFORM_DIR:
        return "Directory operation failed";
    case CTUFF_ERR_PLATFORM_GLOB:
        return "Pattern matching failed";
    case CTUFF_ERR_PLATFORM_PROCESS:
        return "Process execution failed";

    case CTUFF_ERR_CLI:
        return "Command error";
    case CTUFF_ERR_CLI_NO_SOURCE:
        return "No source files found";
    case CTUFF_ERR_CLI_CC_UNSET:
        return "C compiler is not set";
    case CTUFF_ERR_CLI_ALREADY_EXISTS:
        return "Target already exists";
    case CTUFF_ERR_CLI_BUILD_FAILED:
        return "Build failed";
    }

    if (err >= CTUFF_ERR_CONFIG && err < CTUFF_ERR_DEP)
        return ctuff_err_msg(CTUFF_ERR_CONFIG);
    if (err >= CTUFF_ERR_DEP && err < CTUFF_ERR_PLATFORM)
        return ctuff_err_msg(CTUFF_ERR_DEP);
    if (err >= CTUFF_ERR_PLATFORM && err < CTUFF_ERR_CLI)
        return ctuff_err_msg(CTUFF_ERR_PLATFORM);
    if (err >= CTUFF_ERR_CLI)
        return ctuff_err_msg(CTUFF_ERR_CLI);
    return "Unknown error";
}

CtuffErr ctuff_err_set(CtuffErr err) {
    g_last_err = err;
    last_msg_buf[0] = '\0';
    return err;
}

CtuffErr ctuff_err_fmt(CtuffErr err, const char *fmt, ...) {
    va_list args;

    g_last_err = err;
    if (!fmt) {
        last_msg_buf[0] = '\0';
        return err;
    }

    va_start(args, fmt);
    vsnprintf(last_msg_buf, sizeof(last_msg_buf), fmt, args);
    va_end(args);
    return err;
}

const char *ctuff_last_msg(void) {
    if (last_msg_buf[0])
        return last_msg_buf;
    return ctuff_err_msg(g_last_err);
}

enum {
    CTUFF_ERR_SEGMENT_SIZE = 100
};

_Static_assert(CTUFF_ERR_CLI_BUILD_FAILED <
                   CTUFF_ERR_CLI + CTUFF_ERR_SEGMENT_SIZE,
               "last error segment overflowed");

int ctuff_exit_code(CtuffErr err) {
    if (err == CTUFF_OK)
        return CTUFF_EXIT_OK;
    if (err < CTUFF_OK)
        return CTUFF_EXIT_UNKNOWN;
    if (err < CTUFF_ERR_CONFIG)
        return CTUFF_EXIT_GENERAL;
    if (err < CTUFF_ERR_DEP)
        return CTUFF_EXIT_CONFIG;
    if (err < CTUFF_ERR_PLATFORM)
        return CTUFF_EXIT_DEP;
    if (err < CTUFF_ERR_CLI)
        return CTUFF_EXIT_PLATFORM;
    if (err < CTUFF_ERR_CLI + CTUFF_ERR_SEGMENT_SIZE)
        return CTUFF_EXIT_CLI;
    return CTUFF_EXIT_UNKNOWN;
}
