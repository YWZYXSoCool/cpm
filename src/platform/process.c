#define _CRT_SECURE_NO_WARNINGS

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#    include <windows.h>
#    undef ERROR
#else
#    include <errno.h>
#    include <sys/wait.h>
#    include <unistd.h>
#endif

#include "error.h"
#include "log.h"
#include "platform/process.h"

typedef struct {
    char *data;
    size_t len;
    size_t cap;
} StringBuilder;

static CtuffErr sb_reserve(StringBuilder *sb, size_t extra) {
    size_t needed = sb->len + extra + 1;
    if (needed <= sb->cap)
        return CTUFF_OK;

    size_t cap = sb->cap ? sb->cap : 64;
    while (cap < needed)
        cap *= 2;

    char *data = realloc(sb->data, cap);
    if (!data)
        return ctuff_err_set(CTUFF_ERR_NOMEM);

    sb->data = data;
    sb->cap = cap;
    return CTUFF_OK;
}

static CtuffErr sb_put(StringBuilder *sb, const char *s, size_t n) {
    if (sb_reserve(sb, n) != 0)
        return g_last_err;
    memcpy(sb->data + sb->len, s, n);
    sb->len += n;
    sb->data[sb->len] = '\0';
    return CTUFF_OK;
}

static CtuffErr sb_put_char(StringBuilder *sb, char c) {
    return sb_put(sb, &c, 1);
}

static int needs_quoting(const char *arg) {
    if (!*arg)
        return 1;
    for (const char *p = arg; *p; p++) {
        char c = *p;
        if (c == ' ' || c == '\t')
            return 1;
#ifndef _WIN32
        if (strchr("\"'$`&|;<>(){}*?[]#~!\\", c))
            return 1;
#endif
    }
    return 0;
}

#ifdef _WIN32
static CtuffErr append_arg(StringBuilder *sb, const char *arg) {
    if (!needs_quoting(arg))
        return sb_put(sb, arg, strlen(arg));

    if (sb_put_char(sb, '"') != 0)
        return g_last_err;

    size_t backslashes = 0;
    for (const char *p = arg;; p++) {
        if (*p == '\\') {
            backslashes++;
            continue;
        }

        if (*p == '"') {
            for (size_t i = 0; i < backslashes * 2 + 1; i++)
                if (sb_put_char(sb, '\\') != 0)
                    return g_last_err;
            if (sb_put_char(sb, '"') != 0)
                return g_last_err;
        } else {
            for (size_t i = 0; i < backslashes; i++)
                if (sb_put_char(sb, '\\') != 0)
                    return g_last_err;
            if (*p == '\0')
                break;
            if (sb_put_char(sb, *p) != 0)
                return g_last_err;
        }
        backslashes = 0;
    }

    for (size_t i = 0; i < backslashes * 2; i++)
        if (sb_put_char(sb, '\\') != 0)
            return g_last_err;

    return sb_put_char(sb, '"');
}
#else
static CtuffErr append_arg(StringBuilder *sb, const char *arg) {
    if (!needs_quoting(arg))
        return sb_put(sb, arg, strlen(arg));

    if (sb_put_char(sb, '\'') != 0)
        return g_last_err;
    for (const char *p = arg; *p; p++) {
        if (*p == '\'') {
            if (sb_put(sb, "'\\''", 4) != 0)
                return g_last_err;
        } else if (sb_put_char(sb, *p) != 0) {
            return g_last_err;
        }
    }
    return sb_put_char(sb, '\'');
}
#endif

static CtuffErr build_command_line(const char *const argv[],
                                   StringBuilder *sb) {
    for (int i = 0; argv[i]; i++) {
        if (i > 0 && sb_put_char(sb, ' ') != 0)
            return g_last_err;
        if (append_arg(sb, argv[i]) != 0)
            return g_last_err;
    }
    return CTUFF_OK;
}

#ifdef _WIN32
static int spawn(const char *const argv[], const char *command_line) {
    STARTUPINFOA startup_info;
    PROCESS_INFORMATION process_info;

    ZeroMemory(&startup_info, sizeof(startup_info));
    startup_info.cb = sizeof(startup_info);
    startup_info.dwFlags = STARTF_USESTDHANDLES;
    startup_info.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    startup_info.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    startup_info.hStdError = GetStdHandle(STD_ERROR_HANDLE);

    if (!CreateProcessA(NULL, (LPSTR)command_line, NULL, NULL, TRUE, 0, NULL,
                        NULL, &startup_info, &process_info)) {
        return ctuff_err_fmt(CTUFF_ERR_PLATFORM_PROCESS, "Cannot run '%s': %lu",
                             argv[0], GetLastError());
    }

    WaitForSingleObject(process_info.hProcess, INFINITE);

    DWORD exit_code = 1;
    GetExitCodeProcess(process_info.hProcess, &exit_code);
    CloseHandle(process_info.hProcess);
    CloseHandle(process_info.hThread);

    return (int)exit_code;
}
#else
static int spawn(const char *const argv[]) {
    pid_t pid = fork();
    if (pid < 0) {
        return ctuff_err_fmt(CTUFF_ERR_PLATFORM_PROCESS, "fork failed: %s",
                             strerror(errno));
    }

    if (pid == 0) {
        execvp(argv[0], (char *const *)argv);
        error("Cannot run '%s': %s\n", argv[0], strerror(errno));
        _exit(127);
    }

    int status;
    if (waitpid(pid, &status, 0) < 0) {
        return ctuff_err_fmt(CTUFF_ERR_PLATFORM_PROCESS, "waitpid failed: %s",
                             strerror(errno));
    }

    if (WIFEXITED(status))
        return WEXITSTATUS(status);
    if (WIFSIGNALED(status))
        return 128 + WTERMSIG(status);
    return CTUFF_ERR_PLATFORM_PROCESS;
}
#endif

int run_command(const char *const argv[]) {
    if (!argv || !argv[0])
        return ctuff_err_set(CTUFF_ERR_INVALID_ARG);

    StringBuilder sb = {0};
    if (build_command_line(argv, &sb) != 0) {
        free(sb.data);
        return g_last_err;
    }

    debug("Executing: %s\n", sb.data);

#ifdef _WIN32
    int result = spawn(argv, sb.data);
#else
    int result = spawn(argv);
#endif

    free(sb.data);
    return result;
}
