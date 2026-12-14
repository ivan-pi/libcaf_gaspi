# SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1

# The runtime, compiled once and linked into both libcaf_gaspi (GNU
# Fortran coarray ABI) and libprif_gaspi (PRIF).  It does not depend on
# libgfortran.  Moving the gfortran entry points out of these files into
# a front end of their own is the second step of the split (plan, P0).
add_library(caf_gaspi_runtime OBJECT
  accessor.cc
  am.cc
  atomics.cc
  collectives.cc
  error.cc
  heap.cc
  init.cc
  locks.cc
  register.cc
  rma.cc
  status.cc
  sync.cc
  teams.cc)

set_target_properties(caf_gaspi_runtime PROPERTIES
  POSITION_INDEPENDENT_CODE ON
  CXX_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON)
# LTO objects need an LTO link: only when every library that links them
# is linked by the GNU toolchain.
if(CAF_GASPI_IPO_OK AND (NOT CAF_GASPI_PRIF
    OR CMAKE_Fortran_COMPILER_ID STREQUAL "GNU"))
  set(CAF_GASPI_RUNTIME_IPO ON PARENT_SCOPE)
  set(runtime_ipo ON)
else()
  set(CAF_GASPI_RUNTIME_IPO OFF PARENT_SCOPE)
  set(runtime_ipo OFF)
endif()
set_target_properties(caf_gaspi_runtime PROPERTIES
  INTERPROCEDURAL_OPTIMIZATION ${runtime_ipo})

# The vendored GCC headers use GNU extensions (flexible array members in
# C++); include them as system headers so -Wpedantic stays quiet.
target_include_directories(caf_gaspi_runtime SYSTEM
  PUBLIC $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
  PUBLIC ${GPI2_INCLUDE_DIRS})
target_link_libraries(caf_gaspi_runtime PUBLIC ${GPI2_LIBRARY_SELECTED}
  Threads::Threads rt)
caf_gaspi_warnings(caf_gaspi_runtime)

if(CAF_GASPI_ENABLE_ASAN)
  target_compile_options(caf_gaspi_runtime PUBLIC -fsanitize=address
    -fno-omit-frame-pointer)
  target_link_options(caf_gaspi_runtime PUBLIC -fsanitize=address)
endif()

if(NOT CAF_GASPI_GFORTRAN_ABI)
  return()
endif()

add_library(caf_gaspi SHARED random.cc)
target_link_libraries(caf_gaspi PRIVATE caf_gaspi_runtime)
target_include_directories(caf_gaspi SYSTEM
  PUBLIC $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>)

set_target_properties(caf_gaspi PROPERTIES
  OUTPUT_NAME caf_gaspi
  VERSION ${PROJECT_VERSION}
  SOVERSION ${PROJECT_VERSION_MAJOR}
  CXX_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON
  INTERPROCEDURAL_OPTIMIZATION ${runtime_ipo})
caf_gaspi_warnings(caf_gaspi)

install(TARGETS caf_gaspi
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES ${PROJECT_SOURCE_DIR}/include/libcaf.h
  ${PROJECT_SOURCE_DIR}/include/gfc_descriptor.h
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/libcaf_gaspi)
