#!/usr/bin/env bash
#
# mayhem/build.sh — PCGExtendedToolkit fuzz harnesses + known-answer selftest.
#
# PCGEx is an Unreal Engine plugin built only by UnrealBuildTool against the (licence-gated) engine.
# The code that builds without UE is the two geometry libraries PCGEx vendors and patches, which
# consume the plugin's point/path geometry: Clipper2 (Source/PCGExElementsClipper2, namespace
# PCGExClipper2Lib) and Delaunator (Source/ThirdParty/Delaunator). They are compiled directly here
# against mayhem/shim (three trivial UE headers + an ExactPredicates forwarder to Shewchuk's
# predicates, prebuilt under /opt/toolchains/deps by mayhem/Dockerfile).
#
# Outputs (all under mayhem/build/, gitignored):
#   mayhem/build/<fuzzer>, mayhem/build/<fuzzer>-standalone   sanitized, DWARF 3
#   mayhem/build/selftest                                      normal flags, run by mayhem/test.sh
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
: "${PREDICATES_DIR:=/opt/toolchains/deps/shewchuk-predicates-1.0}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
OUT="$SRC/mayhem/build"
mkdir -p "$OUT/obj-fuzz" "$OUT/obj-test"

CLIPPER_SRC="$SRC/Source/PCGExElementsClipper2/Private/Clipper2Lib"
INCS=(-I"$SRC/mayhem/shim" -I"$SRC/Source/PCGExElementsClipper2/Public" -I"$SRC/Source")
DEFS=(-DPCGEXELEMENTSCLIPPER2_API=)
PRED_LIB="$PREDICATES_DIR/lib/libpredicates.a"
[ -f "$PRED_LIB" ] || { echo "missing $PRED_LIB (built by mayhem/Dockerfile)" >&2; exit 1; }
UNITS=(engine offset rectclip triangulation)

# 1) The project (vendored Clipper2) with the sanitizer + debug flags, so the fuzzed code is
#    instrumented; -fsanitize=fuzzer-no-link adds coverage feedback without libFuzzer's main.
FUZZ_CXXFLAGS=(-std=c++20 -O1 $SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link)
pids=()
for u in "${UNITS[@]}"; do
  $CXX "${FUZZ_CXXFLAGS[@]}" "${DEFS[@]}" "${INCS[@]}" -c "$CLIPPER_SRC/clipper.$u.cpp" \
    -o "$OUT/obj-fuzz/clipper.$u.o" &
  pids+=($!)
done
for p in "${pids[@]}"; do wait "$p"; done
rm -f "$OUT/libclipper2_fuzz.a"
ar rcs "$OUT/libclipper2_fuzz.a" "$OUT"/obj-fuzz/clipper.*.o

$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$OUT/obj-fuzz/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OUT/obj-fuzz/standalone_main.o"

# 2) Harnesses: libFuzzer binary + run-once standalone reproducer each.
FUZZERS=(fuzz_clipper fuzz_triangulate_holes fuzz_triangulate fuzz_offset fuzz_rectclip fuzz_delaunator)
for f in "${FUZZERS[@]}"; do
  $CXX "${FUZZ_CXXFLAGS[@]}" "${DEFS[@]}" "${INCS[@]}" -c "$SRC/mayhem/harnesses/$f.cc" \
    -o "$OUT/obj-fuzz/$f.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$OUT/obj-fuzz/$f.o" \
    "$OUT/libclipper2_fuzz.a" "$PRED_LIB" "$OUT/obj-fuzz/lsan_off.o" -lm -o "$OUT/$f"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$OUT/obj-fuzz/standalone_main.o" "$OUT/obj-fuzz/$f.o" \
    "$OUT/libclipper2_fuzz.a" "$PRED_LIB" "$OUT/obj-fuzz/lsan_off.o" -lm -o "$OUT/$f-standalone"
done

# 3) Known-answer selftest with NORMAL flags (independent of the sanitized build).
TEST_CXXFLAGS=(-std=c++20 -O2 $COVERAGE_FLAGS)
for u in "${UNITS[@]}"; do
  $CXX "${TEST_CXXFLAGS[@]}" "${DEFS[@]}" "${INCS[@]}" -c "$CLIPPER_SRC/clipper.$u.cpp" \
    -o "$OUT/obj-test/clipper.$u.o"
done
$CXX "${TEST_CXXFLAGS[@]}" "${DEFS[@]}" "${INCS[@]}" "$SRC/mayhem/tests/selftest.cc" \
  "$OUT"/obj-test/clipper.*.o "$PRED_LIB" -lm $COVERAGE_FLAGS -o "$OUT/selftest"

echo "built: ${FUZZERS[*]} selftest -> $OUT"
