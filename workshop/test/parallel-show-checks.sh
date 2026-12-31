#!/usr/bin/env bash
# All three slow, independent full-show checks. They render into distinct
# mktemp directories; only the immutable source tree is shared.
set -euo pipefail
cd "$(dirname "$0")/../.."
# Avoid saturating the runner with more whole-show processes than it has cores.
jobs=${SHOW_TEST_JOBS:-$(nproc)}
[[ "$jobs" =~ ^[1-9][0-9]*$ ]] || { echo "SHOW_TEST_JOBS must be positive" >&2; exit 2; }
if (( jobs > 3 )); then jobs=3; fi
logs=$(mktemp -d)
trap 'rm -rf "$logs"' EXIT
export logs
# Longest first reduces the last remaining lane when limited to two workers.
suites=(movie-filtered movie-nearest art-layouts)
run_suite() {
  local suite=$1 start=$SECONDS rc=0
  case "$suite" in
    movie-filtered) BILINEAR=1 AA=2 ./workshop/test/movie-parity.sh >"$logs/$suite.log" 2>&1 || rc=$?;;
    movie-nearest) BILINEAR=0 AA=0 ./workshop/test/movie-parity.sh >"$logs/$suite.log" 2>&1 || rc=$?;;
    art-layouts) BILINEAR=0 AA=0 ./workshop/test/compare-art.sh >"$logs/$suite.log" 2>&1 || rc=$?;;
    *) return 1;;
  esac
  printf '%s\n' "$rc" >"$logs/$suite.status"
  printf '%s: exit %d, %ds\n' "$suite" "$rc" "$((SECONDS-start))"
  # Never return 255 (which would prematurely stop xargs from scheduling).
  (( rc == 0 )) || return 1
}
export -f run_suite
start=$SECONDS
rc=0
printf '%s\n' "${suites[@]}" | xargs -r -n1 -P "$jobs" bash -c 'run_suite "$1"' _ || rc=1
# Preserve each complete log and propagate any failure, including killed workers.
for suite in "${suites[@]}"; do
  echo "===== $suite ====="
  if [[ -f "$logs/$suite.log" ]]; then cat "$logs/$suite.log"; fi
  [[ -f "$logs/$suite.status" && "$(<"$logs/$suite.status")" = 0 ]] || rc=1
done
echo "All show comparisons: $((SECONDS-start))s with $jobs parallel slots"
exit "$rc"
