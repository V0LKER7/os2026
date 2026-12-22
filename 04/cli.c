#include <errno.h>
#include <limits.h>
#include <unistd.h>
#include "cli.h"

static int write_all(int fd, const char *data, size_t length)
{
    while (length > 0) {
        ssize_t written = write(fd, data, length);
        if (written < 0 && errno == EINTR) continue;
        if (written <= 0) return -1;
        data += written;
        length -= (size_t)written;
    }
    return 0;
}

int cli_write_text(int fd, const char *text)
{
    size_t length = 0;
    /* Keep an optimizing compiler from replacing the scan with strlen. */
    const volatile char *bytes = text;
    while (bytes[length] != '\0') ++length;
    return write_all(fd, text, length);
}

static int write_result(int value)
{
    char digits[sizeof(unsigned int) * CHAR_BIT + 1];
    size_t start = sizeof(digits);
    unsigned int n = (unsigned int)value;
    digits[--start] = '\n';
    do {
        digits[--start] = (char)('0' + n % 10U);
        n /= 10U;
    } while (n > 0);
    return write_all(STDOUT_FILENO, digits + start, sizeof(digits) - start);
}

struct line_parser {
    int values[3];
    size_t count;
    unsigned int magnitude;
    int in_token, negative, has_digit, invalid;
};

static int space(unsigned char ch)
{
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\v' || ch == '\f';
}

static unsigned int negative_limit(void)
{
    return 0U - (unsigned int)INT_MIN;
}

static void finish_token(struct line_parser *line)
{
    if (!line->in_token || line->invalid) return;
    if (!line->has_digit || line->count == 3) {
        line->invalid = 1;
        return;
    }

    int value;
    if (!line->negative) value = (int)line->magnitude;
    else if (line->magnitude == negative_limit()) value = INT_MIN;
    else value = -(int)line->magnitude;
    line->values[line->count++] = value;
    line->in_token = 0;
}

static void parse_byte(struct line_parser *line, unsigned char ch)
{
    if (line->invalid) return;
    if (space(ch)) {
        finish_token(line);
        return;
    }
    if (!line->in_token) {
        line->in_token = 1;
        line->negative = ch == '-';
        line->has_digit = 0;
        line->magnitude = 0;
        if (ch == '-' || ch == '+') return;
    }
    if (ch < '0' || ch > '9') {
        line->invalid = 1;
        return;
    }

    unsigned int digit = (unsigned int)(ch - '0');
    unsigned int limit = line->negative ? negative_limit() : (unsigned int)INT_MAX;
    if (line->magnitude > (limit - digit) / 10U) {
        line->invalid = 1;
        return;
    }
    line->magnitude = line->magnitude * 10U + digit;
    line->has_digit = 1;
}

static int run_line(struct line_parser *line, struct implementation *impl,
                    int (*switch_impl)(struct implementation *))
{
    finish_token(line);
    if (!line->invalid && line->count == 0) return 0;
    if (!line->invalid && line->count == 1 && line->values[0] == 0 && switch_impl != NULL) {
        switch_impl(impl);
        return 0;
    }
    if (!line->invalid && line->count == 3) {
        int command = line->values[0], a = line->values[1], b = line->values[2];
        if ((command == 1 || command == 2) && a > 0 && b > 0 && (command != 1 || a <= b)) {
            int result = command == 1 ? impl->prime_count(a, b) : impl->gcd(a, b);
            if (result < 0) return cli_write_text(STDERR_FILENO, "Calculation failed.\n");
            return write_result(result);
        }
    }
    return cli_write_text(STDERR_FILENO, "Invalid command or arguments.\n");
}

int run_cli(struct implementation *impl, int (*switch_impl)(struct implementation *))
{
    struct line_parser line = {0};
    unsigned char buffer[4096];
    for (;;) {
        ssize_t received = read(STDIN_FILENO, buffer, sizeof(buffer));
        if (received < 0) {
            if (errno == EINTR) continue;
            cli_write_text(STDERR_FILENO, "stdin: read failed\n");
            return 1;
        }
        if (received == 0) return run_line(&line, impl, switch_impl) != 0;
        for (ssize_t i = 0; i < received; ++i) {
            if (buffer[i] == '\n') {
                if (run_line(&line, impl, switch_impl) != 0) return 1;
                line = (struct line_parser){0};
            } else {
                parse_byte(&line, buffer[i]);
            }
        }
    }
}
