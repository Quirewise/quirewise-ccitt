/* CCITT Group 4 / Group 3 one-dimensional codec tests. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "quirewise/ccitt/ccitt.h"

/* Fixture directory, supplied by CTest (see CMakeLists.txt). */
static const char *data_dir(void) {
    const char *env = getenv("QW_CCITT_DATA_DIR");
    return env != NULL && env[0] != '\0' ? env : "tests/data/ccitt";
}

static void fixture_path(char *out, size_t capacity, const char *name) {
    snprintf(out, capacity, "%s/%s", data_dir(), name);
}

static int failures;

static void check(int condition, const char *message) {
    if (!condition) {
        failures++;
        fprintf(stderr, "ccitt_test: %s\n", message);
    }
}

static unsigned char *read_file(const char *path, size_t *size) {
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
    if (length < 0 || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }
    data = (unsigned char *)malloc((size_t)length + 1u);
    if (data == NULL) {
        fclose(file);
        return NULL;
    }
    if (fread(data, 1, (size_t)length, file) != (size_t)length) {
        free(data);
        fclose(file);
        return NULL;
    }
    fclose(file);
    *size = (size_t)length;
    return data;
}

static void fill_pattern(unsigned char *bits, unsigned width, unsigned height,
                         int kind) {
    size_t stride = qwccitt_row_bytes(width);
    unsigned x;
    unsigned y;
    memset(bits, 0, stride * (size_t)height);
    for (y = 0; y < height; y++) {
        unsigned char *row = bits + (size_t)y * stride;
        for (x = 0; x < width; x++) {
            int black = 0;
            switch (kind) {
            case 0:
                black = 0;
                break;
            case 1:
                black = 1;
                break;
            case 2:
                black = (int)((x + y) & 1u);
                break;
            case 3:
                black = ((y / 3u) & 1u) != 0u;
                break;
            case 4:
                black = ((x / 5u) & 1u) != 0u;
                break;
            case 5:
                black = ((x + 2u * y) % 97u) < 6u;
                break;
            case 6:
                black = x < width / 3u;
                break;
            default:
                black = ((x * 1103515245u + y * 12345u) >> 7) & 1u;
                break;
            }
            if (black) {
                row[x >> 3] |= (unsigned char)(0x80u >> (x & 7u));
            }
        }
    }
}

static void roundtrip(unsigned width, unsigned height, int kind,
                      const char *label) {
    size_t stride = qwccitt_row_bytes(width);
    size_t bits_size = stride * (size_t)height;
    unsigned char *bits = (unsigned char *)calloc(1, bits_size);
    size_t bound = qwccitt_g4_bound(width, height);
    unsigned char *encoded = (unsigned char *)calloc(1, bound);
    unsigned char *decoded = (unsigned char *)calloc(1, bits_size);
    size_t encoded_size = 0;
    if (bits == NULL || encoded == NULL || decoded == NULL || bound == 0u) {
        failures++;
        fprintf(stderr, "ccitt_test: allocation failed for %s\n", label);
        free(bits);
        free(encoded);
        free(decoded);
        return;
    }
    fill_pattern(bits, width, height, kind);
    check(qwccitt_g4_encode(bits, bits_size, width, height, encoded, bound,
                                 &encoded_size) == QW_STATUS_OK,
          label);
    check(encoded_size > 0u, label);
    check(qwccitt_g4_decode(encoded, encoded_size, width, height, decoded,
                                 bits_size) == QW_STATUS_OK,
          label);
    check(memcmp(bits, decoded, bits_size) == 0, label);
    free(bits);
    free(encoded);
    free(decoded);
}

static void roundtrip_g3(unsigned width, unsigned height, int kind) {
    size_t stride = qwccitt_row_bytes(width);
    size_t bits_size = stride * (size_t)height;
    unsigned char *bits = (unsigned char *)calloc(1, bits_size);
    size_t bound = qwccitt_g3_1d_bound(width, height);
    unsigned char *encoded = (unsigned char *)calloc(1, bound);
    unsigned char *decoded = (unsigned char *)calloc(1, bits_size);
    size_t encoded_size = 0;
    if (bits == NULL || encoded == NULL || decoded == NULL) {
        failures++;
        fprintf(stderr, "ccitt_test: g3 allocation failed\n");
        free(bits);
        free(encoded);
        free(decoded);
        return;
    }
    fill_pattern(bits, width, height, kind);
    check(qwccitt_g3_1d_encode(bits, bits_size, width, height, encoded,
                                    bound, &encoded_size) == QW_STATUS_OK,
          "g3 encode");
    check(qwccitt_g3_1d_decode(encoded, encoded_size, width, height,
                                    decoded, bits_size) == QW_STATUS_OK,
          "g3 decode");
    check(memcmp(bits, decoded, bits_size) == 0, "g3 roundtrip");
    free(bits);
    free(encoded);
    free(decoded);
}

/*
 * libtiff stores TIFF Group 4 strips with fax polarity: a MinIsBlack sample is
 * inverted before the fax codec, so the decoded fax bitmap is the complement of
 * the PBM pixels the fixture generator wrote.
 */
static void test_external_fixture(void) {
    size_t g4_size = 0;
    size_t pbm_size = 0;
    char g4_path[1024];
    char pbm_path[1024];
    unsigned char *g4;
    unsigned char *pbm;
    fixture_path(g4_path, sizeof(g4_path), "scan.g4");
    fixture_path(pbm_path, sizeof(pbm_path), "scan.pbm");
    g4 = read_file(g4_path, &g4_size);
    pbm = read_file(pbm_path, &pbm_size);
    unsigned width = 0;
    unsigned height = 0;
    int consumed = 0;
    size_t offset = 0;
    size_t expected_size;
    unsigned char *decoded;
    check(g4 != NULL && pbm != NULL && g4_size > 0u,
          "external Group 4 fixture is readable");
    if (g4 == NULL || pbm == NULL) {
        free(g4);
        free(pbm);
        return;
    }
    check(pbm_size > 3u && memcmp(pbm, "P4", 2) == 0, "fixture is binary PBM");
    if (pbm_size > 3u && sscanf((const char *)pbm + 2, "%u %u%n", &width,
                                &height, &consumed) == 2) {
        offset = 2u + (size_t)consumed;
        while (offset < pbm_size &&
               (pbm[offset] == '\n' || pbm[offset] == '\r')) {
            offset++;
        }
    }
    check(width > 0u && height > 0u, "fixture header parses");
    expected_size = qwccitt_row_bytes(width) * (size_t)height;
    check(pbm_size - offset >= expected_size, "fixture PBM has pixels");
    decoded = (unsigned char *)calloc(1, expected_size);
    check(decoded != NULL, "fixture decode buffer");
    if (width == 0u || height == 0u || decoded == NULL) {
        free(decoded);
        free(g4);
        free(pbm);
        return;
    }
    {
        QwStatus ok = qwccitt_g4_decode(g4, g4_size, width, height, decoded,
                                        expected_size);
        check(ok == QW_STATUS_OK, "decodes Pillow-authored Group 4 stream");
        if (!ok) {
            /* Report how far decoding gets and the first mismatching row. */
            unsigned probe;
            size_t stride = qwccitt_row_bytes(width);
            for (probe = 1; probe <= height; probe++) {
                unsigned char *rows =
                    (unsigned char *)calloc(1, stride * (size_t)probe);
                int prefix_ok =
                    rows != NULL &&
                    qwccitt_g4_decode(g4, g4_size, width, probe, rows,
                                           stride * (size_t)probe) == QW_STATUS_OK;
                unsigned bad = 0;
                int found = 0;
                unsigned r;
                if (prefix_ok) {
                    for (r = 0; r < probe && !found; r++) {
                        size_t b;
                        for (b = 0; b < stride; b++) {
                            if (rows[(size_t)r * stride + b] !=
                                (unsigned char)~pbm[offset +
                                                    (size_t)r * stride + b]) {
                                bad = r;
                                found = 1;
                                break;
                            }
                        }
                    }
                }
                if (!prefix_ok || found) {
                    fprintf(stderr,
                            "ccitt_test: prefix=%u decodes=%d first_bad_row=%u\n",
                            probe, prefix_ok, bad);
                    if (prefix_ok && found) {
                        unsigned bit;
                        for (bit = 0; bit < width; bit++) {
                            int got = (rows[(size_t)bad * stride +
                                            (bit >> 3)] >>
                                       (7 - (bit & 7))) & 1;
                            int want =
                                ((unsigned char)~pbm[offset +
                                                     (size_t)bad * stride +
                                                     (bit >> 3)] >>
                                 (7 - (bit & 7))) & 1;
                            if (got != want) {
                                fprintf(stderr,
                                        "ccitt_test: first differing bit "
                                        "x=%u got=%d want=%d\n",
                                        bit, got, want);
                                break;
                            }
                        }
                    }
                    free(rows);
                    break;
                }
                free(rows);
            }
        }
    }
    free(decoded);
    free(g4);
    free(pbm);
}

static void roundtrip_g3_2d(unsigned width, unsigned height, int kind) {
    size_t stride = qwccitt_row_bytes(width);
    size_t bits_size = stride * (size_t)height;
    unsigned char *bits = (unsigned char *)calloc(1, bits_size);
    size_t bound = qwccitt_g3_2d_bound(width, height);
    unsigned char *encoded = (unsigned char *)calloc(1, bound);
    unsigned char *decoded = (unsigned char *)calloc(1, bits_size);
    size_t encoded_size = 0;
    if (bits == NULL || encoded == NULL || decoded == NULL) {
        failures++;
        fprintf(stderr, "ccitt_test: g3 2d allocation failed\n");
        free(bits);
        free(encoded);
        free(decoded);
        return;
    }
    fill_pattern(bits, width, height, kind);
    check(qwccitt_g3_2d_encode(bits, bits_size, width, height, encoded,
                                    bound, &encoded_size) == QW_STATUS_OK,
          "g3 2d encode");
    check(qwccitt_g3_2d_decode(encoded, encoded_size, width, height,
                                    decoded, bits_size) == QW_STATUS_OK,
          "g3 2d decode");
    check(memcmp(bits, decoded, bits_size) == 0, "g3 2d roundtrip");
    free(bits);
    free(encoded);
    free(decoded);
}

static void test_minimal_streams(void) {
    static const unsigned char white_bit[] = {0x80u};
    static const unsigned char black_bits[] = {0x26u, 0xA2u, 0x80u};
    unsigned char out[8];
    memset(out, 0xFF, sizeof(out));
    check(qwccitt_g4_decode(white_bit, sizeof(white_bit), 8u, 1u, out,
                                 sizeof(out)) == QW_STATUS_OK,
          "minimal white row decodes");
    check(out[0] == 0x00u, "minimal white row is white");
    memset(out, 0, sizeof(out));
    check(qwccitt_g4_decode(black_bits, sizeof(black_bits), 8u, 1u, out,
                                 sizeof(out)) == QW_STATUS_OK,
          "minimal black row decodes");
    check(out[0] == 0xFFu, "minimal black row is black");
}

static void test_rejects(void) {
    unsigned char out[16];
    static const unsigned char data[4] = {0xFFu, 0xFFu, 0xFFu, 0xFFu};
    check(qwccitt_g4_decode(data, sizeof(data), 40, 4, out, sizeof(out)) == QW_STATUS_OK ==
              0,
          "garbage stream is rejected");
    check(qwccitt_g4_decode(NULL, 0u, 0u, 0u, out, sizeof(out)) != QW_STATUS_OK,
          "zero dimensions are rejected");
    check(qwccitt_g4_encode(NULL, 0u, 8u, 8u, out, sizeof(out), NULL) != QW_STATUS_OK,
          "null encode arguments are rejected");
}

int main(void) {
    static const unsigned widths[] = {1u, 7u, 8u, 9u, 63u, 64u, 65u, 129u,
                                      320u};
    size_t i;
    int kind;
    for (i = 0; i < sizeof(widths) / sizeof(widths[0]); i++) {
        for (kind = 0; kind <= 7; kind++) {
            char label[80];
            snprintf(label, sizeof(label), "g4 %ux11 pattern %d", widths[i],
                     kind);
            roundtrip(widths[i], 11u, kind, label);
        }
    }
    roundtrip(1728u, 6u, 3, "g4 extended makeup run");
    roundtrip(3000u, 5u, 5, "g4 wide long runs");
    roundtrip(2480u, 40u, 7, "g4 a4 width deterministic noise");
    for (kind = 0; kind <= 7; kind++) {
        roundtrip_g3(257u, 9u, kind);
        roundtrip_g3_2d(257u, 9u, kind);
    }
    roundtrip_g3_2d(1728u, 6u, 3);
    roundtrip_g3_2d(2480u, 40u, 7);
    test_minimal_streams();
    test_external_fixture();
    test_rejects();
    if (failures != 0) {
        fprintf(stderr, "ccitt_test: %d failure(s)\n", failures);
        return 1;
    }
    printf("ccitt_test: all checks passed\n");
    return 0;
}
