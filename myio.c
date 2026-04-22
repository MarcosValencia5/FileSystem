#define _GNU_SOURCE

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h> 

#define BLOCK_SIZE 4096

static void create_file(const char *filename, long file_size) {
    int fd = open(filename, O_WRONLY | O_CREAT | O_TRUNC,
                  S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP | S_IROTH);
    if (fd < 0) { perror("open"); exit(1); }
    char buf[BLOCK_SIZE];
    memset(buf, 0, sizeof(buf));
    for (long i = 0; i < file_size; i++) {
        if (write(fd, buf, BLOCK_SIZE) != BLOCK_SIZE) {
            perror("write");
            close(fd);
            exit(1);
        }
    }
    fsync(fd);
    close(fd);
}
static double time_differnce(const struct timespec *start, const struct timespec *end) {
    return (double)(end->tv_sec - start->tv_sec) * 1000000.0 +
           (double)(end->tv_nsec - start->tv_nsec) / 1000.0;
}

static int compare_doubles(const void *a, const void *b) {
    double da = *(const double *)a, db = *(const double *)b;
    return (da > db) - (da < db);
}
 
static void random_io(const char *filename, long io_size, long samples) {
    int fd = open(filename, O_RDONLY | O_DIRECT);
    if (fd < 0) { perror("open"); exit(1); }
    struct stat st;

    if (fstat(fd, &st) < 0) {
        perror("fstat");
        close(fd);
        exit(1);
    }
    off_t file_bytes = st.st_size;
    if (file_bytes < io_size) {
        fprintf(stderr, "Error: file too small\n");
        close(fd);
        exit(1);
    }
    long num_blocks = (long)((file_bytes - io_size) / BLOCK_SIZE) + 1;
    void *buf_ptr = NULL;
    if (posix_memalign(&buf_ptr, BLOCK_SIZE, io_size) != 0) {
        perror("posix_memalign");
        close(fd);
        exit(1);
    }
 
    double *latencies = malloc(samples * sizeof(double));
    if (!latencies) {
        perror("malloc");
        free(buf_ptr);
        close(fd);
        exit(1);
    }

    srandom((unsigned)time(NULL));
    struct timespec start, end;
    for (long i = 0; i < samples; i++) {
        off_t offset = (off_t)(random() % num_blocks) * BLOCK_SIZE;
        clock_gettime(CLOCK_MONOTONIC_RAW, &start);
        ssize_t n = pread(fd, buf_ptr, io_size, offset);
        clock_gettime(CLOCK_MONOTONIC_RAW, &end);
        if (n != io_size) {
            fprintf(stderr, "pread failed\n");
            free(buf_ptr);
            free(latencies);
            close(fd);
            exit(1);
        }
        latencies[i] = time_differnce(&start, &end);
    }
    close(fd);
    qsort(latencies, samples, sizeof(double), compare_doubles);
    double median = (samples % 2) ? latencies[samples / 2]
                    : (latencies[samples / 2 - 1] + latencies[samples / 2]) / 2.0;
    printf("%.2f\n", median);
    free(buf_ptr);
    free(latencies);
}
 
int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "How to use this program:\n%s 1 filename file_size\n%s 2 filename io_size samples\n",
                argv[0], argv[0]);
        return 1;
    }
 
    int mode = atoi(argv[1]);
    if (mode == 1) {
        if (argc != 4) {
            fprintf(stderr, "Mode 1 should have 4 arguments:\nExample: ./myio 1 filename file_size\n");
            return 1;
        }
        create_file(argv[2], atol(argv[3]));
    } else if (mode == 2) {
        if (argc != 5) {
            fprintf(stderr, "Mode 2 should have 5 arguments:\nExample: ./myio 2 filename io_size samples\n");
            return 1;
        }
        random_io(argv[2], atol(argv[3]), atol(argv[4]));
    } else {
        fprintf(stderr, "Invalid mode\n");
        return 1;
    }
    return 0;
}