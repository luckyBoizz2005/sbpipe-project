
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

#define DEVICE "/dev/sbpipe0"
#define CAPACITY 128

#define CHECK(condition, message)          \
    do {                                  \
        if (!(condition)) {               \
            fprintf(stderr, "FAIL: %s\n", message); \
            exit(EXIT_FAILURE);           \
        }                                 \
        printf("PASS: %s\n", message);    \
    } while (0)

int main(void)
{
    int rd, wr;
    ssize_t n;
    char data[CAPACITY];
    char result[CAPACITY];

    memset(data, 'A', sizeof(data));

    rd = open(DEVICE, O_RDONLY | O_NONBLOCK);
    CHECK(rd >= 0, "open reader");

    /* Empty buffer without writers must return EOF. */
    CHECK(read(rd, result, 1) == 0,
          "TC19: EOF without writers");

    wr = open(DEVICE, O_WRONLY | O_NONBLOCK);
    CHECK(wr >= 0, "open writer");

    /* Empty buffer with an active writer. */
    errno = 0;
    n = read(rd, result, 1);

    CHECK(n == -1 && errno == EAGAIN,
          "TC20: empty nonblocking read");

    /* Fill the entire ring buffer. */
    CHECK(write(wr, data, CAPACITY) == CAPACITY,
          "fill buffer");

    errno = 0;
    n = write(wr, data, 1);

    CHECK(n == -1 && errno == EAGAIN,
          "TC21: full nonblocking write");

    /* Free only 32 bytes. */
    CHECK(read(rd, result, 32) == 32,
          "free 32 bytes");

    /* A 64-byte atomic write must fail completely. */
    errno = 0;
    n = write(wr, data, 64);

    CHECK(n == -1 && errno == EAGAIN,
          "TC22: insufficient atomic write space");

    /* Verify that the failed write changed no data. */
    CHECK(read(rd, result, CAPACITY) == 96,
          "buffer length unchanged");

    CHECK(memcmp(data, result, 96) == 0,
          "buffer content unchanged");

    /* Leave 28 bytes free. */
    CHECK(write(wr, data, 100) == 100,
          "prepare partial write");

    /* Large writes may write only available bytes. */
    CHECK(write(wr, data, 100) == 28,
          "TC23: partial nonblocking write");

    CHECK(read(rd, result, CAPACITY) == CAPACITY,
          "drain buffer");

    CHECK(close(wr) == 0, "close writer");

    CHECK(read(rd, result, 1) == 0,
          "TC24: EOF after last writer closes");

    close(rd);

    printf("===== ALL NONBLOCK TESTS PASS =====\n");

    return EXIT_SUCCESS;
}
