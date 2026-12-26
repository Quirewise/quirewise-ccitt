# Quirewise CCITT

A standalone **ITU-T T.4 / T.6** (Group 3 and Group 4 fax) codec in ISO C11,
with **zero dependencies** and a small C ABI.

Second codec extracted from the [Quirewise](https://github.com/Quirewise)
workspace, after [quirewise-jbig2](https://github.com/Quirewise/quirewise-jbig2).
It carries its own build, test corpus, robustness suite, command line tool and
release pipeline.

## Why it exists

Fax coding is everywhere (TIFF strips, PDF `CCITTFaxDecode`, CALS, scanned
documents) and almost every implementation drags in libtiff, MuPDF or
Ghostscript to get at it. This is a few thousand lines of C11 with no
dependencies at all, so it can be embedded in a scanner driver, a firmware
image or a document pipeline without a support stack.

## Scope

| Direction | Group 4 (T.6) | Group 3 1D (T.4, K = 0) | Group 3 2D (T.4, K > 0) |
|---|---|---|---|
| Decode | complete 2-D mode set (Pass, V0, VR1-3, VL1-3, Horizontal) | yes, EOL markers tolerated | yes |
| Encode | horizontal-mode pairs (deterministic, not optimal) | yes, no EOL markers | yes |

Group 4 encoding deliberately emits horizontal-mode pairs only: the output is
larger than an optimal encoder but simple, deterministic and valid, and still
compresses scanned text roughly 4-8x compared with a raw bitmap.

Malformed input returns `0`; nothing is emitted as a partial image.

## API

```c
#include "quirewise/ccitt/ccitt.h"

size_t stride = qwccitt_row_bytes(width);

size_t bound = qwccitt_g4_bound(width, height);
qwccitt_g4_encode(bits, stride * height, width, height, out, bound, &out_size);

qwccitt_g4_decode(data, size, width, height, out, stride * height);
```

Bitmaps are packed one bit per pixel, MSB first, `1` = black ink, rows padded
to a byte boundary — the same layout TIFF, PDF and CALS use, so no repacking is
needed at either end.

The ABI is versioned through `QUIREWISE_CCITT_ABI_VERSION` /
`qwccitt_abi_version()`.

## Build

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

No dependency needs to be fetched, installed or linked.

## Command line tool

Fax streams carry no dimensions, so decoding takes them explicitly — the same
way TIFF and PDF carry them out of band:

```sh
ccitt encode scan.pbm scan.g4                  # Group 4
ccitt encode scan.pbm scan.g3  --mode g3       # Group 3 one-dimensional
ccitt decode scan.g4 scan.pbm --size 320x240
ccitt decode scan.g3 scan.pbm --size 320x240 --mode g3
ccitt --version
```

Exit codes: `0` ok, `2` usage, `4` format, `5` io, `6` resource.

**Polarity.** Fax coding stores the complement of the displayed pixels when the
container says `MinIsBlack` (TIFF) or `BlackIs1` false (PDF). The tool is a raw
fax codec, so it does not guess: pass `--invert` to flip the bitmap on the way
in or out.

```sh
# TIFF MinIsBlack strip shown as a 1 = black PBM
ccitt decode scan.g4 scan.pbm --size 320x240 --invert
```

## Tests

| Suite | What it proves |
|---|---|
| `quirewise_ccitt_test` | Group 4 / Group 3 1D / Group 3 2D round trips over several synthetic patterns and sizes, the libtiff-produced 320x240 reference stream decoding to the reference PBM, minimal streams and malformed-input rejection |
| `quirewise_ccitt_fuzz_smoke` | every truncation point and random byte mutations across all three decoders never crash and never write past the caller's buffer (canary check) |
| `quirewise_ccitt_tool` | the CLI decodes the reference stream pixel-exactly and round trips all three modes |

## Related

`quirewise-jbig2` vendors the Group 4 **decode** subset of this codec (as
`src/internal/mmr.*`, for generic regions with `MMR = 1`) rather than taking a
build dependency, so a consumer that only wants JBIG2 still gets a single
self-contained repository. See that repository's `tests/data/PROVENANCE.md`.

## Licence

Apache-2.0. See [LICENSE](LICENSE) and [SECURITY.md](SECURITY.md).

Part of the Quirewise codec family.
