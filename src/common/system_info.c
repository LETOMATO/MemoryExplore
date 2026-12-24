#include "memory_explore/system_info.h"
#include "memory_explore/internal/system_info_platform.h"
#include <stdio.h>

const char *platform_name(void)
{
#if defined(__APPLE__)
    return "macOS";
#elif defined(__linux__)
    return "Linux";
#else
    return "Unknown";
#endif
}

void print_system_info(void)
{
    printf("Platform: %s\n", platform_name());
#if defined(__APPLE__)
    print_macos_system_info();
#elif defined(__linux__)
    print_linux_system_info();
#else
    puts("Detailed cache parameters are unavailable on this platform.");
#endif
}
