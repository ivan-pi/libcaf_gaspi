#!/bin/bash
# Run the run-time tests of GCC's coarray testsuite
# (gcc/testsuite/gfortran.dg/coarray) against libcaf_gaspi.
#
# Usage: run-gcc-coarray-tests.sh [-b BUILD_DIR] [-s TESTSUITE_DIR]
#                                 [-n "1 2 8"] [-o OUT_DIR] [tests...]
#
# Each test with "dg-do run" is compiled once with the caf wrapper
# (-O2 plus its dg-options) and run with every image count.  A test
# marked dg-shouldfail must exit with a nonzero status.  Results go to
# OUT_DIR/results.txt, one "STATUS test images" line per run, and a
# summary is printed.  dg-additional-sources are compiled with the test;
# tests that need dg-compile-aux-modules are reported as UNSUPPORTED.

set -u

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
build_dir="$root/build"
suite="${GCC_SRC:-$HOME/src/gcc-16.2.0}/gcc/testsuite/gfortran.dg/coarray"
images="1 2 8"
out_dir=""
timeout_s="${CAF_TEST_TIMEOUT:-180}"

while getopts "b:s:n:o:" opt; do
  case "$opt" in
    b) build_dir="$OPTARG" ;;
    s) suite="$OPTARG" ;;
    n) images="$OPTARG" ;;
    o) out_dir="$OPTARG" ;;
    *) exit 2 ;;
  esac
done
shift $((OPTIND - 1))

build_dir=$(readlink -f "$build_dir")
suite=$(readlink -f "$suite")
caf="$build_dir/bin/caf"
cafrun="$build_dir/bin/cafrun"
[ -x "$caf" ] || { echo "no caf wrapper in $build_dir/bin" >&2; exit 2; }
[ -d "$suite" ] || { echo "testsuite not found: $suite" >&2; exit 2; }
out_dir="${out_dir:-$build_dir/gcc-coarray}"
mkdir -p "$out_dir"
out_dir=$(readlink -f "$out_dir")
results="$out_dir/results.txt"
: > "$results"

if [ $# -gt 0 ]; then
  tests=()
  for t in "$@"; do tests+=("$suite/$t"); done
else
  mapfile -t tests < <(ls "$suite"/*.[fF] "$suite"/*.[fF]90 "$suite"/*.[fF]08 2> /dev/null | sort)
fi

# Contents of all "{ dg-NAME ... }" directives, braces stripped.
directive ()
{
  sed -n "s/.*{ *dg-$1 *\(.*\)}.*/\1/p" "$2"
}

for src in "${tests[@]}"; do
  name=$(basename "$src")
  grep -q 'dg-do run' "$src" || continue
  if grep -qE 'dg-compile-aux-modules' "$src"; then
    echo "UNSUPPORTED $name -" >> "$results"
    continue
  fi
  # dg-additional-sources: compiled after the main file, in order.
  extra=()
  for f in $(directive additional-sources "$src"); do
    extra+=("$suite/$f")
  done
  opts=$(directive options "$src" | sed 's/{.*//; s/"//g' | tr '\n' ' ')
  opts="$opts $(directive additional-options "$src" | grep -v 'target' | sed 's/"//g' | tr '\n' ' ')"
  opts=$(echo "$opts" | sed 's/-fdump-tree-[a-z]*//g')
  shouldfail=0
  grep -q 'dg-shouldfail' "$src" && shouldfail=1

  exe="$out_dir/${name%.*}"
  log="$out_dir/${name%.*}.log"
  # shellcheck disable=SC2086
  if ! (cd "$out_dir" && "$caf" -O2 -w $opts "$src" "${extra[@]}" -o "$exe") > "$log" 2>&1; then
    echo "COMPILE-FAIL $name -" >> "$results"
    continue
  fi
  for n in $images; do
    # setsid: a timeout kills the whole job, every image included.
    timeout -k 5 "$timeout_s" setsid "$cafrun" -n "$n" "$exe" >> "$log" 2>&1 < /dev/null
    rc=$?
    if [ "$rc" -eq 124 ] || [ "$rc" -eq 137 ]; then
      status=TIMEOUT
    elif { [ "$shouldfail" -eq 0 ] && [ "$rc" -eq 0 ]; } \
      || { [ "$shouldfail" -eq 1 ] && [ "$rc" -ne 0 ]; }; then
      status=PASS
    else
      status=FAIL
    fi
    echo "$status $name $n" >> "$results"
    # Clean up leftovers of a killed run before the next one.
    pkill -f "^$exe" 2> /dev/null
  done
done

echo "Results in $results"
awk '{print $1}' "$results" | sort | uniq -c
