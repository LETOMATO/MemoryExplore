#define _GNU_SOURCE

#include "memory_explore/internal/experiments.h"
#include "memory_explore/cli.h"
#include "memory_explore/internal/csv_output.h"
#include "memory_explore/internal/timer.h"
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__linux__)
#include <sys/random.h>
#elif !defined(__APPLE__)
#error "Pointer-chase random source supports only Linux and macOS"
#endif

static volatile uint32_t result_sink;

#if !defined(__APPLE__)
typedef struct
{
    unsigned char bytes[4096];
    size_t offset;
} random_source;

static int fill_random(void *buffer, size_t length)
{
#if defined(__linux__)
    unsigned char *cursor = buffer;
    while (length > 0)
    {
        ssize_t amount = getrandom(cursor, length, 0);
        if (amount < 0 && errno == EINTR)
            continue;
        if (amount <= 0)
        {
            if (amount == 0)
                errno = EIO;
            return 0;
        }
        cursor += amount;
        length -= (size_t)amount;
    }
    return 1;
#endif
}

static int random_u64(random_source *source, uint64_t *value)
{
    if (source->offset > sizeof(source->bytes) - sizeof(*value))
    {
        if (!fill_random(source->bytes, sizeof(source->bytes)))
            return 0;
        source->offset = 0;
    }
    memcpy(value, source->bytes + source->offset, sizeof(*value));
    source->offset += sizeof(*value);
    return 1;
}

static int rand_below(random_source *source, uint64_t n, uint64_t *result)
{
    if (n == 0)
    {
        errno = EINVAL;
        return 0;
    }

    uint64_t threshold = (UINT64_C(0) - n) % n;
    uint64_t value;
    do
    {
        if (!random_u64(source, &value))
            return 0;
    } while (value < threshold);

    *result = value % n;
    return 1;
}
#endif

static int sattolo_cycle(uint32_t *next, size_t n)
{
#if !defined(__APPLE__)
    random_source source = {0};
    source.offset = sizeof(source.bytes);
#endif
    for (size_t i = 0; i < n; ++i)
        next[i] = (uint32_t)i;

    for (size_t i = n - 1; i > 0; --i)
    {
#if defined(__APPLE__)
        uint64_t random_index = arc4random_uniform((uint32_t)i);
#else
        uint64_t random_index;
        if (!rand_below(&source, (uint64_t)i, &random_index))
            return 0;
#endif
        uint32_t temporary = next[i];
        next[i] = next[(size_t)random_index];
        next[(size_t)random_index] = temporary;
    }
    return 1;
}

static int is_single_cycle(const uint32_t *next, size_t n)
{
    size_t count = 0;
    uint32_t position = 0;
    do
    {
        if ((size_t)position >= n || count >= n)
            return 0;
        position = next[position];
        ++count;
    } while (position != 0);
    return count == n;
}

static uint32_t chase(const uint32_t *next, size_t steps)
{
    uint32_t position = 0;
    for (size_t step = 0; step < steps; ++step)
        position = next[position];
    return position;
}

int run_pointer_chase(int argc, char **argv)
{
    size_t min_bytes = 256u * 1024u;
    size_t max_bytes = 64u * 1024u * 1024u;
    size_t min_steps = 4000000u;
    size_t warmup = 1;
    const cli_option options[] = {
        {"--min-bytes", "SIZE", "Smallest working set (default: 256K)", CLI_OPTION_SIZE, &min_bytes},
        {"--max-bytes", "SIZE", "Largest working set (default: 64M)", CLI_OPTION_SIZE, &max_bytes},
        {"--steps", "N", "Minimum loads per working set (default: 4000000)", CLI_OPTION_SIZE, &min_steps},
        {"--warmup", "N", "Unmeasured chase passes per working set (default: 1; 0 disables)", CLI_OPTION_SIZE_ALLOW_ZERO, &warmup},
    };
    int parse_result = cli_parse_options(argc, argv, options,
                                         sizeof(options) / sizeof(options[0]),
                                         "Usage: memory-explore pointer-chase [OPTIONS]");
    if (parse_result != CLI_PARSE_OK)
        return parse_result == CLI_PARSE_HELP ? 0 : 2;
    if (min_bytes > max_bytes || min_bytes % sizeof(uint32_t) != 0 ||
        max_bytes % sizeof(uint32_t) != 0 || max_bytes / sizeof(uint32_t) > UINT32_MAX)
    {
        fprintf(stderr, "pointer-chase: working-set sizes must be 4-byte aligned, min-bytes <= max-bytes, and contain at most UINT32_MAX elements\n");
        return 2;
    }

    printf("%-*s,%-*s\n", MEMORY_EXPLORE_CSV_COLUMN_WIDTH, "working_set_bytes",
           MEMORY_EXPLORE_CSV_COLUMN_WIDTH, "ns_per_load");
    for (size_t bytes = min_bytes; bytes <= max_bytes;)
    {
        size_t n = bytes / sizeof(uint32_t);
        size_t steps = n > min_steps ? n : min_steps;
        uint32_t *next = (uint32_t *)malloc(bytes);
        if (!next)
        {
            perror("malloc");
            return 1;
        }
        if (!sattolo_cycle(next, n))
        {
            perror("pointer-chase: obtaining random data");
            free(next);
            return 1;
        }
        if (!is_single_cycle(next, n))
        {
            fputs("pointer-chase: generated permutation is not a single cycle\n", stderr);
            free(next);
            return 1;
        }

        for (size_t pass = 0; pass < warmup; ++pass)
            result_sink = chase(next, steps);

        double start = memory_explore_now_seconds();
        result_sink = chase(next, steps);
        double elapsed = memory_explore_now_seconds() - start;
        if (elapsed <= 0.0)
        {
            fprintf(stderr, "pointer-chase: measurement is below timer resolution; increase --steps\n");
            free(next);
            return 1;
        }
        printf("%-*zu,%-*.3f\n", MEMORY_EXPLORE_CSV_COLUMN_WIDTH, bytes,
               MEMORY_EXPLORE_CSV_COLUMN_WIDTH, elapsed * 1e9 / (double)steps);
        free(next);
        if (bytes > max_bytes / 2)
            break;
        bytes *= 2;
    }
    return 0;
}
