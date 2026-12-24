#include "memory_explore/internal/experiments.h"
#include "memory_explore/cli.h"
#include "memory_explore/internal/csv_output.h"
#include "memory_explore/internal/timer.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static volatile uint64_t result_sink;
int run_matrix(int argc, char **argv)
{
    size_t n = 2048, reps = 1, warmup = 1;
    const cli_option options[] = {
        {"--size", "N", "Number of rows and columns (default: 2048)", CLI_OPTION_SIZE, &n},
        {"--reps", "N", "Passes per traversal order (default: 1)", CLI_OPTION_SIZE, &reps},
        {"--warmup", "N", "Warm-up passes per traversal order (default: 1; 0 disables)", CLI_OPTION_SIZE_ALLOW_ZERO, &warmup},
    };
    int parse_result = cli_parse_options(argc, argv, options,
                                         sizeof(options) / sizeof(options[0]),
                                         "Usage: memory-explore matrix [OPTIONS]");
    if (parse_result != CLI_PARSE_OK)
        return parse_result == CLI_PARSE_HELP ? 0 : 2;
    if (n > SIZE_MAX / n || n * n > SIZE_MAX / sizeof(uint64_t))
    {
        fprintf(stderr, "matrix: requested size is too large\n");
        return 2;
    }
    size_t count = n * n;
    uint64_t *a = (uint64_t *)malloc(count * sizeof(*a));
    if (!a)
    {
        perror("malloc");
        return 1;
    }
    for (size_t i = 0; i < count; ++i)
        a[i] = 1;
    printf("%-*s,%-*s,%-*s\n",
           MEMORY_EXPLORE_CSV_COLUMN_WIDTH, "order",
           MEMORY_EXPLORE_CSV_COLUMN_WIDTH, "seconds_per_rep",
           MEMORY_EXPLORE_CSV_COLUMN_WIDTH, "GB_per_s");
    for (int column = 0; column <= 1; ++column)
    {
        uint64_t warmup_sum = 0;
        for (size_t rep = 0; rep < warmup; ++rep)
        {
            if (!column)
                for (size_t r = 0; r < n; ++r)
                    for (size_t c = 0; c < n; ++c)
                        warmup_sum += a[r * n + c];
            else
                for (size_t c = 0; c < n; ++c)
                    for (size_t r = 0; r < n; ++r)
                        warmup_sum += a[r * n + c];
        }
        result_sink = warmup_sum;

        uint64_t sum = 0;
        double start = memory_explore_now_seconds(), seconds;
        for (size_t rep = 0; rep < reps; ++rep)
        {
            if (!column)
                for (size_t r = 0; r < n; ++r)
                    for (size_t c = 0; c < n; ++c)
                        sum += a[r * n + c];
            else
                for (size_t c = 0; c < n; ++c)
                    for (size_t r = 0; r < n; ++r)
                        sum += a[r * n + c];
        }
        seconds = memory_explore_now_seconds() - start;
        if (seconds <= 0.0)
        {
            fprintf(stderr, "matrix: measurement is below timer resolution; increase --size or --reps\n");
            free(a);
            return 1;
        }
        result_sink = sum;
        printf("%-*s,%-*.6f,%-*.3f\n",
               MEMORY_EXPLORE_CSV_COLUMN_WIDTH, column ? "column" : "row",
               MEMORY_EXPLORE_CSV_COLUMN_WIDTH, seconds / (double)reps,
               MEMORY_EXPLORE_CSV_COLUMN_WIDTH,
               (double)count * sizeof(*a) / (seconds / (double)reps) / 1e9);
    }
    free(a);
    return 0;
}
