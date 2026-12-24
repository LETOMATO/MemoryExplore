#include "memory_explore/internal/system_info_platform.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdint.h>
#include <sys/types.h>
#include <sys/sysctl.h>

typedef struct
{
    const char *key;
    const char *label;
} macos_sysctl_field;

static const macos_sysctl_field system_fields[] = {
    {"hw.nperflevels", "CPU performance levels"},
    {"hw.logicalcpu", "Logical CPUs"},
    {"hw.physicalcpu", "Physical CPUs"},
    {"hw.cachelinesize", "Cache line (bytes)"},
    {"hw.l1dcachesize", "Generic L1D (bytes)"},
    {"hw.l1icachesize", "Generic L1I (bytes)"},
    {"hw.l2cachesize", "Generic L2 (bytes)"},
    {"hw.l3cachesize", "Generic L3 (bytes)"},
    {"hw.pagesize", "Page size (bytes)"},
    {"hw.memsize", "Memory (bytes)"},
};

static const macos_sysctl_field performance_level_fields[] = {
    {"logicalcpu", "Logical CPUs"},
    {"physicalcpu", "Physical CPUs"},
    {"l1dcachesize", "L1 data cache (bytes)"},
    {"l1icachesize", "L1 instruction cache (bytes)"},
    {"l2cachesize", "L2 cache (bytes)"},
    {"l3cachesize", "L3 cache (bytes)"},
    {"cpusperl2", "CPUs sharing L2"},
    {"cpusperl3", "CPUs sharing L3"},
};

static int read_sysctl_u64(const char *key, uint64_t *value)
{
    size_t length = sizeof(*value);
    *value = 0;
    return sysctlbyname(key, value, &length, NULL, 0) == 0 && length > 0;
}

static void print_sysctl_value(const char *label, const char *key)
{
    uint64_t value;
    if (read_sysctl_u64(key, &value))
    {
        printf("%-24s %" PRIu64 "\n", label, value);
    }
    else
    {
        printf("%-24s unavailable\n", label);
    }
}

static int print_macos_performance_level(unsigned level)
{
    char key[80];
    uint64_t logical_cpus;
    (void)snprintf(key, sizeof(key), "hw.perflevel%u.logicalcpu", level);
    if (!read_sysctl_u64(key, &logical_cpus))
    {
        return 0;
    }

    printf("\nPerformance level %u\n", level);
    (void)snprintf(key, sizeof(key), "hw.perflevel%u.name", level);
    char name[64];
    size_t name_length = sizeof(name);
    if (sysctlbyname(key, name, &name_length, NULL, 0) == 0 && name_length > 0)
    {
        name[sizeof(name) - 1] = '\0';
        printf("%-24s %s\n", "Core type", name);
    }

    size_t field_count = sizeof(performance_level_fields) / sizeof(performance_level_fields[0]);
    for (size_t i = 0; i < field_count; ++i)
    {
        (void)snprintf(key, sizeof(key), "hw.perflevel%u.%s", level,
                       performance_level_fields[i].key);
        print_sysctl_value(performance_level_fields[i].label, key);
    }
    return 1;
}

void print_macos_system_info(void)
{
    size_t field_count = sizeof(system_fields) / sizeof(system_fields[0]);
    for (size_t i = 0; i < field_count; ++i)
    {
        print_sysctl_value(system_fields[i].label, system_fields[i].key);
    }

    for (unsigned level = 0; level < 16; ++level)
    {
        if (!print_macos_performance_level(level))
        {
            break;
        }
    }
    puts("\nGeneric hw.l1*/l2*/l3* cache sizes describe the least performant core level.");
}
