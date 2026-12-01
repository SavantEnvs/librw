#!/usr/bin/env bash
#
# mayhem/build.sh — build librw's fuzz targets and the functional-test tools.
#
# Runs inside the commit image as `mayhem` in /mayhem. Re-runnable and offline: librw has no external
# dependencies on the headless NULL platform (lodepng and glad are vendored in src/).
#   build/fuzz  librw with ASan+UBSan and DWARF 3, then each harness
#               in mayhem/harnesses linked twice: libFuzzer -> /mayhem/<name>, run-once -> <name>-standalone
#   build/test  librw + upstream tools with the project's normal flags, plus mayhem/test/rwinfo
#               (the functional oracle that mayhem/test.sh runs)
# build/ is gitignored upstream, so `git clean -ffdX` removes both trees.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${STANDALONE_FUZZ_MAIN:?STANDALONE_FUZZ_MAIN must point at the run-once driver (set by the base image)}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export CC CXX

cd "$SRC"

# 1) Sanitized librw (NULL platform; upstream's default build type, as upstream ships it), with
#    libFuzzer edge coverage (fuzzer-no-link) so the fuzzer sees the library, not only the harness.
#    UBSan's nonnull-attribute check is relaxed for the library only: StreamMemory::read8 does
#    memcpy(dst, NULL, 0) whenever an input is shorter than a header (zero-length copy, benign), which
#    otherwise aborts nearly every input. ASan and every other UBSan check stay on and halting.
FUZZ_COV=""
[ -z "$LIB_FUZZING_ENGINE" ] || FUZZ_COV="-fsanitize=fuzzer-no-link"
LIBFLAGS="$SANITIZER_FLAGS $FUZZ_COV $DEBUG_FLAGS"
[ -z "$SANITIZER_FLAGS" ] || LIBFLAGS="$LIBFLAGS -fno-sanitize=nonnull-attribute"
mkdir -p build/fuzz
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o build/fuzz/lsan_off.o
cmake -S . -B build/fuzz -DLIBRW_PLATFORM=NULL -DLIBRW_INSTALL=OFF -DLIBRW_TOOLS=OFF \
      -DCMAKE_C_FLAGS="$LIBFLAGS" -DCMAKE_CXX_FLAGS="$LIBFLAGS" \
      -DCMAKE_EXE_LINKER_FLAGS="$SANITIZER_FLAGS $SRC/build/fuzz/lsan_off.o"
cmake --build build/fuzz -j"$MAYHEM_JOBS" --target librw
LIB=build/fuzz/src/librw.a

# 2) Harnesses: libFuzzer binary + run-once standalone reproducer.
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o build/fuzz/standalone_main.o
for h in clump txd anim uvanim tga bmp; do
  src="mayhem/harnesses/fuzz_$h.cpp"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS -std=c++11 -DRW_NULL -I. -Isrc $LIB_FUZZING_ENGINE \
      "$src" build/fuzz/lsan_off.o "$LIB" -lm -o "/mayhem/fuzz_$h"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS -std=c++11 -DRW_NULL -I. -Isrc \
      "$src" build/fuzz/standalone_main.o build/fuzz/lsan_off.o "$LIB" -lm -o "/mayhem/fuzz_$h-standalone"
done

# 3) Functional-test build with the project's normal flags (no sanitizers).
cmake -S . -B build/test -DLIBRW_PLATFORM=NULL -DLIBRW_INSTALL=OFF -DLIBRW_TOOLS=ON \
      -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS" \
      -DCMAKE_EXE_LINKER_FLAGS="$COVERAGE_FLAGS"
cmake --build build/test -j"$MAYHEM_JOBS"
$CXX -O1 $COVERAGE_FLAGS -std=c++11 -DRW_NULL -I. -Isrc mayhem/test/rwinfo.cpp build/test/src/librw.a -lm \
    -o build/test/rwinfo
