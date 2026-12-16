#!/usr/bin/env bash
#
# mayhem/test.sh — RUN this repo's OWN functional test suite (already built by mayhem/build.sh).
# exit 0 = pass. EDIT per repo. PATCH-grade oracle: after an agent patches the source, the grader
# rebuilds (build.sh) then runs this. DELETE this file if the repo has no meaningful tests.
#
# IMPORTANT:
#  * Must assert BEHAVIOR/OUTPUT, not just exit status. The oracle has to check asserted values /
#    golden-output diffs / known-answer results — so a PATCH that "fixes" a bug by making the program
#    exit(0) (or any no-op) FAILS here. Running inputs and checking only "exit 0 / didn't crash" is
#    NOT a functional test (it's trivially reward-hackable) — use the project's real assertion suite.
#  * Do NOT build here — mayhem/build.sh already compiled the test suite (with the project's normal
#    flags). This script only RUNS the pre-built tests and reports counts. If the test runner is
#    missing, that's a build.sh bug — fail loudly rather than silently rebuilding.
#  * REQUIRED OUTPUT — a CTRF (https://ctrf.io) summary so Mayhem/the PATCH grader reads the counts:
#      - writes a CTRF JSON report to ${CTRF_REPORT:-$SRC/ctrf-report.json}, and
#      - prints a one-line `CTRF {...}` marker to stdout (same JSON, compact).
#    Only `results.summary` (with tests/passed/failed/pending/skipped/other) is required.
#    Use the emit_ctrf helper below; it computes tests = passed+failed+skipped and sets the exit
#    code (0 iff failed==0). Map your framework's output to passed/failed/skipped.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"   # build parallelism; env-overridable, falls back to nproc (use -j"$MAYHEM_JOBS")
cd "$SRC"

# emit_ctrf <tool> <passed> <failed> [skipped] [pending] [other]
# Writes a CTRF report (file + stdout `CTRF {...}` marker) and returns non-zero iff failed>0.
emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

# Upstream's example tests (examples/CMakeLists.txt registers them with ctest when tests are on):
# run each example built by build.sh on the reference executor and compare its output against
# examples/<ex>/doc/results.dox with upstream's own examples/compare-output.py (structure of the
# output). On top of that, a known-answer check: the solution vector simple-solver prints must match
# the values in its results.dox to 1e-4.
EXAMPLES=(adaptiveprecision-blockjacobi batched-solver cb-gmres custom-logger ginkgo-ranges
  ilu-preconditioned-solver ir-ilu-preconditioned-solver inverse-iteration iterative-refinement
  mixed-precision-ir nine-pt-stencil-solver poisson-solver preconditioned-solver simple-solver
  three-pt-stencil-solver)
BIN="$SRC/build/test/examples"
[ -d "$BIN" ] || { echo "missing $BIN — mayhem/build.sh must build the examples" >&2; exit 1; }
passed=0; failed=0
for ex in "${EXAMPLES[@]}"; do
  exe="$BIN/$ex/$ex"
  if [ -x "$exe" ] && (cd "$SRC/examples/$ex" && python3 "$SRC/examples/compare-output.py" "$BIN/$ex" \
        "$SRC/build/test/lib" "$SRC/examples/$ex/doc/results.dox" "$exe" reference); then
    echo "PASS example_$ex"; passed=$((passed+1))
  else
    echo "FAIL example_$ex"; failed=$((failed+1))
  fi
done

# Known-answer check on simple-solver's solution values.
if (cd "$BIN/simple-solver" && ./simple-solver reference 2>/dev/null) > /tmp/ginkgo-simple.out &&
   python3 - "$SRC/examples/simple-solver/doc/results.dox" /tmp/ginkgo-simple.out <<'PY'
import re, sys
def solution(text):
    lines = text.splitlines()
    i = next(k for k, l in enumerate(lines) if l.startswith("Solution (x):"))
    n = int(lines[i + 2].split()[0])
    return [float(v) for v in lines[i + 3:i + 3 + n]]
ref = solution(open(sys.argv[1]).read())
out = solution(open(sys.argv[2]).read())
assert len(ref) == len(out) == 19, (len(ref), len(out))
bad = [(r, o) for r, o in zip(ref, out) if abs(r - o) > 1e-4]
assert not bad, bad
print("simple-solver solution matches results.dox")
PY
then
  echo "PASS simple_solver_known_answer"; passed=$((passed+1))
else
  echo "FAIL simple_solver_known_answer"; failed=$((failed+1))
fi

emit_ctrf "ginkgo-examples" "$passed" "$failed" 0
