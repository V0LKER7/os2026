#include "cli.h"
#include "contracts.h"

int main(void)
{
    struct implementation impl = {prime_count, gcd};
    return run_cli(&impl, 0);
}
