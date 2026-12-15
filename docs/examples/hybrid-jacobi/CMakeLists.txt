# SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1
# Hybrid GASPI + coarray Jacobi examples (README.md), built and run
# with the tests so that they keep working.

set(CAFRUN ${PROJECT_BINARY_DIR}/${CMAKE_INSTALL_BINDIR}/cafrun)

# Scenario 1: Fortran main program, GASPI kernel in C++.
add_executable(jacobi_fortran_main fortran_main.f90 jacobi_gaspi.cc)
# Scenario 2: GASPI main program in C++, coarray kernel in Fortran.
add_executable(jacobi_gaspi_main gaspi_main.cc jacobi_coarray.f90)

foreach(prog IN ITEMS jacobi_fortran_main jacobi_gaspi_main)
  target_compile_options(${prog} PRIVATE
    $<$<COMPILE_LANGUAGE:Fortran>:-fcoarray=lib>)
  target_include_directories(${prog} SYSTEM PRIVATE ${GPI2_INCLUDE_DIRS})
  target_link_libraries(${prog} PRIVATE caf_gaspi ${GPI2_LIBRARY_SELECTED})
  set_target_properties(${prog} PROPERTIES
    LINKER_LANGUAGE Fortran
    Fortran_MODULE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/mod)
endforeach()

# gaspi_main.cc builds C descriptors with gfortran's
# ISO_Fortran_binding.h, which g++ finds by itself but Clang does not.
execute_process(
  COMMAND ${CMAKE_Fortran_COMPILER} -print-file-name=ISO_Fortran_binding.h
  OUTPUT_VARIABLE cfi_header OUTPUT_STRIP_TRAILING_WHITESPACE)
if(IS_ABSOLUTE "${cfi_header}")
  get_filename_component(cfi_dir "${cfi_header}" DIRECTORY)
  target_include_directories(jacobi_gaspi_main SYSTEM PRIVATE ${cfi_dir})
endif()

foreach(prog IN ITEMS jacobi_fortran_main jacobi_gaspi_main)
  foreach(n IN LISTS CAF_TEST_IMAGES)
    add_test(NAME example.${prog}.np${n}
      COMMAND ${CAFRUN} -n ${n} $<TARGET_FILE:${prog}>)
    set_tests_properties(example.${prog}.np${n} PROPERTIES TIMEOUT 60
      PROCESSORS ${n} LABELS "gaspi;example;np${n}")
  endforeach()
endforeach()
