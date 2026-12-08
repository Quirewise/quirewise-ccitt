#ifndef QUIREWISE_CCITT_H
#define QUIREWISE_CCITT_H

/*
 * ITU-T T.4 (Group 3) and T.6 (Group 4) fax codec, first-party implementation.
 *
 * Zero dependencies: the translation units under src/ use only the C standard
 * library. There is no libtiff, MuPDF, Ghostscript or other third-party code in
 * the build.
 *
 * Group 4 decoding supports the complete two-dimensional mode set (Pass,
 * V0, VR1-3, VL1-3, Horizontal). Group 4 encoding emits horizontal-mode pairs
 * only: larger than an optimal encoder but simple, deterministic and valid.
 * Group 3 one-dimensional and two-dimensional (K > 0) coding is supported in
 * both directions; end-of-line markers are tolerated on decode and omitted by
 * the one-dimensional encoder (matching PDF CCITTFaxDecode with K == 0 and
 * EndOfLine false).
 *
 * Bitmaps are packed one bit per pixel, most significant bit first, 1 = black
 * ink, rows concatenated top to bottom and padded to a byte boundary. TIFF,
 * PDF and CALS all use this layout, so no repacking is needed at either end.
 *
 * Anything malformed or unsupported returns 0 instead of producing a partial
 * image.
 */

#include "quirewise/types/status.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Bumped only for ABI-incompatible changes to the declarations below. */
#define QUIREWISE_CCITT_ABI_VERSION 1u

/* ABI version of the linked library. */
uint32_t qwccitt_abi_version(void);

/* Packed byte size of a width x height bilevel image row. */
size_t qwccitt_row_bytes(uint32_t width);

/* ---------------------------------------------------------------- decode --- */

/*
 * Decodes an ITU-T T.6 (Group 4) stream into packed bilevel rows.
 * `out_capacity` must be at least qwccitt_row_bytes(width) * height.
 */
QwStatus qwccitt_g4_decode(const uint8_t *data, size_t size, uint32_t width,
                      uint32_t height, uint8_t *out, size_t out_capacity);

/*
 * Decodes one-dimensional Group 3 rows (PDF CCITTFaxDecode with K == 0).
 * End-of-line markers are tolerated but not required.
 */
QwStatus qwccitt_g3_1d_decode(const uint8_t *data, size_t size, uint32_t width,
                         uint32_t height, uint8_t *out, size_t out_capacity);

/* Decodes two-dimensional Group 3 rows (T.4, K > 0). */
QwStatus qwccitt_g3_2d_decode(const uint8_t *data, size_t size, uint32_t width,
                         uint32_t height, uint8_t *out, size_t out_capacity);

/* ---------------------------------------------------------------- encode --- */

/* Upper bound for qwccitt_g4_encode output. */
size_t qwccitt_g4_bound(uint32_t width, uint32_t height);

/* Encodes packed bilevel rows as ITU-T T.6. */
QwStatus qwccitt_g4_encode(const uint8_t *bits, size_t bits_size, uint32_t width,
                      uint32_t height, uint8_t *out, size_t out_capacity,
                      size_t *out_size);

/* Upper bound for qwccitt_g3_1d_encode output (no EOL markers). */
size_t qwccitt_g3_1d_bound(uint32_t width, uint32_t height);

/* Encodes one-dimensional Group 3 rows without end-of-line markers. */
QwStatus qwccitt_g3_1d_encode(const uint8_t *bits, size_t bits_size, uint32_t width,
                         uint32_t height, uint8_t *out, size_t out_capacity,
                         size_t *out_size);

/* Upper bound for qwccitt_g3_2d_encode output. */
size_t qwccitt_g3_2d_bound(uint32_t width, uint32_t height);

/* Encodes two-dimensional Group 3 rows (T.4, K > 0). */
QwStatus qwccitt_g3_2d_encode(const uint8_t *bits, size_t bits_size, uint32_t width,
                         uint32_t height, uint8_t *out, size_t out_capacity,
                         size_t *out_size);

#ifdef __cplusplus
}
#endif

#endif /* QUIREWISE_CCITT_H */
