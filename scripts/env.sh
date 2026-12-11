# Source this file to use the locally built GCC and GPI-2:
#   source scripts/env.sh
# Override GCC_ROOT / GPI2_ROOT to use other installations.
export GCC_ROOT="${GCC_ROOT:-$HOME/opt/gcc-16.2}"
export GPI2_ROOT="${GPI2_ROOT:-$HOME/opt/gpi2-1.8.0-tcp}"
if [ -x "$GCC_ROOT/bin/gfortran" ]; then
  export PATH="$GCC_ROOT/bin:$PATH"
  export LD_LIBRARY_PATH="$GCC_ROOT/lib64${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
  export CC=gcc CXX=g++ FC=gfortran
else
  echo "env.sh: $GCC_ROOT not found, using gcc-16/g++-16/gfortran-16" >&2
  export CC=gcc-16 CXX=g++-16 FC=gfortran-16
fi
export PATH="$GPI2_ROOT/bin:$PATH"
export PKG_CONFIG_PATH="$GPI2_ROOT/lib64/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
