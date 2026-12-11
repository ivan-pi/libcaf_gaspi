#!/bin/bash
# Run clang-tidy on the given source files (default: all of src/) using
# the compilation database of a CMake build directory.
# Usage: scripts/run-clang-tidy.sh [files...]
# Environment: BUILD_DIR (default: build), CLANG_TIDY (default: clang-tidy).
set -euo pipefail

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
build_dir="${BUILD_DIR:-$root/build}"
tidy="${CLANG_TIDY:-$(command -v clang-tidy || command -v clang-tidy-20 || true)}"

if [ -z "$tidy" ]; then
  echo "run-clang-tidy.sh: clang-tidy not found (set CLANG_TIDY)" >&2
  exit 1
fi
if [ ! -f "$build_dir/compile_commands.json" ]; then
  echo "run-clang-tidy.sh: $build_dir/compile_commands.json missing;" \
    "configure with cmake -B build first" >&2
  exit 1
fi

files=()
for f in "$@"; do
  case "$f" in
    *.cc) files+=("$f") ;;
  esac
done
if [ ${#files[@]} -eq 0 ] && [ $# -eq 0 ]; then
  mapfile -t files < <(ls "$root"/src/*.cc)
fi
[ ${#files[@]} -gt 0 ] || exit 0

# GCC 16 headers are newer than clang's defaults; point clang at the
# same standard library the build uses and silence GCC-only flags.
exec "$tidy" -p "$build_dir" --quiet \
  --extra-arg=-Wno-unknown-warning-option \
  --extra-arg=-Wno-gnu-flexible-array-initializer \
  "${files[@]}"
