#!/bin/sh
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
out="${TMPDIR:-/tmp}/mesh_finder_host_tests"

cc -std=c11 -Wall -Wextra -Werror -I "$root/firmware/src" \
  "$root/tests/host/test_tracker.c" \
  "$root/firmware/src/tracker_position.c" \
  "$root/firmware/src/survey.c" \
  -lm -o "$out"
"$out"
rm -f "$out"
cc -std=c11 -Wall -Wextra -Werror -I "$root/firmware/src" \
  "$root/tests/host/test_diag.c" \
  "$root/firmware/src/diag_record.c" \
  -o "${out}_diag"
"${out}_diag"
rm -f "${out}_diag"
