#include "memory_explore/internal/system_info_platform.h"
#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <unistd.h>

typedef struct
{
    unsigned level;
    char type[16];
    uint64_t size_bytes;
    uint64_t line_size;
    uint64_t ways;
    char shared_cpus[256];
    int has_size;
    int has_line_size;
} linux_cache;

typedef struct
{
    uint64_t package;
    uint64_t core;
} linux_core;

static int read_sysfs_value(const char *path, char *value, size_t capacity)
{
    FILE *file = fopen(path, "r");
    if (!file)
    {
        return 0;
    }
    int ok = fgets(value, (int)capacity, file) != NULL;
    if (fclose(file) != 0)
    {
        ok = 0;
    }
    if (!ok)
    {
        return 0;
    }
    value[strcspn(value, "\r\n")] = '\0';
    return value[0] != '\0';
}

static int read_sysfs_u64(const char *path, uint64_t *value)
{
    char text[64], *end;
    if (!read_sysfs_value(path, text, sizeof(text)) || text[0] == '-')
    {
        return 0;
    }
    errno = 0;
    unsigned long long parsed = strtoull(text, &end, 10);
    if (errno == ERANGE || end == text || *end != '\0')
    {
        return 0;
    }
    *value = (uint64_t)parsed;
    return 1;
}

static int read_cache_size(const char *path, uint64_t *size)
{
    char text[64], *end;
    if (!read_sysfs_value(path, text, sizeof(text)) || text[0] == '-')
    {
        return 0;
    }
    errno = 0;
    unsigned long long value = strtoull(text, &end, 10);
    if (errno == ERANGE || end == text)
    {
        return 0;
    }

    uint64_t multiplier = 1;
    if (*end == 'K' && end[1] == '\0')
    {
        multiplier = 1024;
    }
    else if (*end == 'M' && end[1] == '\0')
    {
        multiplier = 1024 * 1024;
    }
    else if (*end != '\0')
    {
        return 0;
    }
    if (value > UINT64_MAX / multiplier)
    {
        return 0;
    }
    *size = (uint64_t)value * multiplier;
    return 1;
}

static int is_cpu_directory(const char *name)
{
    if (strncmp(name, "cpu", 3) != 0 || name[3] < '0' || name[3] > '9')
    {
        return 0;
    }
    for (const char *p = name + 3; *p; ++p)
    {
        if (*p < '0' || *p > '9')
        {
            return 0;
        }
    }
    return 1;
}

static int is_cache_index(const char *name)
{
    if (strncmp(name, "index", 5) != 0 || name[5] < '0' || name[5] > '9')
    {
        return 0;
    }
    for (const char *p = name + 5; *p; ++p)
    {
        if (*p < '0' || *p > '9')
        {
            return 0;
        }
    }
    return 1;
}

static int same_cache_group(const linux_cache *a, const linux_cache *b)
{
    return a->level == b->level && strcmp(a->type, b->type) == 0 &&
           strcmp(a->shared_cpus, b->shared_cpus) == 0;
}

static int read_linux_cache(const char *path, linux_cache *cache)
{
    char attribute[PATH_MAX];
    uint64_t level;

    if (snprintf(attribute, sizeof(attribute), "%s/level", path) >= (int)sizeof(attribute) ||
        !read_sysfs_u64(attribute, &level) || level > UINT_MAX)
    {
        return 0;
    }
    cache->level = (unsigned)level;

    if (snprintf(attribute, sizeof(attribute), "%s/type", path) >= (int)sizeof(attribute) ||
        !read_sysfs_value(attribute, cache->type, sizeof(cache->type)) ||
        snprintf(attribute, sizeof(attribute), "%s/shared_cpu_list", path) >= (int)sizeof(attribute) ||
        !read_sysfs_value(attribute, cache->shared_cpus, sizeof(cache->shared_cpus)))
    {
        return 0;
    }

    cache->size_bytes = 0;
    int attribute_length = snprintf(attribute, sizeof(attribute), "%s/size", path);
    cache->has_size = attribute_length >= 0 && (size_t)attribute_length < sizeof(attribute) &&
                      read_cache_size(attribute, &cache->size_bytes);

    cache->line_size = 0;
    attribute_length = snprintf(attribute, sizeof(attribute), "%s/coherency_line_size", path);
    cache->has_line_size = attribute_length >= 0 && (size_t)attribute_length < sizeof(attribute) &&
                           read_sysfs_u64(attribute, &cache->line_size) && cache->line_size > 0;

    if (snprintf(attribute, sizeof(attribute), "%s/ways_of_associativity", path) >= (int)sizeof(attribute) ||
        !read_sysfs_u64(attribute, &cache->ways))
    {
        cache->ways = 0;
    }
    return 1;
}

static int collect_linux_caches(linux_cache **caches, size_t *count)
{
    DIR *cpus = opendir("/sys/devices/system/cpu");
    if (!cpus)
    {
        return 0;
    }

    struct dirent *cpu_entry;
    while ((cpu_entry = readdir(cpus)) != NULL)
    {
        if (!is_cpu_directory(cpu_entry->d_name))
        {
            continue;
        }
        char cache_path[PATH_MAX];
        if (snprintf(cache_path, sizeof(cache_path), "/sys/devices/system/cpu/%s/cache",
                     cpu_entry->d_name) >= (int)sizeof(cache_path))
        {
            continue;
        }
        DIR *indices = opendir(cache_path);
        if (!indices)
        {
            continue;
        }

        struct dirent *index_entry;
        while ((index_entry = readdir(indices)) != NULL)
        {
            if (!is_cache_index(index_entry->d_name))
            {
                continue;
            }
            char index_path[PATH_MAX];
            linux_cache cache;
            if (snprintf(index_path, sizeof(index_path), "%s/%s", cache_path,
                         index_entry->d_name) >= (int)sizeof(index_path) ||
                !read_linux_cache(index_path, &cache))
            {
                continue;
            }

            size_t i;
            for (i = 0; i < *count; ++i)
            {
                if (same_cache_group(&(*caches)[i], &cache))
                {
                    break;
                }
            }
            if (i != *count)
            {
                continue;
            }

            linux_cache *grown = realloc(*caches, (*count + 1) * sizeof(**caches));
            if (!grown)
            {
                closedir(indices);
                closedir(cpus);
                return -1;
            }
            *caches = grown;
            (*caches)[(*count)++] = cache;
        }
        closedir(indices);
    }
    closedir(cpus);
    return 1;
}

static int count_linux_physical_cores(size_t *result)
{
    DIR *cpus = opendir("/sys/devices/system/cpu");
    if (!cpus)
    {
        return 0;
    }

    linux_core *cores = NULL;
    size_t count = 0, capacity = 0;
    struct dirent *entry;
    while ((entry = readdir(cpus)) != NULL)
    {
        if (!is_cpu_directory(entry->d_name))
        {
            continue;
        }

        char path[PATH_MAX];
        uint64_t online, package, core;
        if (snprintf(path, sizeof(path), "/sys/devices/system/cpu/%s/online",
                     entry->d_name) >= (int)sizeof(path))
        {
            continue;
        }
        if (read_sysfs_u64(path, &online) && online == 0)
        {
            continue;
        }
        if (snprintf(path, sizeof(path), "/sys/devices/system/cpu/%s/topology/physical_package_id",
                     entry->d_name) >= (int)sizeof(path) ||
            !read_sysfs_u64(path, &package) ||
            snprintf(path, sizeof(path), "/sys/devices/system/cpu/%s/topology/core_id",
                     entry->d_name) >= (int)sizeof(path) ||
            !read_sysfs_u64(path, &core))
        {
            continue;
        }

        size_t i;
        for (i = 0; i < count; ++i)
        {
            if (cores[i].package == package && cores[i].core == core)
            {
                break;
            }
        }
        if (i != count)
        {
            continue;
        }

        if (count == capacity)
        {
            size_t new_capacity = capacity ? capacity * 2 : 16;
            if (new_capacity < capacity || new_capacity > SIZE_MAX / sizeof(*cores))
            {
                free(cores);
                closedir(cpus);
                return -1;
            }
            linux_core *grown = realloc(cores, new_capacity * sizeof(*cores));
            if (!grown)
            {
                free(cores);
                closedir(cpus);
                return -1;
            }
            cores = grown;
            capacity = new_capacity;
        }
        cores[count++] = (linux_core){package, core};
    }
    closedir(cpus);
    free(cores);
    *result = count;
    return count ? 1 : 0;
}

typedef struct
{
    long online_cpus;
    long configured_cpus;
    size_t physical_cores;
    int has_physical_cores;
    linux_cache *caches;
    size_t cache_count;
    size_t cache_line_size;
    long page_size;
    uint64_t memory_bytes;
    int has_memory;
    int cache_collection_failed;
} linux_system_info;

static size_t find_cache_line_size(const linux_cache *caches, size_t count)
{
    for (size_t i = 0; i < count; ++i)
    {
        if (caches[i].level == 1 && strcmp(caches[i].type, "Data") == 0 &&
            caches[i].has_line_size)
        {
            return (size_t)caches[i].line_size;
        }
    }

    for (size_t i = 0; i < count; ++i)
    {
        if (caches[i].has_line_size)
        {
            return (size_t)caches[i].line_size;
        }
    }
    return 0;
}

static void collect_linux_system_info(linux_system_info *info)
{
    memset(info, 0, sizeof(*info));
    info->online_cpus = sysconf(_SC_NPROCESSORS_ONLN);
    info->configured_cpus = sysconf(_SC_NPROCESSORS_CONF);

    int core_result = count_linux_physical_cores(&info->physical_cores);
    if (core_result < 0)
    {
        perror("system-info: counting Linux CPU cores");
    }
    info->has_physical_cores = core_result > 0;

    int cache_result = collect_linux_caches(&info->caches, &info->cache_count);
    if (cache_result < 0)
    {
        perror("system-info: collecting Linux cache information");
        free(info->caches);
        info->caches = NULL;
        info->cache_count = 0;
        info->cache_collection_failed = 1;
        return;
    }

    info->cache_line_size = find_cache_line_size(info->caches, info->cache_count);
    info->page_size = sysconf(_SC_PAGESIZE);

    long pages = sysconf(_SC_PHYS_PAGES);
    if (info->page_size > 0 && pages > 0 &&
        (uint64_t)pages <= UINT64_MAX / (uint64_t)info->page_size)
    {
        info->memory_bytes = (uint64_t)pages * (uint64_t)info->page_size;
        info->has_memory = 1;
    }
}

static void print_linux_cpu_info(const linux_system_info *info)
{
    if (info->online_cpus > 0)
    {
        printf("%-24s %ld\n", "Online logical CPUs", info->online_cpus);
    }
    else
    {
        puts("Online logical CPUs    unavailable");
    }

    if (info->configured_cpus > 0)
    {
        printf("%-24s %ld\n", "Configured logical CPUs", info->configured_cpus);
    }
    else
    {
        puts("Configured logical CPUs unavailable");
    }

    if (info->has_physical_cores)
    {
        printf("%-24s %zu\n", "Physical CPU cores", info->physical_cores);
    }
    else
    {
        puts("Physical CPU cores     unavailable");
    }
}

static void print_linux_cache_line_size(const linux_system_info *info)
{
    if (info->cache_line_size)
    {
        printf("%-24s %zu\n", "Cache line (bytes)", info->cache_line_size);
    }
    else
    {
        puts("Cache line (bytes)      unavailable");
    }
}

static void print_linux_memory_info(const linux_system_info *info)
{
    if (info->page_size > 0)
    {
        printf("%-24s %ld\n", "Page size (bytes)", info->page_size);
    }
    else
    {
        puts("Page size (bytes)       unavailable");
    }

    if (info->has_memory)
    {
        printf("%-24s %" PRIu64 "\n", "Memory (bytes)", info->memory_bytes);
    }
    else
    {
        puts("Memory (bytes)          unavailable");
    }
}

static void print_linux_cache_groups(const linux_system_info *info)
{
    if (info->cache_count == 0)
    {
        puts("\nCache details          unavailable (Linux sysfs cache data not found)");
    }

    for (size_t i = 0; i < info->cache_count; ++i)
    {
        const linux_cache *cache = &info->caches[i];
        printf("\nCache group %zu (L%u %s)\n", i, cache->level, cache->type);
        if (cache->has_size)
        {
            printf("%-24s %" PRIu64 "\n", "Cache size (bytes)", cache->size_bytes);
        }
        else
        {
            puts("Cache size (bytes)      unavailable");
        }
        if (cache->has_line_size)
        {
            printf("%-24s %" PRIu64 "\n", "Line size (bytes)", cache->line_size);
        }
        else
        {
            puts("Line size (bytes)       unavailable");
        }
        if (cache->ways)
        {
            printf("%-24s %" PRIu64 "\n", "Associativity (ways)", cache->ways);
        }
        else
        {
            puts("Associativity (ways)    unavailable");
        }
        printf("%-24s %s\n", "Shared CPUs", cache->shared_cpus);
    }
}

static void print_linux_system_info_data(const linux_system_info *info)
{
    print_linux_cpu_info(info);
    if (info->cache_collection_failed)
    {
        return;
    }
    print_linux_cache_line_size(info);
    print_linux_memory_info(info);
    print_linux_cache_groups(info);
}

void print_linux_system_info(void)
{
    linux_system_info info;
    collect_linux_system_info(&info);
    print_linux_system_info_data(&info);
    free(info.caches);
}
