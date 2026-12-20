
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <pthread.h>
#include <fcntl.h>
#include <unistd.h>

#define DEVICE "/dev/sbpipe0"
#define READERS 4
#define RECORDS 1024

static pthread_barrier_t barrier;

/* Each reader has its own result array. */
static unsigned int seen[READERS][RECORDS];

static void *reader(void *arg)
{
    int id = *(int *)arg;
    uint32_t value;
    ssize_t n;
    int fd;

    fd = open(DEVICE, O_RDONLY);
    if (fd < 0) {
        perror("open");
        exit(EXIT_FAILURE);
    }

    pthread_barrier_wait(&barrier);

    while (1) {
        n = read(fd, &value, sizeof(value));

        if (n == 0)
            break;

        if (n != sizeof(value)) {
            fprintf(stderr, "FAIL: invalid read size %zd\n", n);
            exit(EXIT_FAILURE);
        }

        if (value >= RECORDS) {
            fprintf(stderr, "FAIL: invalid record\n");
            exit(EXIT_FAILURE);
        }

        seen[id][value]++;
    }

    close(fd);
    return NULL;
}

int main(void)
{
    pthread_t threads[READERS];
    int ids[READERS];
    uint32_t data[RECORDS];
    unsigned int total = 0;
    int fd;
    int i, j;

    /* Prepare unique sequence numbers. */
    for (i = 0; i < RECORDS; i++)
        data[i] = i;

    fd = open(DEVICE, O_WRONLY);
    if (fd < 0) {
        perror("open");
        return EXIT_FAILURE;
    }

    if (write(fd, data, sizeof(data)) != sizeof(data)) {
        fprintf(stderr, "FAIL: initial write\n");
        close(fd);
        return EXIT_FAILURE;
    }

    close(fd);

    if (pthread_barrier_init(&barrier, NULL, READERS) != 0)
        return EXIT_FAILURE;

    for (i = 0; i < READERS; i++) {
        ids[i] = i;

        if (pthread_create(&threads[i], NULL,
                           reader, &ids[i]) != 0)
            return EXIT_FAILURE;
    }

    for (i = 0; i < READERS; i++) {
        if (pthread_join(threads[i], NULL) != 0)
            return EXIT_FAILURE;
    }

    pthread_barrier_destroy(&barrier);

    /* Verify every record was read exactly once. */
    for (i = 0; i < RECORDS; i++) {
        unsigned int occurrences = 0;

        for (j = 0; j < READERS; j++)
            occurrences += seen[j][i];

        if (occurrences != 1) {
            fprintf(stderr,
                    "FAIL: record %d appeared %u times\n",
                    i, occurrences);
            return EXIT_FAILURE;
        }

        total += occurrences;
    }

    for (i = 0; i < READERS; i++) {
        unsigned int count = 0;

        for (j = 0; j < RECORDS; j++)
            count += seen[i][j];

        printf("Reader %d: %u records\n", i, count);
    }

    printf("Total records: %u/%d\n", total, RECORDS);
    printf("PASS: concurrent readers\n");

    return EXIT_SUCCESS;
}
