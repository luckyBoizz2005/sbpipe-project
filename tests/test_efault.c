
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>

#define DEVICE "/dev/sbpipe0"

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
    ssize_t n;
    int saved_errno;
    long page_size;
    char *memory;
    char *invalid;
    char *partial;
    char result[128];

    page_size = sysconf(_SC_PAGESIZE);
    CHECK(page_size > 0, "get page size");

    /* Allocate two adjacent memory pages. */
    memory = mmap(NULL, 2 * page_size,
                  PROT_READ | PROT_WRITE,
                  MAP_PRIVATE | MAP_ANONYMOUS,
                  -1, 0);

    CHECK(memory != MAP_FAILED, "allocate memory");

    /* Make the second page inaccessible. */
    CHECK(mprotect(memory + page_size,
                   page_size, PROT_NONE) == 0,
          "protect second page");

    invalid = memory + page_size;
    partial = invalid - 8;

    memset(partial, 'X', 8);

    rd = open(DEVICE, O_RDONLY | O_NONBLOCK);
    wr = open(DEVICE, O_WRONLY | O_NONBLOCK);

    CHECK(rd >= 0 && wr >= 0, "open device");

    CHECK(write(wr, "ORIGINAL", 8) == 8,
          "prepare original data");

    /* TC36: Completely invalid write pointer. */
    errno = 0;
    n = write(wr, invalid, 16);
    saved_errno = errno;

    CHECK(n == -1 && saved_errno == EFAULT,
          "TC36: invalid write pointer");

    /* TC37: Partially accessible write buffer. */
    errno = 0;
    n = write(wr, partial, 16);
    saved_errno = errno;

    CHECK(n == -1 && saved_errno == EFAULT,
          "TC37: partial copy_from_user fault");

    CHECK(read(rd, result, sizeof(result)) == 8,
          "write fault preserved buffer length");

    CHECK(memcmp(result, "ORIGINAL", 8) == 0,
          "write fault preserved buffer content");

    /* Prepare data for read fault tests. */
    CHECK(write(wr, "ABCDEFGHIJKLMNOP", 16) == 16,
          "prepare read data");

    /* TC38: Completely invalid read pointer. */
    errno = 0;
    n = read(rd, invalid, 16);
    saved_errno = errno;

    CHECK(n == -1 && saved_errno == EFAULT,
          "TC38: invalid read pointer");

    /* TC39: Partially accessible read buffer. */
    errno = 0;
    n = read(rd, partial, 16);
    saved_errno = errno;

    CHECK(n == -1 && saved_errno == EFAULT,
          "TC39: partial copy_to_user fault");

    CHECK(read(rd, result, sizeof(result)) == 16,
          "read fault preserved buffer length");

    CHECK(memcmp(result, "ABCDEFGHIJKLMNOP", 16) == 0,
          "read fault preserved buffer content");

    /* TC40: Verify normal operation after faults. */
    CHECK(write(wr, "OK", 2) == 2,
          "TC40: write after EFAULT");

    CHECK(read(rd, result, 2) == 2 &&
          memcmp(result, "OK", 2) == 0,
          "TC40: read after EFAULT");

    errno = 0;
    n = read(rd, result, 1);

    CHECK(n == -1 && errno == EAGAIN,
          "buffer is empty");
        /* TC46: EFAULT during ring buffer wrap-around. */
{
    char padding[102];
    char expected[16] = "ABCDEFGHIJKLMNO";
    char actual[16];

    memset(padding, 'P', sizeof(padding));

    /* Current head and tail are both at position 26. */
    CHECK(write(wr, padding, 94) == 94,
          "TC46: advance head");

    CHECK(read(rd, result, 94) == 94,
          "TC46: advance tail");

    /* Head and tail are now at position 120. */
    CHECK(write(wr, expected, 16) == 16,
          "TC46: write across ring boundary");

    errno = 0;
    n = read(rd, partial, 16);
    saved_errno = errno;

    CHECK(n == -1 && saved_errno == EFAULT,
          "TC46: wrap-around read EFAULT");

    CHECK(read(rd, actual, 16) == 16,
          "TC46: preserved data length");

    CHECK(memcmp(actual, expected, 16) == 0,
          "TC46: preserved data content");

    errno = 0;
    n = read(rd, actual, 1);

    CHECK(n == -1 && errno == EAGAIN,
          "TC46: buffer empty");

    /* Return head and tail to position 120. */
    CHECK(write(wr, padding, 112 - 10) == 102,
          "TC47: advance buffer");

    CHECK(read(rd, result, 102) == 102,
          "TC47: drain padding");

    CHECK(write(wr, padding, 10) == 10,
          "TC47: align head");

    CHECK(read(rd, result, 10) == 10,
          "TC47: align tail");

    errno = 0;
    n = write(wr, partial, 16);
    saved_errno = errno;

    CHECK(n == -1 && saved_errno == EFAULT,
          "TC47: wrap-around write EFAULT");

    errno = 0;
    n = read(rd, actual, 1);

    CHECK(n == -1 && errno == EAGAIN,
          "TC47: failed write preserved empty buffer");

    CHECK(write(wr, expected, 16) == 16,
          "TC47: valid write after fault");

    CHECK(read(rd, actual, 16) == 16 &&
          memcmp(actual, expected, 16) == 0,
          "TC47: valid read after fault");
}
    close(wr);
    close(rd);

    munmap(memory, 2 * page_size);

    printf("===== ALL EFAULT TESTS PASS =====\n");

    return EXIT_SUCCESS;
}
