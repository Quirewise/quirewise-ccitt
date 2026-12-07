#!/usr/bin/env python3
"""End-to-end checks for the ccitt command line tool.

Drives the real binary: decode the reference Group 4 stream, compare the raster
with the reference PBM, then re-encode and decode again for every mode.
"""

from __future__ import annotations

import subprocess
import sys
import tempfile
from pathlib import Path

failures = 0


def check(condition: bool, message: str) -> None:
    global failures
    if not condition:
        print(f"FAIL: {message}", file=sys.stderr)
        failures += 1


def run(tool: Path, *args: str) -> subprocess.CompletedProcess[bytes]:
    return subprocess.run([str(tool), *args], capture_output=True, check=False)


def pbm_raster(payload: bytes) -> tuple[int, int, bytes]:
    tokens: list[bytes] = []
    index = 0
    while len(tokens) < 3 and index < len(payload):
        while index < len(payload) and payload[index : index + 1].isspace():
            index += 1
        if payload[index : index + 1] == b"#":
            while index < len(payload) and payload[index : index + 1] != b"\n":
                index += 1
            continue
        start = index
        while index < len(payload) and not payload[index : index + 1].isspace():
            index += 1
        tokens.append(payload[start:index])
    check(tokens[:1] == [b"P4"], "PBM magic is P4")
    width = int(tokens[1])
    height = int(tokens[2])
    index += 1
    return width, height, payload[index:]


def main() -> int:
    if len(sys.argv) != 3:
        print("usage: ccitt_tool_test.py <ccitt> <data-dir>", file=sys.stderr)
        return 2
    tool = Path(sys.argv[1])
    data_dir = Path(sys.argv[2])
    stream = data_dir / "scan.g4"
    reference = data_dir / "scan.pbm"
    if not stream.is_file() or not reference.is_file():
        print("ccitt_tool_test: fixtures missing", file=sys.stderr)
        return 2

    version = run(tool, "--version")
    check(version.returncode == 0, "version exits 0")
    check(b"ccitt" in version.stdout, "version mentions the tool name")
    check(run(tool).returncode == 2, "no arguments exit 2")
    check(run(tool, "bogus").returncode == 2, "unknown command exits 2")

    width, height, expected = pbm_raster(reference.read_bytes())
    size = f"{width}x{height}"

    with tempfile.TemporaryDirectory(prefix="ccitt-tool-") as temp:
        work = Path(temp)

        # Fax streams store the complement of the displayed pixels when the
        # container uses MinIsBlack (TIFF) or BlackIs1 false (PDF), so the
        # reference comparison passes --invert.
        decoded = work / "scan.pbm"
        result = run(tool, "decode", str(stream), str(decoded), "--size", size,
                     "--invert")
        check(result.returncode == 0, "decode exits 0")
        if result.returncode == 0:
            got_w, got_h, raster = pbm_raster(decoded.read_bytes())
            check((got_w, got_h) == (width, height), "decoded dimensions")
            check(raster == expected, "decoded pixels match the reference PBM")

        # The raw polarity must be the exact complement of the reference.
        raw = work / "scan.raw.pbm"
        result = run(tool, "decode", str(stream), str(raw), "--size", size)
        check(result.returncode == 0, "raw decode exits 0")
        if result.returncode == 0:
            _, _, raw_raster = pbm_raster(raw.read_bytes())
            inverted = bytes(b ^ 0xFF for b in raw_raster)
            check(inverted == expected, "raw polarity is the complement")

        for mode in ("g4", "g3", "g3-2d"):
            encoded = work / f"roundtrip.{mode}"
            result = run(tool, "encode", str(decoded), str(encoded),
                         "--mode", mode, "--invert")
            check(result.returncode == 0, f"encode exits 0 ({mode})")
            if result.returncode != 0:
                continue
            again = work / f"roundtrip.{mode}.pbm"
            result = run(tool, "decode", str(encoded), str(again),
                         "--size", size, "--mode", mode, "--invert")
            check(result.returncode == 0, f"decode exits 0 ({mode})")
            if result.returncode == 0:
                _, _, roundtrip = pbm_raster(again.read_bytes())
                check(roundtrip == expected,
                      f"encode/decode round trip is pixel exact ({mode})")

        # Missing --size is a usage error, not a crash.
        check(
            run(tool, "decode", str(stream), str(work / "x.pbm")).returncode
            == 2,
            "decode without --size exits 2",
        )
        bogus = work / "bogus.g4"
        bogus.write_bytes(b"not a fax stream")
        check(
            run(tool, "decode", str(bogus), str(work / "y.pbm"),
                "--size", size).returncode in (0, 4),
            "malformed input does not crash",
        )

    if failures:
        print(f"{failures} ccitt tool check(s) failed", file=sys.stderr)
        return 1
    print("ccitt tool checks passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
