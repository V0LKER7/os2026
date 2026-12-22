#ifndef LAB4_CLI_H
#define LAB4_CLI_H

typedef int (*operation)(int, int);

struct implementation {
    operation prime_count;
    operation gcd;
};

int cli_write_text(int fd, const char *text);
int run_cli(struct implementation *impl, int (*switch_impl)(struct implementation *));

#endif
