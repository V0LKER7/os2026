#include <fcntl.h>
#include <semaphore.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include "common.h"

static size_t read_file_name(char *file_name, size_t capacity)
{
    size_t length = 0;
    char symbol;

    while (1) {
        ssize_t count = read(0, &symbol, 1);
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            die("read file name failed");
        }
        if (count == 0 || symbol == '\n') {
            break;
        }
        if (length + 1 >= capacity) {
            errno = ENAMETOOLONG;
            die("file name");
        }
        file_name[length++] = symbol;
    }
    file_name[length] = '\0';
    return length;
}

static void wait_for_semaphore(sem_t *semaphore)
{
    while (sem_wait(semaphore) < 0) {
        if (errno != EINTR) {
            die("sem_wait failed");
        }
    }
}

static void wait_for_child(struct shared_block *block, sem_t *wake, sem_t *ack)
{
    while (1) {
        wait_for_semaphore(wake);
        if (block->error_ready) {
            write_all(1, block->error, block->error_length);
            block->error_ready = 0;
            sem_post(ack);
            continue;
        }
        if (block->done) {
            block->done = 0;
            return;
        }
    }
}

int main(void)
{
    char file_name[256];
    char base_name[32];
    char data_name[48];
    char wake_name[48];
    char ack_name[48];

    write_all(1, "Enter file name: ", 17);
    if (read_file_name(file_name, sizeof(file_name)) == 0) {
        errno = EINVAL;
        die("file name");
    }

    int file_fd = open(file_name, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (file_fd < 0) {
        die("open failed");
    }

    make_base_name(base_name, getpid());
    make_name(data_name, base_name, "_d");
    make_name(wake_name, base_name, "_w");
    make_name(ack_name, base_name, "_a");

    shm_unlink(base_name);
    sem_unlink(data_name);
    sem_unlink(wake_name);
    sem_unlink(ack_name);

    int shm_fd = shm_open(base_name, O_CREAT | O_EXCL | O_RDWR, 0600);
    if (shm_fd < 0) {
        die("shm_open failed");
    }
    if (ftruncate(shm_fd, sizeof(struct shared_block)) < 0) {
        die("ftruncate failed");
    }
    struct shared_block *block = mmap(NULL, sizeof(struct shared_block),
                                      PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (block == MAP_FAILED) {
        die("mmap failed");
    }
    close(shm_fd);
    block->length = 0;
    block->done = 0;
    block->error_ready = 0;
    block->error_length = 0;

    sem_t *data_ready = sem_open(data_name, O_CREAT | O_EXCL, 0600, 0);
    sem_t *wake = sem_open(wake_name, O_CREAT | O_EXCL, 0600, 0);
    sem_t *ack = sem_open(ack_name, O_CREAT | O_EXCL, 0600, 0);
    if (data_ready == SEM_FAILED || wake == SEM_FAILED || ack == SEM_FAILED) {
        die("sem_open failed");
    }

    pid_t child_pid = fork();
    if (child_pid < 0) {
        die("fork failed");
    }

    if (child_pid == 0) {
        if (dup2(file_fd, 1) < 0) {
            die("dup2 failed");
        }
        close(file_fd);
        execl("./child", "child", base_name, (char *)NULL);
        die("exec failed");
    }

    close(file_fd);

    while (1) {
        ssize_t count = read(0, block->data, chunk_size);
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            die("read stdin failed");
        }
        block->length = (size_t)count;
        sem_post(data_ready);
        wait_for_child(block, wake, ack);
        if (count == 0) {
            break;
        }
    }

    if (waitpid(child_pid, NULL, 0) < 0) {
        die("waitpid failed");
    }

    sem_close(data_ready);
    sem_close(wake);
    sem_close(ack);
    sem_unlink(data_name);
    sem_unlink(wake_name);
    sem_unlink(ack_name);
    munmap(block, sizeof(struct shared_block));
    shm_unlink(base_name);
    return 0;
}