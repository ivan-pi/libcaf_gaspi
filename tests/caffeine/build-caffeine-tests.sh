#!/bin/bash
# Build Caffeine's PRIF test suite against our prif module.
#
# Usage: build-caffeine-tests.sh -p PRIF_BUILD_DIR [-c FC] [-C CC]
#                                [-o OUT_DIR] [-s SRC_DIR]
#
# The suite (github.com/BerkeleyLab/caffeine, test/) talks to the runtime
# only through "use prif" and PRIF's bind(C) procedures, so it builds
# against any PRIF implementation.  The script clones Caffeine, julienne
# and assert at pinned versions into SRC_DIR (default OUT_DIR/src),
# compiles them with FC (default gfortran) against the prif module of
# the CMake build PRIF_BUILD_DIR (CAF_GASPI_PRIF=ON, same compiler), and
# links OUT_DIR/caffeine_tests with its libprif_gaspi.  Run it with
# cafrun; --contains <text> selects tests.
#
# Caffeine is BSD-3-Clause-LBNL; it is fetched, never vendored.

set -eu

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
fc=gfortran
cc=""
out_dir="$PWD/caffeine-tests"
src_dir=""
prif_build=""

caffeine_rev=4b04d1903041feaee06bc7147ea5e8ab7d5d5ccd  # PRIF 0.8
julienne_tag=4.1.2
assert_tag=3.2.0

while getopts "c:C:o:s:p:" opt; do
  case "$opt" in
    c) fc="$OPTARG" ;;
    C) cc="$OPTARG" ;;
    o) out_dir="$OPTARG" ;;
    s) src_dir="$OPTARG" ;;
    p) prif_build=$(cd "$OPTARG" && pwd) ;;
    *) exit 2 ;;
  esac
done
src_dir="${src_dir:-$out_dir/src}"
mkdir -p "$out_dir" "$src_dir"
out_dir=$(cd "$out_dir" && pwd)
src_dir=$(cd "$src_dir" && pwd)

if [ -z "$cc" ]; then
  case "$("$fc" --version 2>&1 | head -1)" in
    *flang*) cc=clang ;;
    *) cc="$(dirname "$(command -v "$fc")")/gcc" ;;
  esac
fi

fetch() {  # fetch NAME URL REV
  local dir="$src_dir/$1"
  if [ ! -d "$dir/.git" ]; then
    git clone -q "$2" "$dir"
  fi
  git -C "$dir" -c advice.detachedHead=false checkout -q "$3"
}
fetch caffeine https://github.com/BerkeleyLab/caffeine.git "$caffeine_rev"
fetch julienne https://github.com/berkeleylab/julienne.git "$julienne_tag"
fetch assert https://github.com/berkeleylab/assert.git "$assert_tag"

c="$src_dir/caffeine"
j="$src_dir/julienne"
a="$src_dir/assert"

# The flags Caffeine's install.sh uses for its tests and their
# dependencies (multi-image support in julienne through PRIF callbacks).
flags=(-cpp -O0
       -DHAVE_MULTI_IMAGE_SUPPORT -DJULIENNE_PARALLEL_CALLBACKS
       -Dassert_m=caf_caffeine_assert_m
       -I"$c/include" -I"$j/include" -I"$a/include" -I"$c/test"
       -I"$out_dir")
case "$("$fc" --version 2>&1 | head -1)" in
  # The harness passes internal procedures around; heap trampolines let
  # it run where the stack is not executable (e.g. GitHub's runners).
  *GNU*) flags+=(-ffree-line-length-none -ftrampoline-impl=heap) ;;
esac

files=("$a/src/assert_m.F90" "$j/src/julienne_m.F90" "$j"/src/julienne/*.F90
       "$c/src/caffeine/unit_test_parameters_m.F90")
libs=()
if [ -n "$prif_build" ]; then
  flags+=(-I"$prif_build/src/prif/mod")
  # A non-executable stack, as on CI runners, also when run locally.
  libs=(-L"$prif_build/lib" -lprif_gaspi -Wl,-rpath,"$prif_build/lib"
        -Wl,-z,noexecstack)
else
  echo "build-caffeine-tests.sh: -p PRIF_BUILD_DIR is required" >&2
  exit 2
fi
for f in "$c"/test/*.F90; do
  case "$(basename "$f")" in
    test-utils.F90 | test-uses-alloc.F90) ;;  # included, not compiled
    *) files+=("$f") ;;
  esac
done

# Compile in passes until nothing more compiles: simpler than working
# out the module dependency order of three projects.
cd "$out_dir"
todo=("${files[@]}")
while :; do
  left=()
  progress=0
  for f in "${todo[@]}"; do
    obj=$(basename "${f%.*}").o
    if "$fc" "${flags[@]}" -c "$f" -o "$obj" > "$obj.log" 2>&1; then
      progress=1
    else
      left+=("$f")
    fi
  done
  todo=("${left[@]+"${left[@]}"}")
  [ ${#todo[@]} -eq 0 ] || [ $progress -eq 0 ] && break
done
if [ ${#todo[@]} -ne 0 ]; then
  for f in "${todo[@]}"; do
    echo "FAILED: $f (see $out_dir/$(basename "${f%.*}").o.log)"
  done
  exit 1
fi

"$cc" -c "$c/test/prif_support_test.c" -o prif_support_test.o
"$fc" ./*.o "${libs[@]+"${libs[@]}"}" -o caffeine_tests
echo "built $out_dir/caffeine_tests"
