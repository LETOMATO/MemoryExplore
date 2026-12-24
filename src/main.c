#include "memory_explore/internal/experiments.h"
#include "memory_explore/system_info.h"
#include <stdio.h>
#include <string.h>

typedef int (*command_fn)(int, char **);

typedef struct
{
    const char *name;
    const char *description;
    command_fn run;
} command;

static int run_system_info(int argc, char **argv)
{
    if (argc == 2 && (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0))
    {
        puts("Usage: memory-explore system-info");
        return 0;
    }
    if (argc != 1)
    {
        fprintf(stderr, "Usage: memory-explore system-info\n");
        return 2;
    }
    print_system_info();
    return 0;
}

static const command commands[] = {
    {"system-info", "Show system and cache information", run_system_info},
    {"stride", "Scan memory access strides", run_stride},
    {"matrix", "Compare row-major and column-major traversal", run_matrix},
    {"pointer-chase", "Measure dependent-load latency by working set", run_pointer_chase},
    {"bandwidth", "Measure sequential read and write bandwidth", run_bandwidth},
};

static void print_help(void)
{
    puts("Usage: memory-explore <command> [options]\nCommands:");
    for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); ++i)
        printf("  %-16s %s\n", commands[i].name, commands[i].description);
    puts("\nRun 'memory-explore <command> --help' for command options.");
}

int main(int argc, char **argv)
{
    if (argc < 2 || strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0 ||
        strcmp(argv[1], "list") == 0)
    {
        if (argc > 2)
        {
            fprintf(stderr, "Usage: memory-explore [--help|list]\n");
            return 2;
        }
        print_help();
        return 0;
    }

    for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); ++i)
    {
        if (strcmp(argv[1], commands[i].name) == 0)
            return commands[i].run(argc - 1, argv + 1);
    }

    fprintf(stderr, "Unknown command: %s (use --help)\n", argv[1]);
    return 2;
}
