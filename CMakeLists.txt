# libcaf_gaspi: GNU Fortran coarray runtime library on top of GASPI (GPI-2).
# SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1

cmake_minimum_required(VERSION 3.20)
project(libcaf_gaspi VERSION 0.1.0 LANGUAGES C CXX Fortran)

include(GNUInstallDirs)

# Two libraries: libcaf_gaspi implements the GNU Fortran coarray ABI,
# libprif_gaspi the Parallel Runtime Interface for Fortran (PRIF) for
# the Fortran compiler of this build (e.g. flang or LFortran).
option(CAF_GASPI_GFORTRAN_ABI
  "Build libcaf_gaspi, the GNU Fortran coarray library (gfortran >= 16)" ON)
option(CAF_GASPI_PRIF
  "Build libprif_gaspi, the PRIF library, for this Fortran compiler" OFF)

# Only the GCC 16 coarray ABI (accessor based) is supported, so the
# Fortran compiler must be gfortran >= 16.  The library itself is plain
# C++20 behind a C ABI and may be built with another C++ compiler.
if(CAF_GASPI_GFORTRAN_ABI AND (NOT CMAKE_Fortran_COMPILER_ID STREQUAL "GNU"
   OR CMAKE_Fortran_COMPILER_VERSION VERSION_LESS 16))
  message(FATAL_ERROR
    "libcaf_gaspi needs gfortran >= 16, found "
    "${CMAKE_Fortran_COMPILER_ID} ${CMAKE_Fortran_COMPILER_VERSION}; "
    "for another compiler use -DCAF_GASPI_GFORTRAN_ABI=OFF "
    "-DCAF_GASPI_PRIF=ON")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

option(CAF_GASPI_USE_GPI2_DEBUG
  "Link libGPI2-dbg (argument checking) instead of libGPI2" OFF)
option(CAF_GASPI_ENABLE_ASAN "Build with AddressSanitizer" OFF)
option(CAF_GASPI_WERROR "Treat compiler warnings as errors" OFF)
option(CAF_GASPI_ENABLE_LTO
  "Link-time optimisation, so small helpers inline across files" ON)
option(CAF_GASPI_INFO
  "Build the caf_gaspi_info introspection module (libcaf_gaspi_info)" ON)
option(BUILD_TESTING "Build the tests" ON)

find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
# GPI-2 installs GPI2.pc into lib64/pkgconfig; GPI2_ROOT points at the
# installation prefix if it is not on PKG_CONFIG_PATH already.
set(GPI2_ROOT "$ENV{GPI2_ROOT}" CACHE PATH "GPI-2 installation prefix")
if(GPI2_ROOT)
  set(ENV{PKG_CONFIG_PATH}
    "${GPI2_ROOT}/lib64/pkgconfig:${GPI2_ROOT}/lib/pkgconfig:$ENV{PKG_CONFIG_PATH}")
endif()
pkg_check_modules(GPI2 REQUIRED GPI2>=1.8)
if(CAF_GASPI_USE_GPI2_DEBUG)
  find_library(GPI2_LIBRARY_SELECTED NAMES GPI2-dbg
    HINTS ${GPI2_LIBRARY_DIRS} NO_DEFAULT_PATH REQUIRED)
else()
  find_library(GPI2_LIBRARY_SELECTED NAMES GPI2
    HINTS ${GPI2_LIBRARY_DIRS} NO_DEFAULT_PATH REQUIRED)
endif()
get_filename_component(GPI2_LIBDIR "${GPI2_LIBRARY_SELECTED}" DIRECTORY)
find_program(GASPI_RUN gaspi_run HINTS ${GPI2_PREFIX}/bin)
message(STATUS "GPI-2 ${GPI2_VERSION}: ${GPI2_LIBRARY_SELECTED}")
# Installed libraries keep the RUNPATH to GPI-2 (and any other library
# linked from outside the system directories).  A program's own RUNPATH
# does not apply to the libraries it loads, so without this an installed
# libcaf_gaspi.so cannot find libGPI2.so.0 unless LD_LIBRARY_PATH is set.
set(CMAKE_INSTALL_RPATH_USE_LINK_PATH ON)

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/${CMAKE_INSTALL_LIBDIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/${CMAKE_INSTALL_LIBDIR})
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/${CMAKE_INSTALL_BINDIR})

if(CAF_GASPI_ENABLE_LTO)
  include(CheckIPOSupported)
  check_ipo_supported(RESULT CAF_GASPI_IPO_OK OUTPUT ipo_msg LANGUAGES CXX)
  if(NOT CAF_GASPI_IPO_OK)
    message(STATUS "LTO not available: ${ipo_msg}")
  endif()
endif()
# LTO objects of the runtime need an LTO link: only when every library
# that links them is linked by the GNU toolchain.
set(CAF_GASPI_RUNTIME_IPO OFF)
if(CAF_GASPI_IPO_OK AND (NOT CAF_GASPI_PRIF
    OR CMAKE_Fortran_COMPILER_ID STREQUAL "GNU"))
  set(CAF_GASPI_RUNTIME_IPO ON)
endif()

include(cmake/Warnings.cmake)

add_subdirectory(src)
if(CAF_GASPI_PRIF)
  add_subdirectory(src/prif)
endif()
if(CAF_GASPI_INFO AND CAF_GASPI_GFORTRAN_ABI)
  add_subdirectory(info)
endif()
add_subdirectory(tools)

if(BUILD_TESTING)
  enable_testing()
  if(CAF_GASPI_GFORTRAN_ABI)
    add_subdirectory(tests)
    add_subdirectory(docs/examples/hybrid-jacobi)
  endif()
  if(CAF_GASPI_PRIF)
    add_subdirectory(tests/prif)
  endif()
endif()
