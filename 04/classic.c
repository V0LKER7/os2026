#include "contracts.h"

int prime_count(int a, int b)
{
    if (a < 1 || b < a) return -1;
    int count = 0;
    for (long long n = a < 2 ? 2 : a; n <= b; ++n) {
        long long d = 2;
        while (d < n && n % d != 0) ++d;
        if (d == n) ++count;
    }
    return count;
}

int gcd(int a, int b)
{
    if (a < 1 || b < 1) return -1;
    while (b != 0) {
        int remainder = a % b;
        a = b;
        b = remainder;
    }
    return a;
}
