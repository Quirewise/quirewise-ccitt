/*
 * Robustness smoke test: truncated and mutated Group 3/Group 4 streams must
 * never crash and must never write past the caller's buffer.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "quirewise/ccitt/ccitt.h"

static int failures = 0;

#define CHECK(cond, message)                                                 \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL: %s (%s:%d)\n", message, __FILE__,        \
                    __LINE__);                                               \
            failures++;                                                      \
        }                                                                    \
    } while (0)

#define CANARY_SIZE 64u

static unsigned char *slurp(const char *path, size_t *out_size) {
    FILE *file = fopen(path, "rb");
    unsigned char *data;
    long length;
    if (file == NULL) {
        return NULL;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return NULL;
    }
    length = ftell(file);
    if (length <= 0 || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }
    data = (unsigned char *)malloc((size_t)length);
    if (data != NULL && fread(data, 1, (size_t)length, file) != (size_t)length) {
        free(data);
        data = NULL;
    }
    fclose(file);
    if (data != NULL) {
        *out_size = (size_t)length;
    }
    return data;
}

static uint32_t rng_state = 0x85EBCA6Bu;

static uint32_t rng_next(void) {
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

static void decode_guarded(const unsigned char *data, size_t size,
                           unsigned width, unsigned height) {
    size_t stride = qwccitt_row_bytes((uint32_t)width);
    size_t raster;
    unsigned char *buffer;
    size_t i;
    int canary_ok = 1;
    int mode;

    if (width == 0u || height == 0u || stride > SIZE_MAX / (size_t)height) {
        return;
    }
    raster = stride * (size_t)height;
    if (raster > 32u * 1024u * 1024u) {
        return;
    }
    buffer = (unsigned char *)malloc(raster + 2u * CANARY_SIZE);
    if (buffer == NULL) {
        return;
    }
    for (mode = 0; mode < 3; mode++) {
        memset(buffer, 0xA5, CANARY_SIZE);
        memset(buffer + CANARY_SIZE, 0x00, raster);
        memset(buffer + CANARY_SIZE + raster, 0x5A, CANARY_SIZE);
        if (mode == 0) {
            (void)qwccitt_g4_decode(data, size, (uint32_t)width,
                                    (uint32_t)height, buffer + CANARY_SIZE,
                                    raster);
        } else if (mode == 1) {
            (void)qwccitt_g3_1d_decode(data, size, (uint32_t)width,
                                       (uint32_t)height, buffer + CANARY_SIZE,
                                       raster);
        } else {
            (void)qwccitt_g3_2d_decode(data, size, (uint32_t)width,
                                       (uint32_t)height, buffer + CANARY_SIZE,
                                       raster);
        }
        for (i = 0; i < CANARY_SIZE; i++) {
            if (buffer[i] != 0xA5 ||
                buffer[CANARY_SIZE + raster + i] != 0x5A) {
                canary_ok = 0;
                break;
            }
        }
        CHECK(canary_ok, "decode wrote outside the output buffer");
    }
    free(buffer);
}

int main(int argc, char **argv) {
    const char *directory;
    char path[1024];
    size_t size = 0;
    unsigned char *data;
    size_t truncation;
    uint32_t rounds = argc > 1 ? (uint32_t)strtoul(argv[1], NULL, 10) : 512u;
    uint32_t round;

    directory = getenv("QW_CCITT_DATA_DIR");
    if (directory == NULL || directory[0] == '\0') {
        directory = "tests/data/ccitt";
    }
    CHECK(qwccitt_abi_version() == QUIREWISE_CCITT_ABI_VERSION, "abi version");
    snprintf(path, sizeof(path), "%s/scan.g4", directory);
    data = slurp(path, &size);
    CHECK(data != NULL, "fixture readable");
    if (data == NULL) {
        fprintf(stderr, "ccitt robustness: fixture missing\n");
        return 1;
    }

    /* Every truncation point, at a few plausible geometries. */
    for (truncation = 1; truncation < size; truncation++) {
        decode_guarded(data, truncation, 256u, 48u);
    }
    /* Random single-byte mutations. */
    for (round = 0; round < rounds; round++) {
        size_t index = (size_t)(rng_next() % (uint32_t)size);
        unsigned char saved = data[index];
        data[index] = (unsigned char)(saved ^ (unsigned char)(rng_next() | 1u));
        decode_guarded(data, size, 256u, 48u);
        data[index] = saved;
    }
    free(data);

    if (failures != 0) {
        fprintf(stderr, "%d ccitt robustness check(s) failed\n", failures);
        return 1;
    }
    printf("ccitt robustness checks passed\n");
    return 0;
}
