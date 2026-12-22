#include <dlfcn.h>
#include <unistd.h>
#include "cli.h"

static const char *const paths[] = {
    "./.build/04/libclassic." LIB_EXT,
    "./.build/04/libsieve." LIB_EXT
};
static void *library;
static int active;

static int resolve(void *handle, const char *name, operation *out)
{
    _Static_assert(sizeof(operation) == sizeof(void *), "POSIX function pointer size");
    dlerror();
    void *symbol = dlsym(handle, name);
    const char *error = dlerror();
    if (error != NULL || symbol == NULL) {
        cli_write_text(STDERR_FILENO, name);
        cli_write_text(STDERR_FILENO, ": ");
        cli_write_text(STDERR_FILENO, error != NULL ? error : "null symbol");
        cli_write_text(STDERR_FILENO, "\n");
        return -1;
    }
    /* POSIX dlsym provides a pointer usable as the requested function type. */
    unsigned char *destination = (unsigned char *)out;
    const unsigned char *source = (const unsigned char *)&symbol;
    for (size_t i = 0; i < sizeof(symbol); ++i) destination[i] = source[i];
    return 0;
}

static int load(int index, struct implementation *impl)
{
    void *next = dlopen(paths[index], RTLD_NOW | RTLD_LOCAL);
    if (next == NULL) {
        const char *error = dlerror();
        cli_write_text(STDERR_FILENO, error != NULL ? error : "dlopen failed");
        cli_write_text(STDERR_FILENO, "\n");
        return -1;
    }
    struct implementation loaded;
    if (resolve(next, "prime_count", &loaded.prime_count) != 0 ||
        resolve(next, "gcd", &loaded.gcd) != 0) {
        dlclose(next);
        return -1;
    }
    if (library != NULL) dlclose(library);
    library = next;
    active = index;
    *impl = loaded;
    return 0;
}

static int switch_impl(struct implementation *impl)
{
    if (load(1 - active, impl) != 0) return -1;
    const char *status = active == 0 ? "implementation: classic\n" : "implementation: sieve\n";
    return cli_write_text(STDOUT_FILENO, status);
}

int main(void)
{
    struct implementation impl;
    if (load(0, &impl) != 0) return 1;
    int status = run_cli(&impl, switch_impl);
    dlclose(library);
    return status;
}
