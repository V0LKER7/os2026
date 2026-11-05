#ifndef COMMON_H
#define COMMON_H

#include <errno.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>

#define chunk_size 4096

struct shared_block {
    size_t length;
    int done;
    int error_ready;
    size_t error_length;
    char data[chunk_size];
    char error[chunk_size];
};

static inline size_t str_len(const char *text)
{
    size_t length = 0;
    while (text[length] != '\0') {
        length++;
    }
    return length;
}

static inline int write_all(int fd, const char *data, size_t length)
{
    size_t written_total = 0;
    while (written_total < length) {
        ssize_t written = write(fd, data + written_total, length - written_total);
        if (written < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        written_total += (size_t)written;
    }
    return 0;
}

static inline void die(const char *message)
{
    const char *reason = strerror(errno);
    write_all(2, message, str_len(message));
    write_all(2, ": ", 2);
    write_all(2, reason, str_len(reason));
    write_all(2, "\n", 1);
    _exit(1);
}

static inline void make_name(char *destination, const char *base, const char *suffix)
{
    size_t length = str_len(base);
    memcpy(destination, base, length);
    size_t suffix_length = str_len(suffix);
    memcpy(destination + length, suffix, suffix_length);
    destination[length + suffix_length] = '\0';
}

static inline void make_base_name(char *destination, pid_t pid)
{
    const char prefix[] = "/l3_";
    char digits[16];
    size_t digit_count = 0;
    unsigned long value = (unsigned long)pid;
    do {
        digits[digit_count++] = (char)('0' + value % 10);
        value /= 10;
    } while (value > 0);
    size_t length = sizeof(prefix) - 1;
    memcpy(destination, prefix, length);
    while (digit_count > 0) {
        destination[length++] = digits[--digit_count];
    }
    destination[length] = '\0';
}

#endif