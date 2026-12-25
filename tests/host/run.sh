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
