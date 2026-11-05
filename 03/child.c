#include <fcntl.h>
#include <semaphore.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include "common.h"

static struct shared_block *block;
static sem_t *wake;
static sem_t *ack;

static void wait_for_semaphore(sem_t *semaphore)
{
    while (sem_wait(semaphore) < 0) {
        if (errno != EINTR) {
            die("sem_wait failed");
        }
    }
}

static void send_error(const char *data, size_t length)
{
    size_t offset = 0;
    while (offset < length) {
        size_t piece = length - offset;
        if (piece > chunk_size) {
            piece = chunk_size;
        }
        memcpy(block->error, data + offset, piece);
        block->error_length = piece;
        block->error_ready = 1;
        sem_post(wake);
        wait_for_semaphore(ack);
        offset += piece;
    }
}

static void check_line(const char *line, size_t length)
{
    if (length > 0 && (line[length - 1] == '.' || line[length - 1] == ';')) {
        write_all(1, line, length);
        write_all(1, "\n", 1);
        return;
    }
    send_error("Invalid line (must end with . or ;): ", 37);
    send_error(line, length);
    send_error("\n", 1);
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        errno = EINVAL;
        die("shared name missing");
    }

    char data_name[48];
    char wake_name[48];
    char ack_name[48];
    make_name(data_name, argv[1], "_d");
    make_name(wake_name, argv[1], "_w");
    make_name(ack_name, argv[1], "_a");

    int shm_fd = shm_open(argv[1], O_RDWR, 0600);
    if (shm_fd < 0) {
        die("shm_open failed");
    }
    block = mmap(NULL, sizeof(struct shared_block),
                 PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (block == MAP_FAILED) {
        die("mmap failed");
    }
    close(shm_fd);

    sem_t *data_ready = sem_open(data_name, 0);
    wake = sem_open(wake_name, 0);
    ack = sem_open(ack_name, 0);
    if (data_ready == SEM_FAILED || wake == SEM_FAILED || ack == SEM_FAILED) {
        die("sem_open failed");
    }

    char *line = NULL;
    size_t length = 0;
    size_t capacity = 0;

    while (1) {
        wait_for_semaphore(data_ready);
        size_t count = block->length;
        if (count == 0) {
            if (length > 0) {
                check_line(line, length);
            }
            block->done = 1;
            sem_post(wake);
            break;
        }
        for (size_t i = 0; i < count; i++) {
            char symbol = block->data[i];
            if (symbol == '\n') {
                check_line(line, length);
                length = 0;
                continue;
            }
            if (length + 1 > capacity) {
                capacity = capacity ? capacity * 2 : 128;
                char *grown = realloc(line, capacity);
                if (grown == NULL) {
                    die("realloc failed");
                }
                line = grown;
            }
            line[length++] = symbol;
        }
        block->done = 1;
        sem_post(wake);
    }

    free(line);
    sem_close(data_ready);
    sem_close(wake);
    sem_close(ack);
    munmap(block, sizeof(struct shared_block));
    return 0;
}