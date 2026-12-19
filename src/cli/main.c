#define _CRT_SECURE_NO_WARNINGS

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "argparse.h"
#include "cli/command.h"
#include "error.h"
#include "log.h"
#include "platform/fs.h"
#include "str.h"

static int show_help = 0;
static int show_version = 0;

static struct argparse_option global_options[] = {
    OPT_BOOLEAN('h', "help", &show_help, "show this help message and exit",
                NULL, 0, 0),
    OPT_BOOLEAN('v', "version", &show_version, "show version and exit", NULL, 0,
                0),
    OPT_BOOLEAN('V', "verbose", &global.verbose,
                "print executed commands and extra details", NULL, 0, 0),
    OPT_STRING(0, "cc", &global.cc, "C compiler", NULL, 0, 0),
    OPT_END(),
};

static const char *const global_usage_lines[] = {
    CTUFF_NAME " [global options] <command> [command options] [args...]",
    NULL,
};

static size_t options_width(const struct argparse_option *options) {
    size_t width = 0;

    for (const struct argparse_option *o = options; o->type != ARGPARSE_OPT_END;
         o++) {
        if (o->type == ARGPARSE_OPT_GROUP)
            continue;

        size_t len = 0;
        if (o->short_name)
            len += 2;
        if (o->short_name && o->long_name)
            len += 2;
        if (o->long_name)
            len += strlen(o->long_name) + 2;
        if (o->type == ARGPARSE_OPT_INTEGER)
            len += sizeof("=<int>") - 1;
        if (o->type == ARGPARSE_OPT_FLOAT)
            len += sizeof("=<flt>") - 1;
        else if (o->type == ARGPARSE_OPT_STRING)
            len += sizeof("=<str>") - 1;

        len = (len + 3) & ~(size_t)3;
        if (width < len)
            width = len;
    }

    return width + 4;
}

static char *help_description = NULL;

static void build_help_description(void) {
    size_t width = options_width(global_options);
    char *text = str_dup("\nCommands:");
    if (!text)
        return;

    for (int i = 0; i < command_count; i++) {
        size_t column = 4 + strlen(commands[i].name);
        size_t spaces = (column < width ? width - column : 0) + 2;
        char *next = str_format("%s\n    %s%*s%s", text, commands[i].name,
                                (int)spaces, "", commands[i].brief);
        free(text);
        if (!next)
            return;
        text = next;
    }

    char *next = str_format("%s\n\nGlobal options:", text);
    free(text);
    help_description = next;
}

/**
 * To tell the user how to use the program.
 * Very useful if you're new (Maybe)
 */
static void print_usage(void) {
    build_help_description();

    struct argparse ap;
    argparse_init(&ap, global_options, global_usage_lines, 0);
    argparse_describe(&ap, help_description, NULL);
    argparse_usage(&ap);
    free(help_description);
    help_description = NULL;
}

/**
 * The entry of the program. (Obviously)
 */
int main(int argc, const char **argv) {
    if (argc < 2) {
        print_usage();
        return 0;
    }

    global.cwd = get_cwd();
    if (!global.cwd) {
        error("%s\n", ctuff_last_msg());
        return ctuff_exit_code(g_last_err);
    }

    argc =
        parse_options(global_options, ARGPARSE_STOP_AT_NON_OPTION, argc, argv);

    g_log_verbose = global.verbose;

    if (show_help) {
        print_usage();
        return 0;
    }

    if (show_version) {
        printf(CTUFF_NAME " v" CTUFF_VERSION "\n");
        return 0;
    }

    if (argc <= 0) {
        print_usage();
        return 0;
    }

    const char *cmd_str = argv[0];

    for (int i = 0; i < command_count; i++) {
        Command cmd = commands[i];
        if (!streq(cmd_str, cmd.name))
            continue;

        CtuffErr result = cmd.handler(argc, argv);
        if (result != CTUFF_OK && g_last_err != CTUFF_OK)
            error("%s\n", ctuff_last_msg());
        return ctuff_exit_code(result);
    }

    ctuff_err_fmt(CTUFF_ERR_INVALID_ARG, "Unknown command: %s", cmd_str);
    error("%s\n", ctuff_last_msg());

    return ctuff_exit_code(g_last_err);
}
