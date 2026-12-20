
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

#define CHECK(condition, message) \
    do { \
        if (!(condition)) { \
            fprintf(stderr, "FAIL: %s\n", message); \
            exit(EXIT_FAILURE); \
        } \
        printf("PASS: %s\n", message); \
    } while (0)

static void test_device(const char *device)
{
    int fd;
    off_t pos;
    char buf[8];

    printf("\nTesting %s\n", device);

    fd = open(device, O_RDWR | O_NONBLOCK);
    CHECK(fd >= 0, "open device");

    CHECK(write(fd, "ABCDEFGH", 8) == 8,
          "prepare stream data");

    errno = 0;
    pos = lseek(fd, 0, SEEK_SET);

    CHECK(pos == -1 && errno == ESPIPE,
          "TC41: SEEK_SET returns ESPIPE");

    errno = 0;
    pos = lseek(fd, 0, SEEK_CUR);

    CHECK(pos == -1 && errno == ESPIPE,
          "TC42: SEEK_CUR returns ESPIPE");

    errno = 0;
    pos = lseek(fd, 0, SEEK_END);

    CHECK(pos == -1 && errno == ESPIPE,
          "TC43: SEEK_END returns ESPIPE");

    /* Failed seeks must not affect the stream data. */
    CHECK(read(fd, buf, 4) == 4 &&
          memcmp(buf, "ABCD", 4) == 0,
          "TC44: first FIFO read");

    CHECK(read(fd, buf, 4) == 4 &&
          memcmp(buf, "EFGH", 4) == 0,
          "TC44: second FIFO read");

    errno = 0;

    CHECK(read(fd, buf, 1) == -1 && errno == EAGAIN,
          "TC44: consumed data cannot be read again");

    CHECK(close(fd) == 0, "close device");
}

int main(void)
{
    test_device("/dev/sbpipe0");
    test_device("/dev/sbpipe1");

    printf("\n===== ALL STREAM TESTS PASS =====\n");

    return EXIT_SUCCESS;
}
