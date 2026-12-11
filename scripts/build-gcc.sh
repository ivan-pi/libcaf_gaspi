#!/bin/bash
# Build and install a GCC release with C, C++ and Fortran.
# Usage: scripts/build-gcc.sh [version]   (default 16.2.0)
# Environment: SRC_DIR (default ~/src), PREFIX (default ~/opt/gcc-<major.minor>),
#              JOBS (default 8; GCC needs about 1-2 GB of RAM per job).
set -euo pipefail

version="${1:-16.2.0}"
src_dir="${SRC_DIR:-$HOME/src}"
prefix="${PREFIX:-$HOME/opt/gcc-${version%.*}}"
jobs="${JOBS:-8}"
url="https://ftp.gnu.org/gnu/gcc/gcc-$version/gcc-$version.tar.xz"

mkdir -p "$src_dir"
cd "$src_dir"
if [ ! -d "gcc-$version" ]; then
  wget -nc "$url"
  # Verify against the checksums published by the GCC project.
  curl -fsSL "https://gcc.gnu.org/pub/gcc/releases/gcc-$version/sha512.sum" \
    | grep " gcc-$version.tar.xz\$" | sha512sum -c -
  tar xf "gcc-$version.tar.xz"
  (cd "gcc-$version" && ./contrib/download_prerequisites)
fi
mkdir -p "build-gcc-$version"
cd "build-gcc-$version"
"../gcc-$version/configure" --prefix="$prefix" \
  --enable-languages=c,c++,fortran --disable-multilib --disable-bootstrap
make -j"$jobs"
make install
echo "GCC installed in $prefix"
