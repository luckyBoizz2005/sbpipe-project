
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <pthread.h>
#include <stdatomic.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>

#define DEVICE "/dev/sbpipe0"
#define WRITERS 4
#define READERS 4
#define RECORD_SIZE 64
#define DURATION 60
#define MAX_RECORDS 10000000U

struct record {
    uint32_t writer_id;
    uint32_t sequence;
    unsigned char payload[56];
};

_Static_assert(sizeof(struct record) == RECORD_SIZE,
               "Record must be 64 bytes");

static atomic_int stop = 0;

static pthread_barrier_t barrier;
static pthread_mutex_t verify_lock = PTHREAD_MUTEX_INITIALIZER;

static uint32_t written[WRITERS];
static unsigned char *seen[WRITERS];

static uint64_t total_read;
static uint64_t duplicates;
static uint64_t corrupted;

static int writer_fds[WRITERS];
static int reader_fds[READERS];

static void fatal(const char *message)
{
    fprintf(stderr, "FAIL: %s\n", message);
    exit(EXIT_FAILURE);
}

/* Generate deterministic data for each record. */
static unsigned char pattern(uint32_t id,
                             uint32_t seq,
                             unsigned int index)
{
    return (unsigned char)(id * 37U + seq * 13U + index);
}

static void *writer(void *arg)
{
    int id = *(int *)arg;
    int fd = writer_fds[id];
    struct record rec;
    uint32_t seq = 0;
    unsigned int i;
    ssize_t n;

    pthread_barrier_wait(&barrier);

    while (!atomic_load(&stop)) {

        if (seq >= MAX_RECORDS)
            fatal("sequence limit exceeded");

        rec.writer_id = id;
        rec.sequence = seq;

        for (i = 0; i < sizeof(rec.payload); i++)
            rec.payload[i] = pattern(id, seq, i);

        do {
            n = write(fd, &rec, sizeof(rec));
        } while (n < 0 && errno == EINTR);

        if (n != sizeof(rec))
            fatal("atomic write failed");

        seq++;
    }

    written[id] = seq;

    close(fd);

    return NULL;
}

static void *reader(void *arg)
{
    int id = *(int *)arg;
    int fd = reader_fds[id];
    struct record rec;
    unsigned int i;
    ssize_t n;
    int valid;

    pthread_barrier_wait(&barrier);

    while (1) {

        do {
            n = read(fd, &rec, sizeof(rec));
        } while (n < 0 && errno == EINTR);

        if (n == 0)
            break;

        if (n != sizeof(rec))
            fatal("invalid record size");

        valid = 1;

        if (rec.writer_id >= WRITERS ||
            rec.sequence >= MAX_RECORDS) {
            valid = 0;
        }

        if (valid) {
            for (i = 0; i < sizeof(rec.payload); i++) {
                if (rec.payload[i] !=
                    pattern(rec.writer_id,
                            rec.sequence, i)) {
                    valid = 0;
                    break;
                }
            }
        }

        /* Protect the shared verification data. */
        pthread_mutex_lock(&verify_lock);

        total_read++;

        if (!valid) {
            corrupted++;
        } else if (seen[rec.writer_id][rec.sequence]) {
            duplicates++;
        } else {
            seen[rec.writer_id][rec.sequence] = 1;
        }

        pthread_mutex_unlock(&verify_lock);
    }

    close(fd);

    return NULL;
}

int main(void)
{
    pthread_t writers[WRITERS];
    pthread_t readers[READERS];

    int writer_ids[WRITERS];
    int reader_ids[READERS];

    uint64_t total_written = 0;
    uint64_t missing = 0;
    uint64_t unexpected = 0;

    struct timespec start, end, deadline;
    double elapsed;

    int i;
    uint32_t j;

    /* Open all writers before starting readers. */
    for (i = 0; i < WRITERS; i++) {
        seen[i] = calloc(MAX_RECORDS, 1);
        if (!seen[i])
            fatal("calloc failed");

        writer_fds[i] = open(DEVICE, O_WRONLY);
        if (writer_fds[i] < 0)
            fatal("open writer failed");
    }

    for (i = 0; i < READERS; i++) {
        reader_fds[i] = open(DEVICE, O_RDONLY);
        if (reader_fds[i] < 0)
            fatal("open reader failed");
    }

    if (pthread_barrier_init(&barrier, NULL,
                            WRITERS + READERS + 1) != 0)
        fatal("barrier init failed");

    for (i = 0; i < WRITERS; i++) {
        writer_ids[i] = i;

        if (pthread_create(&writers[i], NULL,
                           writer, &writer_ids[i]) != 0)
            fatal("create writer failed");
    }

    for (i = 0; i < READERS; i++) {
        reader_ids[i] = i;

        if (pthread_create(&readers[i], NULL,
                           reader, &reader_ids[i]) != 0)
            fatal("create reader failed");
    }

    printf("===== STRESS TEST START =====\n");
    printf("Writers: %d\n", WRITERS);
    printf("Readers: %d\n", READERS);
    printf("Duration: %d seconds\n", DURATION);
    fflush(stdout);

    pthread_barrier_wait(&barrier);

    clock_gettime(CLOCK_MONOTONIC, &start);

    deadline = start;
    deadline.tv_sec += DURATION;

    /* Run for at least 60 seconds. */
    for (i = 10; i <= DURATION; i += 10) {
        struct timespec next = start;
        int rc;

        next.tv_sec += i;

        do {
            rc = clock_nanosleep(CLOCK_MONOTONIC,
                                 TIMER_ABSTIME,
                                 &next, NULL);
        } while (rc == EINTR);

        if (rc != 0)
            fatal("clock_nanosleep failed");

        printf("Running: %d/%d seconds\n",
               i, DURATION);
        fflush(stdout);
    }

    clock_gettime(CLOCK_MONOTONIC, &end);

    atomic_store(&stop, 1);

    /* Wait until all writers close their descriptors. */
    for (i = 0; i < WRITERS; i++) {
        if (pthread_join(writers[i], NULL) != 0)
            fatal("join writer failed");
    }

    /* Readers drain the buffer and receive EOF. */
    for (i = 0; i < READERS; i++) {
        if (pthread_join(readers[i], NULL) != 0)
            fatal("join reader failed");
    }

    elapsed = (end.tv_sec - start.tv_sec) +
              (end.tv_nsec - start.tv_nsec) / 1e9;

    /* Verify every successfully written sequence. */
    for (i = 0; i < WRITERS; i++) {

        total_written += written[i];

        printf("Writer %d: %u records\n",
               i, written[i]);

        for (j = 0; j < written[i]; j++) {
            if (!seen[i][j])
                missing++;
        }

        for (j = written[i]; j < MAX_RECORDS; j++) {
            if (seen[i][j])
                unexpected++;
        }

        free(seen[i]);
    }

    pthread_barrier_destroy(&barrier);
    pthread_mutex_destroy(&verify_lock);

    printf("\n===== STRESS TEST RESULTS =====\n");
    printf("Elapsed: %.3f seconds\n", elapsed);

    printf("Written records: %llu\n",
           (unsigned long long)total_written);

    printf("Read records: %llu\n",
           (unsigned long long)total_read);

    printf("Written bytes: %llu\n",
           (unsigned long long)
           (total_written * RECORD_SIZE));

    printf("Missing: %llu\n",
           (unsigned long long)missing);

    printf("Duplicates: %llu\n",
           (unsigned long long)duplicates);

    printf("Corrupted: %llu\n",
           (unsigned long long)corrupted);

    printf("Unexpected: %llu\n",
           (unsigned long long)unexpected);

    if (elapsed < DURATION ||
        total_written == 0 ||
        total_written != total_read ||
        missing != 0 ||
        duplicates != 0 ||
        corrupted != 0 ||
        unexpected != 0) {

        printf("===== STRESS TEST FAIL =====\n");

        return EXIT_FAILURE;
    }

    printf("===== TC45: STRESS TEST PASS =====\n");

    return EXIT_SUCCESS;
}
