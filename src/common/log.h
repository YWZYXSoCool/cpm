#ifndef CTUFF_LOG_H
#define CTUFF_LOG_H

#include <stdio.h>

extern int g_log_verbose;

#define info(...) fprintf(stdout, "[Info] " __VA_ARGS__)
#define warn(...) fprintf(stderr, "[Warn] " __VA_ARGS__)
#define error(...) fprintf(stderr, "[Error] " __VA_ARGS__)
#define debug(...)                                                             \
    do {                                                                       \
        if (g_log_verbose)                                                     \
            fprintf(stderr, "[Debug] " __VA_ARGS__);                           \
    } while (0)

#endif
