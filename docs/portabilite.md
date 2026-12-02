# Portability verification log — Mini-PNG

**Status:** working document, not part of the PDF report.  
**Code under test:** commit `3de4fa2` for the cross-build matrix; commit `f692e05` for the small streaming fixture (test/docs-only change).<br>
**Date:** 2026-12-01; updated 2026-12-02.<br>
**Host:** WSL2 Linux 6.6.87.2-microsoft-standard-WSL2, x86_64.  
**Toolchain:** GCC 13.3.0, Zig 0.14.1, QEMU user-static 8.2.2, MinGW-w64 GCC 13, FreeBSD 14.5 base system.

This log records what was actually **built and run**, not what is expected from the
source. The goal was to replace the “likely portable” statements in the report
with measured evidence, while keeping the limits explicit.

## Update 2026-12-02 — actual UBS/RHEL 9 run and smaller stream fixture

- The project owner built and ran the suite on the actual **UBS RHEL 9 PC**.
  Build, `make test`, and additional manual functionality checks were reported
  successful. This result is **owner-reported**: the exact console transcript,
  compiler version and test count are not captured in this file yet.
- The large 160×120 / 20,069-byte Mandelbrot P8C demo was replaced by
  `data/stream_demo.mp`: **24×16, 496 bytes, 8 D blocks**. `--stream` now performs
  eight progressive redraws and fits a standard terminal. This is a fixture/test
  change only; the portability results below are unchanged.
- Re-verified locally after that change: **56/56** in the working tree and
  **53/53** from a clean `git archive HEAD` clone.

## Method

- Native build: `make clean && make test` on the WSL2 x86_64 host (glibc).
- Cross-architecture builds: static musl binaries built with Zig:
  `zig cc -target <triple> -O2 -static -std=gnu11 -Wall -Wextra
  -D_DEFAULT_SOURCE -D_POSIX_C_SOURCE=200809L -o main_<triple> src/*.c`
- Non-native execution: each target was run under QEMU user-mode through a
  wrapper, then the **full** `tests/run_tests.sh` suite was executed with
  `MPNG_BIN=<wrapper> bash tests/run_tests.sh`.
- RHEL 9 proxy: `x86_64-linux-gnu.2.34` (RHEL 9 uses glibc 2.34), run natively.
- macOS: compile and link with Zig for `x86_64-macos-none` and
  `aarch64-macos-none`; runtime not available.
- FreeBSD: compile all objects against the real FreeBSD 14.5 headers, then link
  with the FreeBSD CRT and libc; runtime not available.
- Windows: compile with MinGW-w64, run the executable through WSL’s Windows
  interop, and smoke-test the reader, display, streaming, palette overrides and
  error paths.

The suite count is **56/56 in this working tree**; a clean `git archive HEAD`
clone has 53/53 because three local demo images are intentionally ignored.
The architecture runs used the working tree, so all report 56/56.

## Results

| Target | Build | Run | Full suite |
|---|---|---|---|
| x86_64 Linux / glibc | ✅ | ✅ native | **56/56** |
| x86_64 Linux / musl static | ✅ | ✅ QEMU | **56/56** |
| x86 32-bit Linux / musl | ✅ | ✅ QEMU | **56/56** |
| ARM64 little-endian / musl | ✅ | ✅ QEMU | **56/56** |
| ARM32 little-endian / musl | ✅ | ✅ QEMU | **56/56** |
| s390x **big-endian** / musl | ✅ | ✅ QEMU | **56/56** |
| ARM64 **big-endian** / musl | ✅ | ✅ QEMU | **56/56** |
| ARM32 **big-endian** / musl | ✅ | ✅ QEMU | **56/56** |
| glibc 2.34 (RHEL 9 proxy) | ✅ | ✅ native | **56/56** |
| macOS x86_64 | ✅ | ❌ | not run |
| macOS arm64 | ✅ | ❌ | not run |
| FreeBSD 14.5 | ✅ compile + link | ❌ | not run |
| Windows x86_64 / MinGW | ✅ | 🟡 partial | not run |
| Actual RHEL 9 / UBS PC | ✅ | ✅ owner-reported | ✅ owner-reported |
| Physical ARM / big-endian machine | — | ❌ | not run (QEMU only) |

`data/A.mp` output was byte-identical across the tested Linux targets.

The cross-build table was measured at `3de4fa2`; the 2026-12-02 fixture change
is test-data only. “Owner-reported” means the project owner ran it on the UBS
PC and reported success; no console transcript was captured in this log.

## Details

### ARM, 32-bit and big-endian

The following targets passed the full suite:

- `aarch64-linux-musl` (ARM64 little-endian)
- `arm-linux-musleabihf` (ARM32 little-endian)
- `s390x-linux-musl` (big-endian)
- `aarch64_be-linux-musl` (ARM64 big-endian)
- `armeb-linux-musleabihf` (ARM32 big-endian)
- `x86-linux-musl` (32-bit x86)

This verifies the format decoding, display, writer, stream mode, error handling
and 104 letter round-trips at the instruction-set/ABI/endianness level. It also
exercises 32-bit `size_t`/pointer behavior while keeping the 64 MiB input cap.

**Limit:** these are QEMU user-mode runs with musl, not physical ARM boards and
not RHEL/ARM glibc. They are strong evidence for the program logic and
endianness, not a hardware certification.

### RHEL 9

Two checks:

- **glibc 2.34 proxy:** `zig cc -target x86_64-linux-gnu.2.34 ...` builds and
  the full suite passes natively. This pins symbol/API availability against
  glibc 2.34, the glibc used by RHEL 9.
- **Actual UBS RHEL 9 PC (2026-12-02):** the project owner reported a successful
  build, `make test` run, and additional manual functionality checks.

**Limit:** the actual RHEL 9 result is owner-reported. The exact OS/compiler
output, test count and transcript should be pasted here when available; the
glibc-2.34 proxy remains the reproducible ABI check.

### macOS

Zig produced Mach-O executables for both:

- `x86_64-macos-none`
- `aarch64-macos-none`

This verifies that the source, POSIX headers and libSystem symbols compile and
link on macOS for Intel and Apple Silicon.

**Limit:** the binaries were not executed. `fopen("wbx")`, terminal behavior and
filesystem semantics at runtime remain untested on macOS.

### FreeBSD

The FreeBSD 14.5 base system was extracted and used as a real sysroot:

- all objects compiled against `root/usr/include`;
- linked with FreeBSD `crt1.o`, `crti.o`, `libc_nonshared.a`, `libc.so.7` and
  `crtn.o` using LLD;
- `file` reports: `ELF 64-bit LSB executable, x86-64, ... for FreeBSD 14.5`.

**Limit:** it was not run. Linux QEMU user-mode segfaults on a FreeBSD binary
because the syscall ABI is different.

### Windows

MinGW-w64 builds an x86-64 executable. Running it through WSL’s Windows interop:

Working:

- reading and displaying `data/A.mp` (UTF-8 preserved, CRLF line endings);
- `--set` palette overrides;
- `--stream`;
- parse errors, including `%zu` formatting;
- `fstat`/`S_ISREG`-style file checks under MinGW.

Broken:

- `--mpfy` fails with `A.mp: Invalid argument`.

Cause: MinGW/msvcrt does not support the C11 `fopen(..., "wbx")` mode. A minimal
probe confirms `fopen("wbx")` returns `EINVAL`. A portable exclusive-create
probe using `_open(..., _O_CREAT | _O_EXCL | _O_BINARY, ...)` followed by
`_fdopen()` works: the first create succeeds and the second reports
`File exists`.

Other observations:

- Windows stdout is CRLF; exact-output tests must normalize it.
- ANSI escape bytes are emitted, but the program does not explicitly enable
  virtual-terminal processing on Windows.
- The shell suite is Linux/GNU-specific (`/dev/full`, `cat -A`, `mktemp -d`), so
  it was not run unchanged on Windows.

### Strict C11

On the Linux host:

```text
cc -std=c11 -pedantic -Wall -Wextra ...
    -> off_t undeclared, fileno implicit, usleep implicit

cc -std=c11 -D_POSIX_C_SOURCE=200809L -pedantic -Wall -Wextra ...
    -> only usleep warning

cc -std=c11 -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE -pedantic ...
    -> clean

cc -std=gnu11 -pedantic -Wall -Wextra ...
    -> clean
```

So the code is clean in GNU C11/POSIX mode, which is what the default RHEL 9
toolchain uses. The only strict-POSIX problem is `usleep`, which is obsolete and
hidden by `_POSIX_C_SOURCE=200809L`. Replacing it with `nanosleep` would make the
strict build cleaner. FreeBSD headers show the same `usleep` visibility issue.

## What can be claimed

- Full regression suite passes on x86_64, 32-bit x86, ARM64/ARM32 (little- and
  big-endian), s390x big-endian, and a glibc 2.34 (RHEL 9 proxy) target.
- The build, test suite and additional manual functionality checks were reported
  successful on the actual UBS RHEL 9 PC (owner-reported).
- The source compiles and links on macOS for x86_64 and arm64.
- The source compiles and links against FreeBSD 14.5 headers, CRT and libc.
- Windows (MinGW) runs the reader, display, stream and palette override; the
  writer is blocked by the `"wbx"` exclusive-create mode.
- Strict C11 is reachable with POSIX feature macros; `usleep` is the remaining
  strict-POSIX issue.

## What cannot be claimed

- Actual execution on a physical ARM or big-endian machine.
- An independently captured RHEL 9 transcript (the UBS run is owner-reported).
- Actual macOS or FreeBSD runtime behavior.
- Full Windows support, native MSVC/UCRT behavior, or the full test suite on
  Windows.
- Complete multi-OS portability.

## Open issues

1. **Windows `--mpfy`:** replace `fopen(..., "wbx")` with a portable exclusive
   create (`open`+`fdopen` on POSIX, `_open`+`_fdopen` on Windows, with
   `O_CREAT|O_EXCL`).
2. **`usleep`:** replace with `nanosleep` (or a small platform sleep wrapper).
3. **Strict C11:** define `_POSIX_C_SOURCE`/`_DEFAULT_SOURCE` or build with
   `-std=gnu11`; add `-pedantic` if desired.
4. **Portable tests:** guard `/dev/full`, replace `cat -A`, normalize CRLF on
   Windows.
5. **Real platforms:** capture the exact UBS/RHEL 9 transcript; run on a
   physical ARM board, macOS and FreeBSD.

## Reproduction commands

```sh
# Native
make clean && make test

# Cross-compile (example: ARM64 big-endian)
zig cc -target aarch64_be-linux-musl -O2 -static -std=gnu11 \
    -Wall -Wextra -D_DEFAULT_SOURCE -D_POSIX_C_SOURCE=200809L \
    -o main_aarch64_be src/*.c

# Run the suite under QEMU
printf '#!/bin/sh\nexec qemu-aarch64_be-static /path/main_aarch64_be "$@"\n' \
    > /tmp/mpng-aarch64_be
chmod +x /tmp/mpng-aarch64_be
MPNG_BIN=/tmp/mpng-aarch64_be bash tests/run_tests.sh

# RHEL 9 glibc proxy
zig cc -target x86_64-linux-gnu.2.34 -O2 -std=gnu11 \
    -Wall -Wextra -D_DEFAULT_SOURCE -D_POSIX_C_SOURCE=200809L \
    -o main_glibc234 src/*.c
MPNG_BIN=/path/main_glibc234 bash tests/run_tests.sh

# macOS compile/link (no runtime)
zig cc -target aarch64-macos-none -O2 -std=gnu11 \
    -Wall -Wextra -D_DEFAULT_SOURCE -D_POSIX_C_SOURCE=200809L \
    -o main_macos_arm64 src/*.c

# Windows build
x86_64-w64-mingw32-gcc -O2 -std=gnu11 -Wall -Wextra \
    -D_DEFAULT_SOURCE -D_POSIX_C_SOURCE=200809L \
    -o main_win64.exe src/*.c
```

The cross-compilers, QEMU binaries and extracted FreeBSD rootfs used for this
run live under `/tmp/opencode`; they are verification aids and are not part of
the repository.

## Update history

- **2026-12-01:** initial matrix — x86_64, 32-bit, ARM32/ARM64 LE/BE, s390x BE,
  glibc 2.34 proxy, macOS/FreeBSD compile+link, Windows MinGW partial, strict
  C11 checks.
- **2026-12-02:** actual UBS RHEL 9 PC build/test/manual checks reported
  successful; stream fixture replaced by `stream_demo.mp` (24×16, 496 bytes,
  8 D blocks); local suite rechecked at 56/56 and clean archive at 53/53.
