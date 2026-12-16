#!/usr/bin/env bash
# mayhem/build.sh — build Ginkgo (reference executor) with sanitizers, the fuzz harnesses, and
# upstream's examples with normal flags (the functional oracle run by mayhem/test.sh).
# Re-runnable and offline: every dependency (cmake, ninja, nlohmann-json) comes from apt in the image.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export CC CXX
# SanCov on the library and harnesses so the fuzzer sees coverage of the fuzzed code.
: "${FUZZ_COV_FLAGS=-fsanitize=fuzzer-no-link}"
# UBSan's vptr check is relaxed (only that check; ASan and the rest of UBSan stay halting): Ginkgo's
# CRTP solver bases (include/ginkgo/core/solver/solver_base.hpp, self()) static_cast `this` to the
# derived type while the derived object is still being constructed, so every solver generate()
# trips it before any input-dependent code runs.
FLAGS="$SANITIZER_FLAGS ${SANITIZER_FLAGS:+-fno-sanitize=vptr} $FUZZ_COV_FLAGS $DEBUG_FLAGS"

cd "$SRC"
# Both build trees live under build/, which upstream's .gitignore already ignores.
COMMON=(
  -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF
  -DGINKGO_BUILD_TESTS=OFF -DGINKGO_BUILD_BENCHMARKS=OFF -DGINKGO_BUILD_DOC=OFF
  -DGINKGO_BUILD_REFERENCE=ON -DGINKGO_BUILD_OMP=OFF -DGINKGO_BUILD_MPI=OFF
  -DGINKGO_BUILD_CUDA=OFF -DGINKGO_BUILD_HIP=OFF -DGINKGO_BUILD_SYCL=OFF
  -DGINKGO_ENABLE_HALF=OFF -DGINKGO_ENABLE_BFLOAT16=OFF -DGINKGO_DEVEL_TOOLS=OFF
)

# 1) Sanitized library (the fuzzed code), DWARF 3. -O1 keeps sanitizer builds fast and traces readable.
cmake -S . -B build/fuzz "${COMMON[@]}" -DGINKGO_BUILD_EXAMPLES=OFF \
  -DCMAKE_CXX_FLAGS="$FLAGS" -DCMAKE_C_FLAGS="$FLAGS" \
  -DCMAKE_CXX_FLAGS_RELEASE="-O1" -DCMAKE_C_FLAGS_RELEASE="-O1"
cmake --build build/fuzz -j"$MAYHEM_JOBS"

L=build/fuzz/lib
LIBS=(-Wl,--start-group "$L/libginkgo.a" "$L/libginkgo_reference.a" "$L/libginkgo_omp.a" "$L/libginkgo_cuda.a"
      "$L/libginkgo_hip.a" "$L/libginkgo_dpcpp.a" "$L/libginkgo_device.a" -Wl,--end-group -lpthread)
INC=(-Iinclude -Ibuild/fuzz/include)
OBJ=build/fuzz/mayhem-obj
mkdir -p "$OBJ"
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$OBJ/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OBJ/standalone_main.o"

for h in mayhem/harnesses/fuzz_*.cpp; do
  n=$(basename "$h" .cpp)
  $CXX -std=c++17 $FLAGS -O1 "${INC[@]}" -c "$h" -o "$OBJ/$n.o"
  $CXX $FLAGS $LIB_FUZZING_ENGINE "$OBJ/$n.o" "$OBJ/lsan_off.o" "${LIBS[@]}" -o "$SRC/$n"
  $CXX $FLAGS "$OBJ/$n.o" "$OBJ/standalone_main.o" "$OBJ/lsan_off.o" "${LIBS[@]}" \
    -o "$SRC/$n-standalone"
done

# 2) Upstream's examples with the project's normal flags (oracle for mayhem/test.sh).
cmake -S . -B build/test "${COMMON[@]}" -DGINKGO_BUILD_EXAMPLES=ON \
  -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS" -DCMAKE_C_FLAGS="$COVERAGE_FLAGS"
cmake --build build/test -j"$MAYHEM_JOBS"
