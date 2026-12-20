
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <poll.h>
#include <pthread.h>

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

/* Check the current readiness without waiting. */
static short get_events(int fd, short events)
{
    struct pollfd pfd = {
        .fd = fd,
        .events = events
    };

    if (poll(&pfd, 1, 0) < 0) {
        perror("poll");
        exit(EXIT_FAILURE);
    }

    return pfd.revents;
}

/* Write data after a short delay. */
static void *delayed_writer(void *arg)
{
    int fd = *(int *)arg;

    sleep(1);

    CHECK(write(fd, "HELLO", 5) == 5,
          "delayed write");

    return NULL;
}
static void *delayed_reader(void *arg)
{
    int fd = *(int *)arg;
    char buf[64];

    sleep(1);

    CHECK(read(fd, buf, sizeof(buf)) == sizeof(buf),
          "delayed reader freed 64 bytes");

    return NULL;
}

static void *delayed_close(void *arg)
{
    int fd = *(int *)arg;

    sleep(1);

    CHECK(close(fd) == 0,
          "delayed writer close");

    return NULL;
}
int main(void)
{
    int rd, wr;
    char data[CAPACITY];
    char result[CAPACITY];
    short events;
    pthread_t thread;
    struct pollfd pfd;

    memset(data, 'A', sizeof(data));

    rd = open(DEVICE, O_RDONLY | O_NONBLOCK);
    wr = open(DEVICE, O_WRONLY | O_NONBLOCK);

    CHECK(rd >= 0 && wr >= 0, "open devices");

    /* TC29: Empty buffer. */
    events = get_events(rd, POLLIN);
    CHECK(!(events & POLLIN),
          "TC29: empty buffer not readable");

    events = get_events(wr, POLLOUT);
    CHECK(events & POLLOUT,
          "TC29: empty buffer writable");

    /* TC30: Buffer contains data. */
    CHECK(write(wr, data, 64) == 64,
          "write 64 bytes");

    CHECK(get_events(rd, POLLIN) & POLLIN,
          "TC30: data available");

    CHECK(get_events(wr, POLLOUT) & POLLOUT,
          "TC30: free space available");

    /* TC31: Full buffer. */
    CHECK(write(wr, data, 64) == 64,
          "fill buffer");

    CHECK(!(get_events(wr, POLLOUT) & POLLOUT),
          "TC31: full buffer not writable");

    CHECK(get_events(rd, POLLIN) & POLLIN,
          "TC31: full buffer readable");

    /* TC32: Reading makes space available. */
    CHECK(read(rd, result, 64) == 64,
          "free 64 bytes");

    CHECK(get_events(wr, POLLOUT) & POLLOUT,
          "TC32: writable after read");

    CHECK(read(rd, result, 64) == 64,
          "drain buffer");

    /* TC33: Poll timeout on an empty buffer. */
    pfd.fd = rd;
    pfd.events = POLLIN;
    pfd.revents = 0;

    CHECK(poll(&pfd, 1, 500) == 0,
          "TC33: poll timeout");

    /* TC34: Poll wakes when a writer adds data. */
    CHECK(pthread_create(&thread, NULL,
                         delayed_writer, &wr) == 0,
          "create delayed writer");

    CHECK(poll(&pfd, 1, 5000) == 1 &&
          (pfd.revents & POLLIN),
          "TC34: poll read wakeup");

    CHECK(pthread_join(thread, NULL) == 0,
          "join writer");

    CHECK(read(rd, result, 5) == 5 &&
          memcmp(result, "HELLO", 5) == 0,
          "verify received data");

    /* TC35: Last writer closes. */
    CHECK(close(wr) == 0, "close writer");

    CHECK(get_events(rd, POLLIN) & POLLHUP,
          "TC35: POLLHUP without writers");

    CHECK(read(rd, result, 1) == 0,
          "EOF after POLLHUP");
    /* TC48: Poll write wakeup. */
wr = open(DEVICE, O_WRONLY | O_NONBLOCK);
CHECK(wr >= 0, "TC48: reopen writer");

CHECK(write(wr, data, CAPACITY) == CAPACITY,
      "TC48: fill buffer");

CHECK(!(get_events(wr, POLLOUT) & POLLOUT),
      "TC48: initially not writable");

pfd.fd = wr;
pfd.events = POLLOUT;
pfd.revents = 0;

CHECK(pthread_create(&thread, NULL,
                     delayed_reader, &rd) == 0,
      "TC48: create delayed reader");

CHECK(poll(&pfd, 1, 5000) == 1 &&
      (pfd.revents & POLLOUT),
      "TC48: poll write wakeup");

CHECK(pthread_join(thread, NULL) == 0,
      "TC48: join reader");

CHECK(read(rd, result, CAPACITY) == 64,
      "TC48: drain remaining data");

/* TC49: Poll HUP wakeup. */
pfd.fd = rd;
pfd.events = POLLIN;
pfd.revents = 0;

CHECK(poll(&pfd, 1, 0) == 0,
      "TC49: initially no events");

CHECK(pthread_create(&thread, NULL,
                     delayed_close, &wr) == 0,
      "TC49: create delayed close");

CHECK(poll(&pfd, 1, 5000) == 1 &&
      (pfd.revents & POLLHUP),
      "TC49: poll HUP wakeup");

CHECK(pthread_join(thread, NULL) == 0,
      "TC49: join thread");

CHECK(read(rd, result, 1) == 0,
      "TC49: EOF after wakeup");

/* TC50: POLLIN and POLLHUP simultaneously. */
wr = open(DEVICE, O_WRONLY | O_NONBLOCK);
CHECK(wr >= 0, "TC50: reopen writer");

CHECK(write(wr, "HELLO", 5) == 5,
      "TC50: prepare data");

CHECK(close(wr) == 0,
      "TC50: close writer with pending data");

events = get_events(rd, POLLIN);

CHECK((events & (POLLIN | POLLHUP)) ==
      (POLLIN | POLLHUP),
      "TC50: POLLIN and POLLHUP together");

CHECK(read(rd, result, 5) == 5 &&
      memcmp(result, "HELLO", 5) == 0,
      "TC50: drain pending data");

CHECK(read(rd, result, 1) == 0,
      "TC50: EOF after draining");
    close(rd);

    printf("===== ALL POLL TESTS PASS =====\n");

    return EXIT_SUCCESS;
}
