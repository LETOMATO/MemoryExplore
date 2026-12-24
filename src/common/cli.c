#include "memory_explore/cli.h"
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int suffix_equals(const char *suffix, const char *expected)
{
    while (*suffix && *expected)
    {
        char a = *suffix++, b = *expected++;
        if (a >= 'a' && a <= 'z')
            a = (char)(a - 'a' + 'A');
        if (b >= 'a' && b <= 'z')
            b = (char)(b - 'a' + 'A');
        if (a != b)
            return 0;
    }
    return *suffix == '\0' && *expected == '\0';
}

static int parse_size(const char *text, size_t *result, int allow_zero)
{
    char *end;
    unsigned long long value, multiplier = 1;
    const char *suffix;

    if (!text[0] || text[0] == '-' || text[0] == '+')
        return 0;
    errno = 0;
    value = strtoull(text, &end, 10);
    if (errno == ERANGE || end == text)
        return 0;

    suffix = end;
    if (*suffix)
    {
        if (suffix_equals(suffix, "K") || suffix_equals(suffix, "KB") || suffix_equals(suffix, "KIB"))
            multiplier = 1024ULL;
        else if (suffix_equals(suffix, "M") || suffix_equals(suffix, "MB") || suffix_equals(suffix, "MIB"))
            multiplier = 1024ULL * 1024ULL;
        else if (suffix_equals(suffix, "G") || suffix_equals(suffix, "GB") || suffix_equals(suffix, "GIB"))
            multiplier = 1024ULL * 1024ULL * 1024ULL;
        else if (!suffix_equals(suffix, "B"))
            return 0;
    }
    if ((!allow_zero && value == 0) || value > (unsigned long long)SIZE_MAX / multiplier)
        return 0;
    *result = (size_t)(value * multiplier);
    return 1;
}

static int parse_uint32(const char *text, uint32_t *result)
{
    char *end;
    unsigned long long value;

    if (!text[0] || text[0] == '-' || text[0] == '+')
        return 0;
    errno = 0;
    value = strtoull(text, &end, 10);
    if (errno == ERANGE || end == text || *end || value == 0 || value > UINT32_MAX)
        return 0;
    *result = (uint32_t)value;
    return 1;
}

static void print_help(const cli_option *options, size_t option_count, const char *usage)
{
    printf("%s\nOptions:\n", usage);
    for (size_t i = 0; i < option_count; ++i)
        printf("  %-18s %-8s %s\n", options[i].name, options[i].metavar, options[i].description);
    puts("  -h, --help                  Show this help");
}

int cli_parse_options(int argc, char **argv, const cli_option *options,
                      size_t option_count, const char *usage)
{
    for (int i = 1; i < argc; ++i)
    {
        const char *argument = argv[i];
        const char *equals = strchr(argument, '=');
        size_t name_length = equals ? (size_t)(equals - argument) : strlen(argument);
        size_t option_index;

        if (strcmp(argument, "-h") == 0 || strcmp(argument, "--help") == 0)
        {
            print_help(options, option_count, usage);
            return CLI_PARSE_HELP;
        }

        for (option_index = 0; option_index < option_count; ++option_index)
        {
            if (strlen(options[option_index].name) == name_length &&
                strncmp(argument, options[option_index].name, name_length) == 0)
                break;
        }
        if (option_index == option_count)
        {
            fprintf(stderr, "Unknown option: %s\n", argument);
            return CLI_PARSE_ERROR;
        }

        const char *value;
        if (equals)
        {
            value = equals + 1;
            if (!*value)
            {
                fprintf(stderr, "Missing value for %s\n", options[option_index].name);
                return CLI_PARSE_ERROR;
            }
        }
        else if (i + 1 < argc)
            value = argv[++i];
        else
        {
            fprintf(stderr, "Missing value for %s\n", options[option_index].name);
            return CLI_PARSE_ERROR;
        }

        int valid;
        if (options[option_index].type == CLI_OPTION_SIZE ||
            options[option_index].type == CLI_OPTION_SIZE_ALLOW_ZERO)
            valid = parse_size(value, (size_t *)options[option_index].value,
                               options[option_index].type == CLI_OPTION_SIZE_ALLOW_ZERO);
        else
            valid = parse_uint32(value, (uint32_t *)options[option_index].value);
        if (!valid)
        {
            fprintf(stderr, "Invalid value for %s: %s\n", options[option_index].name, value);
            return CLI_PARSE_ERROR;
        }
    }
    return CLI_PARSE_OK;
}
