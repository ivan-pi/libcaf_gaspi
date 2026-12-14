# SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1
#
# caf_gaspi_info: optional, non-portable introspection module on top of
# libcaf_gaspi (docs/plan.md, M9).  Not part of the coarray ABI.

add_library(caf_gaspi_info SHARED caf_gaspi_info.F90 topology.cc)
set_target_properties(caf_gaspi_info PROPERTIES
  VERSION ${PROJECT_VERSION}
  SOVERSION ${PROJECT_VERSION_MAJOR}
  CXX_VISIBILITY_PRESET hidden
  Fortran_MODULE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/mod)
target_include_directories(caf_gaspi_info
  PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/mod>
  PRIVATE ${PROJECT_SOURCE_DIR}/include)
target_compile_definitions(caf_gaspi_info PRIVATE
  $<$<COMPILE_LANGUAGE:Fortran>:CAF_GASPI_VERSION="${PROJECT_VERSION}">)
target_compile_options(caf_gaspi_info PRIVATE
  $<$<COMPILE_LANGUAGE:Fortran>:-fcoarray=lib>)
caf_gaspi_warnings(caf_gaspi_info)
target_link_libraries(caf_gaspi_info PUBLIC caf_gaspi)

install(TARGETS caf_gaspi_info
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
# gfortran module files depend on the compiler version.
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/mod/caf_gaspi_info.mod
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/libcaf_gaspi)
