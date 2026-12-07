# Changelog

All notable changes to this project are documented here. The format follows
Keep a Changelog and the project adheres to Semantic Versioning.

## [Unreleased]

## [0.9.0] - 2026-12-07

First release as a standalone repository; extracted from `quirewise-base`.

### Added

- Public C API in the `qwccitt_` namespace: `qwccitt_abi_version`,
  `qwccitt_row_bytes`, `qwccitt_g4_decode`, `qwccitt_g3_1d_decode`,
  `qwccitt_g3_2d_decode`, `qwccitt_g4_bound`/`_encode`,
  `qwccitt_g3_1d_bound`/`_encode`, `qwccitt_g3_2d_bound`/`_encode`.
- `ccitt` command line tool (`encode`, `decode`) with PBM I/O and an explicit
  `--size WxH` for decoding, plus `--mode g4|g3|g3-2d`.
- CMake package config (`find_package(QuirewiseCcitt)`) and install rules.
- Robustness suite that truncates the reference stream at every byte offset and
  mutates it randomly, across all three decoders, with output canaries.
- Command line end-to-end test covering all three modes.
- Fixture provenance notes and the regenerated fixture script.

### Changed

- The public header documents the actual Group 3/Group 4 surface; the codec
  compiles warning-free under `-Wall -Wextra -Wpedantic -Wshadow
  -Wstrict-prototypes -Wmissing-prototypes` (the host package did not enable
  those flags).
- The fixture generator now writes into this repository's `tests/data/ccitt`.

### Notes

- `quirewise-jbig2` keeps a vendored Group 4 decode subset instead of depending
  on this package, so both codecs remain individually embeddable.
