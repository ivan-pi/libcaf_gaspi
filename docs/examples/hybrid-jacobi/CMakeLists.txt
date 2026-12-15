# SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1
# Hybrid GASPI + coarray Jacobi examples (README.md), built and run
# with the tests so that they keep working.

set(CAFRUN ${PROJECT_BINARY_DIR}/${CMAKE_INSTALL_BINDIR}/cafrun)

# Scenario 1: Fortran main program, GASPI kernel in C++.
add_executable(jacobi_fortran_main fortran_main.f90 jacobi_gaspi.cc)
target_compile_options(jacobi_fortran_main PRIVATE
  $<$<COMPILE_LANGUAGE:Fortran>:-fcoarray=lib>)
target_include_directories(jacobi_fortran_main SYSTEM PRIVATE
  ${GPI2_INCLUDE_DIRS})
target_link_libraries(jacobi_fortran_main PRIVATE caf_gaspi
  ${GPI2_LIBRARY_SELECTED})
set_target_properties(jacobi_fortran_main PROPERTIES
  LINKER_LANGUAGE Fortran)

# Scenario 2: C main program, coarray kernel in Fortran.
add_executable(jacobi_c_main c_main.c jacobi_coarray.f90)
target_compile_options(jacobi_c_main PRIVATE
  $<$<COMPILE_LANGUAGE:Fortran>:-fcoarray=lib>)
target_link_libraries(jacobi_c_main PRIVATE caf_gaspi m)
set_target_properties(jacobi_c_main PROPERTIES
  LINKER_LANGUAGE Fortran
  Fortran_MODULE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/mod)

foreach(prog IN ITEMS jacobi_fortran_main jacobi_c_main)
  foreach(n IN LISTS CAF_TEST_IMAGES)
    add_test(NAME example.${prog}.np${n}
      COMMAND ${CAFRUN} -n ${n} $<TARGET_FILE:${prog}>)
    set_tests_properties(example.${prog}.np${n} PROPERTIES TIMEOUT 60
      PROCESSORS ${n} LABELS "gaspi;example;np${n}")
  endforeach()
endforeach()
