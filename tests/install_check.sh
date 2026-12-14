#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1
#
# Install the build tree into a scratch prefix, then build and run a
# program with the installed caf and cafrun, the way a user would.  The
# GPI-2 library directory is removed from LD_LIBRARY_PATH, so the run
# only works if the installed libraries find GPI-2 on their own.
#
# Usage: install_check.sh BUILD_DIR GPI2_LIBDIR SOURCE.f90
set -eu
build=$1 gpi2_libdir=$2 src=$3
prefix=$(mktemp -d "$build/install-check.XXXXXX")
trap 'rm -rf "$prefix"' EXIT

cmake --install "$build" --prefix "$prefix" > /dev/null

ldpath=
IFS=: read -r -a dirs <<< "${LD_LIBRARY_PATH:-}"
for d in "${dirs[@]}"; do
  [ -n "$d" ] && [ "$(realpath -m "$d")" != "$(realpath -m "$gpi2_libdir")" ] &&
    ldpath=${ldpath:+$ldpath:}$d
done
export LD_LIBRARY_PATH=$ldpath

"$prefix/bin/caf" "$src" -o "$prefix/prog"
"$prefix/prog"
"$prefix/bin/cafrun" -n 2 "$prefix/prog"
