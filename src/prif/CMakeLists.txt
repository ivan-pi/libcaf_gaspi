# SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1
#
# libprif_gaspi: the PRIF implementation, built for the Fortran compiler
# of this build (gfortran, flang or LFortran), because .mod files and
# the names of module procedures are specific to each compiler.
#
# Until the runtime is split into a compiler-neutral core (plan, P0) it
# compiles the C++ sources of libcaf_gaspi a second time, without the
# parts that need libgfortran.

set(prif_runtime_sources accessor am atomics collectives error heap init
  locks register rma status sync teams)
list(TRANSFORM prif_runtime_sources PREPEND ${PROJECT_SOURCE_DIR}/src/)
list(TRANSFORM prif_runtime_sources APPEND .cc)

add_library(prif_gaspi SHARED
  ${prif_runtime_sources}
  libcaf_compat.cc
  prif_access_s.F90
  prif_cfi.c
  prif.F90
  prif_common_s.F90
  prif_collectives_s.F90
  prif_memory_s.F90
  prif_runtime.cc
  prif_startup_s.F90
  prif_teams_s.F90)

set_target_properties(prif_gaspi PROPERTIES
  OUTPUT_NAME prif_gaspi
  VERSION ${PROJECT_VERSION}
  SOVERSION ${PROJECT_VERSION_MAJOR}
  C_VISIBILITY_PRESET hidden
  CXX_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON
  LINKER_LANGUAGE CXX
  Fortran_MODULE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/mod)

target_include_directories(prif_gaspi SYSTEM
  PRIVATE ${PROJECT_SOURCE_DIR}/include ${GPI2_INCLUDE_DIRS})
target_include_directories(prif_gaspi
  INTERFACE $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/mod>)
# prif_cfi.c reads the Fortran compiler's C descriptors, so it needs that
# compiler's ISO_Fortran_binding.h.  GCC finds gfortran's by itself; for
# other compilers look next to the compiler, or set PRIF_CFI_INCLUDE_DIR.
if(NOT CMAKE_Fortran_COMPILER_ID STREQUAL "GNU")
  get_filename_component(fc_prefix "${CMAKE_Fortran_COMPILER}" DIRECTORY)
  get_filename_component(fc_prefix "${fc_prefix}" DIRECTORY)
  find_path(PRIF_CFI_INCLUDE_DIR ISO_Fortran_binding.h
    HINTS ${fc_prefix}/include/flang ${fc_prefix}/include
      ${fc_prefix}/libasr/runtime
    NO_DEFAULT_PATH)
  if(NOT PRIF_CFI_INCLUDE_DIR)
    message(FATAL_ERROR "ISO_Fortran_binding.h of ${CMAKE_Fortran_COMPILER} "
      "not found; set PRIF_CFI_INCLUDE_DIR")
  endif()
  message(STATUS "prif: ${PRIF_CFI_INCLUDE_DIR}/ISO_Fortran_binding.h")
  set_source_files_properties(prif_cfi.c PROPERTIES
    INCLUDE_DIRECTORIES "${PRIF_CFI_INCLUDE_DIR}")
endif()

target_link_libraries(prif_gaspi PRIVATE ${GPI2_LIBRARY_SELECTED}
  Threads::Threads rt)

caf_gaspi_warnings(prif_gaspi)

if(CMAKE_Fortran_COMPILER_ID STREQUAL "LFortran")
  # Without --separate-compilation LFortran emits no code for the module
  # procedures; the code relies on standard reallocation on assignment.
  target_compile_options(prif_gaspi PRIVATE
    $<$<COMPILE_LANGUAGE:Fortran>:--separate-compilation --realloc-lhs-arrays>)
endif()

install(TARGETS prif_gaspi
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/mod/
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/prif_gaspi/${CMAKE_Fortran_COMPILER_ID}
  FILES_MATCHING PATTERN "*.mod")
