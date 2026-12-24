#include "memory_explore/internal/timer.h"
#include <time.h>

double memory_explore_now_seconds(void)
{
    struct timespec timestamp;
    clock_gettime(CLOCK_MONOTONIC, &timestamp);
    return (double)timestamp.tv_sec + (double)timestamp.tv_nsec / 1e9;
}
