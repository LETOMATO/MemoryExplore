#ifndef MEMORY_EXPLORE_CLI_H
#define MEMORY_EXPLORE_CLI_H

#include <stddef.h>
#include <stdint.h>

typedef enum
{
    CLI_OPTION_SIZE,
    CLI_OPTION_SIZE_ALLOW_ZERO,
    CLI_OPTION_UINT32
} cli_option_type;

typedef struct
{
    const char *name;
    const char *metavar;
    const char *description;
    cli_option_type type;
    void *value;
} cli_option;

enum
{
    CLI_PARSE_OK,
    CLI_PARSE_HELP,
    CLI_PARSE_ERROR
};

int cli_parse_options(int argc, char **argv, const cli_option *options,
                      size_t option_count, const char *usage);

#endif
