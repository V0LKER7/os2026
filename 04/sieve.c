#if defined(__linux__)
#define _DEFAULT_SOURCE
#elif defined(__APPLE__)
#define _DARWIN_C_SOURCE
#endif
#include <stddef.h>
#include <sys/mman.h>
#include "contracts.h"

#ifndef MAP_ANONYMOUS
#define MAP_ANONYMOUS MAP_ANON
#endif

int prime_count(int a, int b)
{
    if (a < 1 || b < a) return -1;
    size_t limit = (size_t)b;
    size_t length = limit + 1;
    unsigned char *composite = mmap(NULL, length, PROT_READ | PROT_WRITE,
                                    MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (composite == MAP_FAILED) return -1;
    for (size_t p = 2; p <= limit / p; ++p) {
        if (composite[p]) continue;
        for (size_t n = p * p; n <= limit; n += p) composite[n] = 1;
    }
    int count = 0;
    for (size_t n = a < 2 ? 2 : (size_t)a; n <= limit; ++n) {
        if (!composite[n]) ++count;
    }
    if (munmap(composite, length) < 0) return -1;
    return count;
}

int gcd(int a, int b)
{
    if (a < 1 || b < 1) return -1;
    for (int d = a < b ? a : b; d > 1; --d) {
        if (a % d == 0 && b % d == 0) return d;
    }
    return 1;
}
