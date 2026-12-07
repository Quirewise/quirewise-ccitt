# Using quirewise-ccitt

## Add it to a CMake project

```cmake
find_package(QuirewiseCcitt 0.9 CONFIG REQUIRED)
target_link_libraries(my_tool PRIVATE Quirewise::Ccitt)
```

Or as a subdirectory:

```cmake
add_subdirectory(third_party/quirewise-ccitt)
target_link_libraries(my_tool PRIVATE Quirewise::Ccitt)
```

## Decode a Group 4 strip

Fax streams carry no dimensions. TIFF tags `ImageWidth`/`ImageLength` and the
PDF `/CCITTFaxDecode` `/Columns`/`/Rows` parameters supply them; pass the same
values here.

```c
#include "quirewise/ccitt/ccitt.h"

int decode_strip(const unsigned char *data, size_t size,
                 unsigned width, unsigned height,
                 unsigned char **out, size_t *out_size)
{
    size_t stride = qwccitt_row_bytes(width);
    size_t raster = stride * (size_t)height;

    *out = (unsigned char *)malloc(raster);
    if (*out == NULL) return 0;
    if (!qwccitt_g4_decode(data, size, width, height, *out, raster)) {
        free(*out);
        *out = NULL;
        return 0;
    }
    *out_size = raster;
    return 1;
}
```

## Encode a Group 4 strip

```c
size_t bound = qwccitt_g4_bound(width, height);
unsigned char *buffer = malloc(bound);
size_t written = 0;
if (!qwccitt_g4_encode(bits, qwccitt_row_bytes(width) * height, width, height,
                       buffer, bound, &written)) {
    /* bad size or capacity */
}
```

## Choosing a mode

| Source | Function |
|---|---|
| PDF `/CCITTFaxDecode` with `K < 0` | `qwccitt_g4_decode` |
| PDF `/CCITTFaxDecode` with `K == 0` | `qwccitt_g3_1d_decode` |
| PDF `/CCITTFaxDecode` with `K > 0` | `qwccitt_g3_2d_decode` |
| TIFF `Compression = 4` | `qwccitt_g4_decode` |
| TIFF `Compression = 3`, `T4Options & 1 == 0` | `qwccitt_g3_1d_decode` |
| TIFF `Compression = 3`, `T4Options & 1 == 1` | `qwccitt_g3_2d_decode` |
| CALS (type 1) | `qwccitt_g4_decode` |

## Polarity

The packed layout is `1` = black ink, MSB first. TIFF with `Photometric =
MinIsBlack` stores the *complement* before fax coding, so a TIFF reader must
invert the decoded bitmap (or the input) to match the sample values. PDF has the
same switch through `/BlackIs1`. This codec does not guess — the caller decides.

The `ccitt` tool exposes the same switch as `--invert`, applied to the bitmap
after decoding or before encoding.

```c
/* MinIsBlack strip: flip after decode. */
qwccitt_g4_decode(data, size, width, height, bits, stride * height);
for (i = 0; i < stride * height; i++) bits[i] ^= 0xFF;
```

## Errors and threads

Every function returns `1` on success and `0` on failure, with no error object
and no global state, so independent buffers can be decoded concurrently. Treat
`0` as "reject this stream".

## Size guidance

- A decode needs the whole bitmap in the caller's buffer; the codec never
  allocates the output.
- Group 4 encoding emits horizontal-mode pairs only, which is deterministic but
  larger than an optimal encoder; expect roughly 4-8x compression on scanned
  text versus a raw bitmap.
