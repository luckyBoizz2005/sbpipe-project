
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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

int main(void)
{
    int rd, wr;
    char data[CAPACITY];
    char result[CAPACITY];

    memset(data, 'A', sizeof(data));

    rd = open(DEVICE, O_RDONLY);
    wr = open(DEVICE, O_WRONLY);

    CHECK(rd >= 0 && wr >= 0, "open devices");

    /* TC51: Zero-length read on an empty buffer. */
    CHECK(read(rd, result, 0) == 0,
          "TC51: zero-length read on empty buffer");

    /* TC52: Zero-length write on an empty buffer. */
    CHECK(write(wr, data, 0) == 0,
          "TC52: zero-length write on empty buffer");

    CHECK(write(wr, data, CAPACITY) == CAPACITY,
          "fill buffer");

    /* TC53: Zero-length write on a full buffer. */
    CHECK(write(wr, data, 0) == 0,
          "TC53: zero-length write on full buffer");

    /* TC54: Zero-length read must not consume data. */
    CHECK(read(rd, result, 0) == 0,
          "TC54: zero-length read on full buffer");

    CHECK(read(rd, result, CAPACITY) == CAPACITY,
          "TC54: buffer length unchanged");

    CHECK(memcmp(data, result, CAPACITY) == 0,
          "TC54: buffer content unchanged");

    CHECK(close(wr) == 0, "close writer");

    CHECK(read(rd, result, 1) == 0,
          "buffer empty and EOF");

    CHECK(close(rd) == 0, "close reader");

    printf("===== ALL ZERO-LENGTH TESTS PASS =====\n");

    return EXIT_SUCCESS;
}
