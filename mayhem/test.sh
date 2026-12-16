#!/usr/bin/env bash
#
# mayhem/test.sh — run the known-answer selftest that mayhem/build.sh built (mayhem/tests/selftest.cc).
# Upstream (a UE plugin) has no runnable test suite; the selftest asserts exact boolean-op/offset/
# rect-clip areas, triangle counts, Z-callback propagation and Delaunator triangulations.
# Every test must print PASS and the expected number of tests must run, so a no-op binary fails.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SRC:=/mayhem}"
cd "$SRC"
EXPECTED=22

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

BIN="$SRC/mayhem/build/selftest"
if [ ! -x "$BIN" ]; then
  echo "missing $BIN — run mayhem/build.sh first" >&2
  emit_ctrf "pcgex-selftest" 0 "$EXPECTED"
  exit 1
fi

out="$("$BIN" 2>&1)"; rc=$?
printf '%s\n' "$out"
passed=$(printf '%s\n' "$out" | grep -c '^PASS ' || true)
failed=$(printf '%s\n' "$out" | grep -c '^FAIL ' || true)
summary_ok=0
printf '%s\n' "$out" | grep -qx "SUMMARY passed=$passed failed=$failed" && summary_ok=1
# Tests that never reported (crash, early exit, no-op binary) count as failed.
missing=$(( EXPECTED - passed - failed ))
[ "$missing" -gt 0 ] && failed=$(( failed + missing ))
if [ "$rc" -ne 0 ] || [ "$summary_ok" -ne 1 ]; then
  [ "$failed" -eq 0 ] && failed=1
fi
emit_ctrf "pcgex-selftest" "$passed" "$failed"
