#include "memory_explore/internal/experiments.h"
#include "memory_explore/cli.h"
#include "memory_explore/internal/csv_output.h"
#include "memory_explore/internal/timer.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static volatile uint64_t result_sink;
int run_bandwidth(int argc, char **argv)
{
    size_t bytes = 32u * 1024u * 1024u;
    size_t read_reps = 8, write_reps = 4;
    size_t warmup = 1;
    const cli_option options[] = {
        {"--bytes", "SIZE", "Buffer size (default: 32M)", CLI_OPTION_SIZE, &bytes},
        {"--read-reps", "N", "Sequential read passes (default: 8)", CLI_OPTION_SIZE, &read_reps},
        {"--write-reps", "N", "Sequential write passes (default: 4)", CLI_OPTION_SIZE, &write_reps},
        {"--warmup", "N", "Warm-up passes before each measurement (default: 1; 0 disables)", CLI_OPTION_SIZE_ALLOW_ZERO, &warmup},
    };
    int parse_result = cli_parse_options(argc, argv, options,
                                         sizeof(options) / sizeof(options[0]),
                                         "Usage: memory-explore bandwidth [OPTIONS]");
    if (parse_result != CLI_PARSE_OK)
        return parse_result == CLI_PARSE_HELP ? 0 : 2;
    if (bytes < sizeof(uint64_t) || bytes % sizeof(uint64_t) != 0)
    {
        fprintf(stderr, "bandwidth: buffer size must be a positive multiple of 8 bytes\n");
        return 2;
    }

    const size_t n = bytes / sizeof(uint64_t);
    uint64_t *data = (uint64_t *)malloc(n * sizeof(*data)), sum = 0;
    if (!data)
    {
        perror("malloc");
        return 1;
    }
    for (size_t i = 0; i < n; ++i)
        data[i] = 1;
    printf("%-*s,%-*s\n", MEMORY_EXPLORE_CSV_COLUMN_WIDTH, "operation",
           MEMORY_EXPLORE_CSV_COLUMN_WIDTH, "GB_per_s");

    uint64_t warmup_sum = 0;
    for (size_t r = 0; r < warmup; ++r)
        for (size_t i = 0; i < n; ++i)
            warmup_sum += data[i];
    result_sink = warmup_sum;

    double start = memory_explore_now_seconds();
    for (size_t r = 0; r < read_reps; ++r)
        for (size_t i = 0; i < n; ++i)
            sum += data[i];
    double seconds = memory_explore_now_seconds() - start;
    if (seconds <= 0.0)
    {
        fprintf(stderr, "bandwidth: read measurement is below timer resolution; increase --bytes or --read-reps\n");
        free(data);
        return 1;
    }
    result_sink = sum;
    printf("%-*s,%-*.3f\n", MEMORY_EXPLORE_CSV_COLUMN_WIDTH, "sequential_read",
           MEMORY_EXPLORE_CSV_COLUMN_WIDTH,
           (double)n * sizeof(*data) * (double)read_reps / seconds / 1e9);

    for (size_t r = 0; r < warmup; ++r)
        for (size_t i = 0; i < n; ++i)
            data[i] += 1;

    start = memory_explore_now_seconds();
    for (size_t r = 0; r < write_reps; ++r)
        for (size_t i = 0; i < n; ++i)
            data[i] += 1;
    seconds = memory_explore_now_seconds() - start;
    if (seconds <= 0.0)
    {
        fprintf(stderr, "bandwidth: write measurement is below timer resolution; increase --bytes or --write-reps\n");
        free(data);
        return 1;
    }
    printf("%-*s,%-*.3f\n", MEMORY_EXPLORE_CSV_COLUMN_WIDTH, "sequential_write",
           MEMORY_EXPLORE_CSV_COLUMN_WIDTH,
           (double)n * sizeof(*data) * (double)write_reps / seconds / 1e9);
    uint64_t write_sum = 0;
    for (size_t i = 0; i < n; ++i)
        write_sum += data[i];
    result_sink = write_sum;
    free(data);
    return 0;
}
