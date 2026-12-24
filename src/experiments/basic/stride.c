#include "memory_explore/internal/experiments.h"
#include "memory_explore/cli.h"
#include "memory_explore/internal/csv_output.h"
#include "memory_explore/internal/timer.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static volatile uint64_t result_sink;
int run_stride(int argc, char **argv)
{
    size_t bytes = 64u * 1024u * 1024u;
    size_t min_stride = sizeof(uint64_t);
    size_t max_stride = 1024u * 1024u;
    size_t reps = 4;
    size_t warmup = 1;
    const cli_option options[] = {
        {"--bytes", "SIZE", "Working set size (default: 64M)", CLI_OPTION_SIZE, &bytes},
        {"--min-stride", "SIZE", "Smallest stride (default: 8)", CLI_OPTION_SIZE, &min_stride},
        {"--max-stride", "SIZE", "Largest stride (default: 1M)", CLI_OPTION_SIZE, &max_stride},
        {"--reps", "N", "Passes per stride (default: 4)", CLI_OPTION_SIZE, &reps},
        {"--warmup", "N", "Warm-up passes per stride before measurement (default: 1; 0 disables)", CLI_OPTION_SIZE_ALLOW_ZERO, &warmup},
    };
    int parse_result = cli_parse_options(argc, argv, options,
                                         sizeof(options) / sizeof(options[0]),
                                         "Usage: memory-explore stride [OPTIONS]");
    if (parse_result != CLI_PARSE_OK)
        return parse_result == CLI_PARSE_HELP ? 0 : 2;
    if (bytes < sizeof(uint64_t) || bytes % sizeof(uint64_t) != 0 ||
        min_stride < sizeof(uint64_t) || min_stride % sizeof(uint64_t) != 0 ||
        max_stride < min_stride || max_stride % sizeof(uint64_t) != 0)
    {
        fprintf(stderr, "stride: sizes and strides must be 8-byte aligned, and max-stride must be >= min-stride\n");
        return 2;
    }

    size_t count = bytes / sizeof(uint64_t);
    uint64_t *data = (uint64_t *)malloc(bytes);
    if (!data)
    {
        perror("malloc");
        return 1;
    }
    for (size_t i = 0; i < count; ++i)
        data[i] = 1;
    printf("%-*s,%-*s\n", MEMORY_EXPLORE_CSV_COLUMN_WIDTH, "stride_bytes",
           MEMORY_EXPLORE_CSV_COLUMN_WIDTH, "ns_per_load");
    for (size_t stride = min_stride; stride <= max_stride;)
    {
        size_t step = stride / sizeof(uint64_t);
        size_t loads_per_rep = count / step + (count % step != 0);
        uint64_t sum = 0;
        uint64_t warmup_sum = 0;
        for (size_t rep = 0; rep < warmup; ++rep)
            for (size_t i = 0; i < count; i += step)
                warmup_sum += data[i];
        result_sink = warmup_sum;

        double start = memory_explore_now_seconds();
        for (size_t rep = 0; rep < reps; ++rep)
            for (size_t i = 0; i < count; i += step)
                sum += data[i];
        result_sink = sum;
        double elapsed = memory_explore_now_seconds() - start;
        if (elapsed <= 0.0)
        {
            fprintf(stderr, "stride: measurement is below timer resolution; increase --bytes or --reps\n");
            free(data);
            return 1;
        }
        printf("%-*zu,%-*.3f\n", MEMORY_EXPLORE_CSV_COLUMN_WIDTH, stride,
               MEMORY_EXPLORE_CSV_COLUMN_WIDTH,
               elapsed * 1e9 / ((double)reps * loads_per_rep));
        if (stride > max_stride / 2)
            break;
        stride *= 2;
    }
    free(data);
    return 0;
}
