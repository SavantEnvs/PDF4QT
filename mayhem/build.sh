#!/usr/bin/env bash
#
# mayhem/build.sh — build this repo's fuzz harness(es). EDIT per repo.
#
# Runs inside the commit image (mayhem/Dockerfile) as `mayhem` in /mayhem. The base image
# (ghcr.io/savantenvs/base) already exports the build contract — use these, don't redefine:
#   CC, CXX             stock clang / clang++
#   LIB_FUZZING_ENGINE  -fsanitize=fuzzer   (link into each harness that has a LLVMFuzzer entry)
#   SANITIZER_FLAGS     -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
#                       (ASan + UBSan, both set to HALT — so Mayhem catches memory AND UB defects)
#   DEBUG_FLAGS         -g -gdwarf-3   (DWARF debug info — always on for fuzz/standalone builds,
#                       independent of the sanitizer off-switch; DWARF version must be < 4)
#   RUST_DEBUG_FLAGS    -C debuginfo=2 -C force-frame-pointers=yes -C llvm-args=-gdwarf-3
#                       (thread through RUSTFLAGS on every cargo-fuzz build)
#   GO_DEBUG_FLAGS      -gcflags=all=-N -l
#                       (thread through go build / go-fuzz-build so the linked ELF keeps symbols)
#   SRC                 /mayhem (the repo source)
#
# Contract: build EVERYTHING here — one runnable binary per fuzz harness, AND the project's test
# suite (so mayhem/test.sh only has to RUN it, never compile). Keep it ADDITIVE (build upstream as
# upstream documents; don't edit upstream files). IMPORTANT: build the PROJECT ITSELF with
# $SANITIZER_FLAGS and $DEBUG_FLAGS (not just the harness) so the fuzzed code is instrumented
# AND carries DWARF < 4 symbols — otherwise ASan/UBSan only see the harness, not the library
# you're trying to find bugs in, and backtraces won't resolve project source lines. Build the TEST
# suite with the project's NORMAL flags (a clean, independent build) so test.sh stays an honest
# functional oracle and won't false-fail on benign UB. Leave the test binary/runner where test.sh
# expects it.
set -euo pipefail

# clang rejects SOURCE_DATE_EPOCH='' (empty) — it must be unset or a valid integer.
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

# Build knobs come from the ENVIRONMENT (overridable), with sane defaults — no if-statements,
# just parameter-expansion fallbacks. Default sanitizers are the base's ASan+UBSan (halting); override
# per build via the Dockerfile's `--build-arg SANITIZER_FLAGS="..."`.
# NB: SANITIZER_FLAGS uses `=` (no colon) on purpose — `=` only fills when the var is UNSET, so an
# explicit EMPTY value (`--build-arg SANITIZER_FLAGS=`) is honored and builds with NO sanitizers
# (useful when you want the program's natural crash / full backtrace, not an ASan report). The other
# knobs use `:=` (default on empty too). MAYHEM_JOBS sets build parallelism (falls back to nproc).
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
# DEBUG_FLAGS carries DWARF debug info INDEPENDENTLY of the sanitizer off-switch (so an empty
# SANITIZER_FLAGS still yields DWARF symbols). DWARF MUST be < 4 (Mayhem triage can't read >=4); clang-19's
# plain `-g` emits DWARF-5, so `-gdwarf-3` is explicit. Apply $DEBUG_FLAGS to the fuzz/harness/standalone
# builds (NOT the test/oracle build). Rust/Go carry the same intent via their language flags below.
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${RUST_DEBUG_FLAGS:=-C debuginfo=2 -C force-frame-pointers=yes -C llvm-args=-gdwarf-3}"
: "${GO_DEBUG_FLAGS:=-gcflags=all=-N -l}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
# COVERAGE_FLAGS: empty by default → no effect on the normal oracle build. Set it via the Dockerfile's
# `--build-arg COVERAGE_FLAGS="-fprofile-instr-generate -fcoverage-mapping"` to instrument the TEST
# build for source-coverage measurement (how much of the project the test suite actually exercises —
# a quality signal for the oracle; complements the anti-reward-hack sabotage check). APPEND it to the
# test build's compile+link flags in step 3 (NOT the fuzz build); after `test.sh` runs, merge with
# `llvm-profdata` and report with `llvm-cov`. Empty value is honored (`=`, not `:=`).
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS RUST_DEBUG_FLAGS GO_DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"

B2D=/opt/toolchains/deps/blend2d-6dbc2cefbc996379e07104e34519a440b49b15d7
CLIP=/opt/toolchains/deps/clipper2-2.0.1
BUILD="$SRC/build/fuzz"          # upstream's .gitignore covers build/*

# QT_NO_CAST_FROM_BYTEARRAY: upstream targets Qt 6.9; with Debian's Qt 6.8, QByteArray's implicit
# `operator const char*` makes `content[position]` (PDFInteger index) ambiguous in pdfpagecontentprocessor.cpp.
# Qt's own switch removes that cast, which upstream code does not rely on.
# 1) Pdf4QtLibCore (the whole parser/renderer library) with the sanitizers, SanCov edges (fuzzer-no-link) + DWARF 3. Core-only, no OCR, no
#    upstream UnitTests (they need Qt Widgets/Test and the full app build). Built in place, re-runnable.
cmake -S "$SRC" -B "$BUILD" -G Ninja \
    -DCMAKE_BUILD_TYPE=None \
    -DCMAKE_PREFIX_PATH="$B2D;$CLIP" \
    -DPDF4QT_BUILD_ONLY_CORE_LIBRARY=ON -DPDF4QT_BUILD_TESTS=OFF -DPDF4QT_ENABLE_OCR=OFF \
    -DPDF4QT_INSTALL_DEPENDENCIES=OFF -DPDF4QT_INSTALL_QT_DEPENDENCIES=OFF \
    -DCMAKE_C_FLAGS="-O1 -fsanitize=fuzzer-no-link $SANITIZER_FLAGS $DEBUG_FLAGS" \
    -DCMAKE_CXX_FLAGS="-O1 -fsanitize=fuzzer-no-link -DQT_NO_CAST_FROM_BYTEARRAY $SANITIZER_FLAGS $DEBUG_FLAGS" \
    -DCMAKE_SHARED_LINKER_FLAGS="$SANITIZER_FLAGS"
cmake --build "$BUILD" -j"$MAYHEM_JOBS" --target Pdf4QtLibCore

LIBDIR="$(dirname "$(find "$BUILD" -name 'libPdf4QtLibCore.so' -print -quit)")"
QT_CFLAGS="$(pkg-config --cflags Qt6Core Qt6Gui Qt6Xml)"
QT_LIBS="$(pkg-config --libs Qt6Core Qt6Gui Qt6Xml)"
INC="-I$SRC/Pdf4QtLibCore/sources -I$(dirname "$(find "$BUILD" -name pdf4qtlibcore_export.h -print -quit)")"
HFLAGS="-std=c++20 -fPIC $QT_CFLAGS $INC"
LINK="-L$LIBDIR -lPdf4QtLibCore -Wl,-rpath,$LIBDIR $QT_LIBS"

# 2) Harnesses: libFuzzer binary + standalone reproducer each, LSan off at build time.
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$BUILD/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$BUILD/standalone_main.o"
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS $HFLAGS -c "$SRC/mayhem/harnesses/fuzz_common.cpp" -o "$BUILD/fuzz_common.o"
for h in "$SRC"/mayhem/harnesses/fuzz_*.cpp; do
    n="$(basename "$h" .cpp)"
    [ "$n" = fuzz_common ] && continue
    $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $HFLAGS -c "$h" -o "$BUILD/$n.o"
    $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$BUILD/$n.o" "$BUILD/fuzz_common.o" "$BUILD/lsan_off.o" \
        $LINK -o "/mayhem/$n"
    $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$BUILD/$n.o" "$BUILD/fuzz_common.o" "$BUILD/lsan_off.o" "$BUILD/standalone_main.o" \
        $LINK -o "/mayhem/$n-standalone"
done

# 3) Functional oracle: a small driver over the library's public API (read a PDF, report page count/sizes,
#    extract text, decode JBIG2/CCITT), compared by test.sh against golden output. Upstream's UnitTests need
#    the full GUI build (Qt Widgets/Test), so the oracle links the library built above.
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS $HFLAGS "$SRC/mayhem/oracle/pdf4qt_oracle.cpp" "$BUILD/lsan_off.o" $LINK \
    -o /mayhem/pdf4qt_oracle
