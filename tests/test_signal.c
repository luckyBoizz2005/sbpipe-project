
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

#define DEVICE "/dev/sbpipe0"
#define CAPACITY 128

#define CHECK(condition, message) \
    do { \
        if (!(condition)) { \
            fprintf(stderr, "FAIL: %s\n", message); \
            exit(EXIT_FAILURE); \
        } \
        printf("PASS: %s\n", message); \
    } while (0)

static volatile sig_atomic_t signal_received = 0;

static void signal_handler(int signo)
{
    (void)signo;
    signal_received = 1;
}

int main(void)
{
    struct sigaction sa = {0};
    int rd, wr;
    char data[CAPACITY];
    char result[CAPACITY];
    ssize_t n;
    int saved_errno;

    memset(data, 'A', sizeof(data));

    /* Install a signal handler without SA_RESTART. */
    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    CHECK(sigaction(SIGALRM, &sa, NULL) == 0,
          "install signal handler");

    rd = open(DEVICE, O_RDONLY);
    CHECK(rd >= 0, "open reader");

    wr = open(DEVICE, O_WRONLY);
    CHECK(wr >= 0, "open writer");

    /* TC25: Interrupt a blocking read. */
    signal_received = 0;

    alarm(2);

    errno = 0;
    n = read(rd, result, 1);
    saved_errno = errno;

    alarm(0);

    CHECK(signal_received == 1 &&
          n == -1 && saved_errno == EINTR,
          "TC25: blocking read interrupted");

    /* Fill the buffer completely. */
    CHECK(write(wr, data, CAPACITY) == CAPACITY,
          "fill buffer");

    /* TC26: Interrupt a blocking write. */
    signal_received = 0;

    alarm(2);

    errno = 0;
    n = write(wr, "B", 1);
    saved_errno = errno;

    alarm(0);

    CHECK(signal_received == 1 &&
          n == -1 && saved_errno == EINTR,
          "TC26: blocking write interrupted");

    /* TC27: Verify data integrity after interruption. */
    CHECK(read(rd, result, CAPACITY) == CAPACITY,
          "TC27: buffer length unchanged");

    CHECK(memcmp(data, result, CAPACITY) == 0,
          "TC27: buffer content unchanged");

    /* Verify that the driver remains usable. */
    CHECK(write(wr, "OK", 2) == 2,
          "write after signal");

    CHECK(read(rd, result, 2) == 2 &&
          memcmp(result, "OK", 2) == 0,
          "read after signal");

    close(wr);
    close(rd);

    printf("===== ALL SIGNAL TESTS PASS =====\n");

    return EXIT_SUCCESS;
}
