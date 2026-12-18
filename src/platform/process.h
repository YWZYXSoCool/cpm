#ifndef CTUFF_PROCESS_H
#define CTUFF_PROCESS_H

#define RUN_CMD(...) run_command((const char *[]){__VA_ARGS__, NULL})

int run_command(const char *const argv[]);

#endif
