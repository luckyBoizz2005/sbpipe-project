
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <pthread.h>
#include <stdatomic.h>

#define DEVICE "/dev/sbpipe0"

static atomic_int started = 0;
static atomic_int finished = 0;
static ssize_t read_result;
static int rd;

static void *reader(void *arg)
{
    char byte;

    (void)arg;

    atomic_store(&started, 1);

    read_result = read(rd, &byte, 1);

    atomic_store(&finished, 1);

    return NULL;
}

int main(void)
{
    pthread_t thread;
    int wr1, wr2;

    rd = open(DEVICE, O_RDONLY);
    wr1 = open(DEVICE, O_WRONLY);
    wr2 = open(DEVICE, O_WRONLY);

    if (rd < 0 || wr1 < 0 || wr2 < 0) {
        perror("open");
        return EXIT_FAILURE;
    }

    if (pthread_create(&thread, NULL, reader, NULL) != 0)
        return EXIT_FAILURE;

    while (!atomic_load(&started))
        usleep(1000);

    sleep(1);

    if (atomic_load(&finished)) {
        fprintf(stderr, "FAIL: reader returned too early\n");
        return EXIT_FAILURE;
    }

    printf("PASS: reader waiting with two writers\n");

    /* Close the first writer. */
    if (close(wr1) != 0)
        return EXIT_FAILURE;

    sleep(1);

    if (atomic_load(&finished)) {
        fprintf(stderr, "FAIL: premature EOF\n");
        return EXIT_FAILURE;
    }

    printf("PASS: reader still waiting with one writer\n");

    /* Closing the last writer must wake the reader. */
    if (close(wr2) != 0)
        return EXIT_FAILURE;

    if (pthread_join(thread, NULL) != 0)
        return EXIT_FAILURE;

    if (read_result != 0) {
        fprintf(stderr, "FAIL: expected EOF, got %zd\n",
                read_result);
        return EXIT_FAILURE;
    }

    printf("PASS: reader awakened with EOF\n");

    close(rd);

    printf("===== TC28: EOF WAKEUP PASS =====\n");

    return EXIT_SUCCESS;
}
