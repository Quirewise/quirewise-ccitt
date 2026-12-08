/*
 * ccitt: a small command line front end for the standalone CCITT codec.
 *
 *   ccitt encode <in.pbm> <out.g4|out.g3|out.g3-2d>
 *   ccitt decode <in.g4> <out.pbm> --size WxH [--mode g4|g3|g3-2d]
 *   ccitt --version
 *
 * Group 3 and Group 4 streams carry no dimensions, so decoding takes them
 * explicitly (the same way TIFF/PDF carry them out of band).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "quirewise/ccitt/ccitt.h"

enum {
    CCITT_EXIT_OK = 0,
    CCITT_EXIT_USAGE = 2,
    CCITT_EXIT_FORMAT = 4,
    CCITT_EXIT_IO = 5,
    CCITT_EXIT_RESOURCE = 6
};

typedef enum {
    CCITT_MODE_G4 = 0,
    CCITT_MODE_G3_1D = 1,
    CCITT_MODE_G3_2D = 2
} CcittMode;

static unsigned char *read_all(const char *path, size_t *out_size) {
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

static QwStatus write_all(const char *path, const void *data, size_t size) {
    FILE *file = fopen(path, "wb");
    int written;
    if (file == NULL) {
        return QW_STATUS_ERR_IO;
    }
    written = fwrite(data, 1, size, file) == size;
    if (fclose(file) != 0) {
        written = 0;
    }
    return written ? QW_STATUS_OK : QW_STATUS_ERR_IO;
}

static const unsigned char *pbm_skip(const unsigned char *cursor,
                                     const unsigned char *end) {
    while (cursor < end) {
        if (*cursor == '#') {
            while (cursor < end && *cursor != '\n') {
                cursor++;
            }
        } else if (*cursor == ' ' || *cursor == '\t' || *cursor == '\r' ||
                   *cursor == '\n') {
            cursor++;
        } else {
            break;
        }
    }
    return cursor;
}

static const unsigned char *pbm_number(const unsigned char *cursor,
                                       const unsigned char *end,
                                       unsigned *out) {
    unsigned value = 0;
    int digits = 0;
    cursor = pbm_skip(cursor, end);
    while (cursor < end && *cursor >= '0' && *cursor <= '9') {
        value = value * 10u + (unsigned)(*cursor - '0');
        cursor++;
        digits++;
    }
    if (!digits) {
        return NULL;
    }
    *out = value;
    return cursor;
}

/* Fax coding stores the complement of the displayed pixels when the container
 * uses MinIsBlack (TIFF) or BlackIs1 false (PDF).  --invert flips the bitmap on
 * the way in or out so a PBM with 1 = black can be compared directly. */
static void invert_bits(uint8_t *bits, size_t size) {
    size_t i;
    for (i = 0; i < size; i++) {
        bits[i] = (uint8_t)(bits[i] ^ 0xFFu);
    }
}

static CcittMode mode_from_name(const char *name) {
    if (strcmp(name, "g3") == 0 || strcmp(name, "g3-1d") == 0) {
        return CCITT_MODE_G3_1D;
    }
    if (strcmp(name, "g3-2d") == 0) {
        return CCITT_MODE_G3_2D;
    }
    return CCITT_MODE_G4;
}

static size_t encode_bound(CcittMode mode, uint32_t width, uint32_t height) {
    switch (mode) {
    case CCITT_MODE_G3_1D:
        return qwccitt_g3_1d_bound(width, height);
    case CCITT_MODE_G3_2D:
        return qwccitt_g3_2d_bound(width, height);
    default:
        return qwccitt_g4_bound(width, height);
    }
}

static QwStatus encode_with(CcittMode mode, const uint8_t *bits, size_t bits_size,
                       uint32_t width, uint32_t height, uint8_t *out,
                       size_t capacity, size_t *out_size) {
    switch (mode) {
    case CCITT_MODE_G3_1D:
        return qwccitt_g3_1d_encode(bits, bits_size, width, height, out,
                                    capacity, out_size);
    case CCITT_MODE_G3_2D:
        return qwccitt_g3_2d_encode(bits, bits_size, width, height, out,
                                    capacity, out_size);
    default:
        return qwccitt_g4_encode(bits, bits_size, width, height, out, capacity,
                                 out_size);
    }
}

static QwStatus decode_with(CcittMode mode, const uint8_t *data, size_t size,
                       uint32_t width, uint32_t height, uint8_t *out,
                       size_t capacity) {
    switch (mode) {
    case CCITT_MODE_G3_1D:
        return qwccitt_g3_1d_decode(data, size, width, height, out, capacity);
    case CCITT_MODE_G3_2D:
        return qwccitt_g3_2d_decode(data, size, width, height, out, capacity);
    default:
        return qwccitt_g4_decode(data, size, width, height, out, capacity);
    }
}

static int encode_command(const char *input, const char *output,
                          CcittMode mode, int invert) {
    size_t size = 0;
    unsigned char *data = read_all(input, &size);
    const unsigned char *cursor;
    const unsigned char *end;
    const unsigned char *raster;
    unsigned width = 0;
    unsigned height = 0;
    size_t stride;
    size_t bound;
    unsigned char *encoded;
    size_t encoded_size = 0;
    QwStatus ok;

    if (data == NULL) {
        fprintf(stderr, "ccitt: cannot read %s\n", input);
        return CCITT_EXIT_IO;
    }
    end = data + size;
    cursor = data;
    if (size < 2 || cursor[0] != 'P' || cursor[1] != '4') {
        fprintf(stderr, "ccitt: %s is not a binary PBM (P4)\n", input);
        free(data);
        return CCITT_EXIT_FORMAT;
    }
    cursor += 2;
    cursor = pbm_number(cursor, end, &width);
    if (cursor == NULL) {
        free(data);
        return CCITT_EXIT_FORMAT;
    }
    cursor = pbm_number(cursor, end, &height);
    if (cursor == NULL || cursor >= end || width == 0u || height == 0u) {
        free(data);
        return CCITT_EXIT_FORMAT;
    }
    cursor++;
    raster = cursor;
    stride = qwccitt_row_bytes((uint32_t)width);
    if (stride > SIZE_MAX / (size_t)height ||
        (size_t)(end - raster) < stride * (size_t)height) {
        fprintf(stderr, "ccitt: truncated PBM raster in %s\n", input);
        free(data);
        return CCITT_EXIT_FORMAT;
    }
    if (invert) {
        invert_bits((uint8_t *)raster, stride * (size_t)height);
    }
    bound = encode_bound(mode, (uint32_t)width, (uint32_t)height);
    encoded = (unsigned char *)malloc(bound);
    if (encoded == NULL) {
        free(data);
        return CCITT_EXIT_RESOURCE;
    }
    ok = encode_with(mode, raster, stride * (size_t)height, (uint32_t)width,
                     (uint32_t)height, encoded, bound, &encoded_size);
    free(data);
    if (ok != QW_STATUS_OK) {
        fprintf(stderr, "ccitt: cannot encode %s\n", input);
        free(encoded);
        return CCITT_EXIT_FORMAT;
    }
    ok = write_all(output, encoded, encoded_size);
    free(encoded);
    if (ok != QW_STATUS_OK) {
        fprintf(stderr, "ccitt: cannot write %s\n", output);
        return CCITT_EXIT_IO;
    }
    return CCITT_EXIT_OK;
}

static int decode_command(const char *input, const char *output,
                          unsigned width, unsigned height, CcittMode mode,
                          int invert) {
    size_t size = 0;
    unsigned char *data = read_all(input, &size);
    size_t stride;
    unsigned char *bits;
    char header[64];
    size_t header_size;
    QwStatus ok;

    if (data == NULL) {
        fprintf(stderr, "ccitt: cannot read %s\n", input);
        return CCITT_EXIT_IO;
    }
    if (width == 0u || height == 0u) {
        fprintf(stderr, "ccitt: --size WxH is required for decoding\n");
        free(data);
        return CCITT_EXIT_USAGE;
    }
    stride = qwccitt_row_bytes((uint32_t)width);
    bits = (unsigned char *)malloc(stride * (size_t)height);
    if (bits == NULL) {
        free(data);
        return CCITT_EXIT_RESOURCE;
    }
    ok = decode_with(mode, data, size, (uint32_t)width, (uint32_t)height, bits,
                     stride * (size_t)height);
    free(data);
    if (ok != QW_STATUS_OK) {
        fprintf(stderr, "ccitt: cannot decode %s\n", input);
        free(bits);
        return CCITT_EXIT_FORMAT;
    }
    if (invert) {
        invert_bits(bits, stride * (size_t)height);
    }
    header_size = (size_t)snprintf(header, sizeof(header), "P4\n%u %u\n", width,
                                   height);
    {
        size_t total = header_size + stride * (size_t)height;
        unsigned char *pbm = (unsigned char *)malloc(total);
        if (pbm == NULL) {
            free(bits);
            return CCITT_EXIT_RESOURCE;
        }
        memcpy(pbm, header, header_size);
        memcpy(pbm + header_size, bits, stride * (size_t)height);
        ok = write_all(output, pbm, total);
        free(pbm);
    }
    free(bits);
    if (ok != QW_STATUS_OK) {
        fprintf(stderr, "ccitt: cannot write %s\n", output);
        return CCITT_EXIT_IO;
    }
    return CCITT_EXIT_OK;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr,
                "usage: ccitt encode <in.pbm> <out.g4> [--mode g4|g3|g3-2d] [--invert]\n"
                "       ccitt decode <in.g4> <out.pbm> --size WxH "
                "[--mode g4|g3|g3-2d] [--invert]\n"
                "       ccitt --version\n");
        return CCITT_EXIT_USAGE;
    }
    if (strcmp(argv[1], "--version") == 0) {
        printf("ccitt 0.9.0 (abi %u)\n", (unsigned)qwccitt_abi_version());
        return CCITT_EXIT_OK;
    }
    if (strcmp(argv[1], "encode") == 0 || strcmp(argv[1], "decode") == 0) {
        const char *command = argv[1];
        const char *input;
        const char *output;
        CcittMode mode = CCITT_MODE_G4;
        int invert = 0;
        unsigned width = 0;
        unsigned height = 0;
        int index;
        if (argc < 4) {
            fprintf(stderr, "ccitt: %s needs an input and an output\n",
                    command);
            return CCITT_EXIT_USAGE;
        }
        input = argv[2];
        output = argv[3];
        for (index = 4; index < argc; index++) {
            if (strcmp(argv[index], "--mode") == 0 && index + 1 < argc) {
                mode = mode_from_name(argv[++index]);
            } else if (strcmp(argv[index], "--size") == 0 && index + 1 < argc) {
                const char *value = argv[++index];
                const char *sep = strchr(value, 'x');
                if (sep == NULL) {
                    fprintf(stderr, "ccitt: --size expects WxH\n");
                    return CCITT_EXIT_USAGE;
                }
                width = (unsigned)strtoul(value, NULL, 10);
                height = (unsigned)strtoul(sep + 1, NULL, 10);
            } else if (strcmp(argv[index], "--invert") == 0) {
                invert = 1;
            } else {
                fprintf(stderr, "ccitt: unknown option %s\n", argv[index]);
                return CCITT_EXIT_USAGE;
            }
        }
        if (strcmp(command, "encode") == 0) {
            return encode_command(input, output, mode, invert);
        }
        return decode_command(input, output, width, height, mode, invert);
    }
    fprintf(stderr, "ccitt: unknown command\n");
    return CCITT_EXIT_USAGE;
}
