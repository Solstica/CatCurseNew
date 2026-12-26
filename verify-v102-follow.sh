#!/bin/bash
# Run against the unpacked original V10, V10.1, and integrated V10.2 roots.
set -euo pipefail
if [[ $# -ne 3 ]]; then echo "Usage: $0 /path/to/V10 /path/to/V10.1 /path/to/V10.2"; exit 2; fi
v10=$(realpath "$1"); v101=$(realpath "$2"); v102=$(realpath "$3")
CXX=${CXX:-g++}
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
for ver in v10 v101 v102; do
  root=${!ver}; extra=()
  [[ "$ver" != v101 ]] || extra=(-DALLOW_SLOW_BASELINE)
  [[ "$ver" != v102 ]] || extra=(-DCHECK_RECOVERY)
  "$CXX" -std=c++20 -O2 "${extra[@]}" -I "$root/src" "$v102/normal_follow_trace.cpp" -o "$tmp/trace-$ver"
  "$tmp/trace-$ver" > "$tmp/$ver.csv"
done
cmp "$tmp/v10.csv" "$tmp/v102.csv"
sha256sum "$tmp/"*.csv
for test in motion_continuity return_follow perch_return; do
  "$CXX" -std=c++20 -O2 -I "$v102/src" "$v102/${test}_test.cpp" -o "$tmp/$test"
  "$tmp/$test"
done
