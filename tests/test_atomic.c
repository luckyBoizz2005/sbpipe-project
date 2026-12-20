
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

#define DEVICE "/dev/sbpipe0"
#define WRITERS 4
#define RECORD_SIZE 64
#define RECORDS 16
#define TOTAL_RECORDS (WRITERS * RECORDS)
#define TOTAL_BYTES (TOTAL_RECORDS * RECORD_SIZE)

static pthread_barrier_t barrier;

static void *writer(void *arg)
{
    int id = *(int *)arg;
    char record[RECORD_SIZE];
    int fd;
    int i;

    fd = open(DEVICE, O_WRONLY);
    if (fd < 0) {
        perror("open");
        exit(EXIT_FAILURE);
    }

    memset(record, 'A' + id, sizeof(record));

    /* Start all writers at approximately the same time. */
    pthread_barrier_wait(&barrier);

    for (i = 0; i < RECORDS; i++) {
        ssize_t n = write(fd, record, sizeof(record));

        if (n != sizeof(record)) {
            fprintf(stderr, "FAIL: writer %d, write=%zd\n",
                    id, n);
            exit(EXIT_FAILURE);
        }
    }

    close(fd);
    return NULL;
}

int main(void)
{
    pthread_t threads[WRITERS];
    int ids[WRITERS];
    int records[WRITERS] = {0};
    char data[TOTAL_BYTES];
    size_t received = 0;
    int fd;
    int i, j;

    if (pthread_barrier_init(&barrier, NULL, WRITERS) != 0)
        return EXIT_FAILURE;

    for (i = 0; i < WRITERS; i++) {
        ids[i] = i;

        if (pthread_create(&threads[i], NULL,
                           writer, &ids[i]) != 0)
            return EXIT_FAILURE;
    }

    for (i = 0; i < WRITERS; i++) {
        if (pthread_join(threads[i], NULL) != 0)
            return EXIT_FAILURE;
    }

    pthread_barrier_destroy(&barrier);

    fd = open(DEVICE, O_RDONLY);
    if (fd < 0) {
        perror("open");
        return EXIT_FAILURE;
    }

    /* Read all records from the ring buffer. */
    while (received < TOTAL_BYTES) {
        ssize_t n = read(fd, data + received,
                         TOTAL_BYTES - received);

        if (n < 0) {
            perror("read");
            close(fd);
            return EXIT_FAILURE;
        }

        if (n == 0)
            break;

        received += n;
    }

    if (received != TOTAL_BYTES) {
        fprintf(stderr, "FAIL: expected %d bytes, got %zu\n",
                TOTAL_BYTES, received);
        close(fd);
        return EXIT_FAILURE;
    }

    /* Verify that every 64-byte record is intact. */
    for (i = 0; i < TOTAL_BYTES; i += RECORD_SIZE) {
        char value = data[i];
        int id = value - 'A';

        if (id < 0 || id >= WRITERS) {
            fprintf(stderr, "FAIL: invalid data\n");
            close(fd);
            return EXIT_FAILURE;
        }

        for (j = 0; j < RECORD_SIZE; j++) {
            if (data[i + j] != value) {
                fprintf(stderr, "FAIL: interleaved record\n");
                close(fd);
                return EXIT_FAILURE;
            }
        }

        records[id]++;
    }

    for (i = 0; i < WRITERS; i++) {
        printf("Writer %c: %d/%d records\n",
               'A' + i, records[i], RECORDS);

        if (records[i] != RECORDS) {
            fprintf(stderr, "FAIL: incorrect record count\n");
            close(fd);
            return EXIT_FAILURE;
        }
    }

    
    /* Verify that the buffer contains no extra data. */
    if (read(fd, data, 1) != 0) {
        fprintf(stderr, "FAIL: buffer not empty\n");
        close(fd);
        return EXIT_FAILURE;
    }

    close(fd);

    printf("Total bytes: %zu/%d\n", received, TOTAL_BYTES);
    printf("PASS: concurrent atomic writes\n");

    return EXIT_SUCCESS;
}
