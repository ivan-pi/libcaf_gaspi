#!/bin/bash
# Build and install GPI-2 with the TCP (Ethernet) device for development
# on a single machine.
# Usage: scripts/build-gpi2.sh [version]   (default v1.8.0)
# With GCC >= 15 pass CFLAGS="-O2 -std=gnu17": GPI-2 1.8.0 uses
# implicit declarations, which are errors in C23.
# Environment: SRC_DIR (default ~/src), PREFIX (default ~/opt/gpi2-<ver>-tcp),
#              JOBS (default 8).
set -euo pipefail

# Resolve before changing directory.
patch_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/../patches" && pwd)"

version="${1:-v1.8.0}"
src_dir="${SRC_DIR:-$HOME/src}"
prefix="${PREFIX:-$HOME/opt/gpi2-${version#v}-tcp}"
jobs="${JOBS:-8}"
tree="$src_dir/GPI-2-${version#v}"

mkdir -p "$src_dir"
if [ ! -d "$tree" ]; then
  git clone --branch "$version" --depth 1 \
    https://github.com/cc-hpc-itwm/GPI-2 "$tree"
fi
cd "$tree"
# Local fixes, see patches/README.md.
for p in "$patch_dir"/gpi2-"${version#v}"-*.patch; do
  [ -e "$p" ] || continue
  if git apply --check "$p" 2> /dev/null; then
    git apply "$p"
    echo "applied $(basename "$p")"
  fi
done
./autogen.sh
CC="${CC:-gcc}" FC="${FC:-gfortran}" \
  ./configure --prefix="$prefix" --with-ethernet
make -j"$jobs"
make install
echo "GPI-2 installed in $prefix"
