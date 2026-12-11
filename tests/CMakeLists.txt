# SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1

set(CAFRUN ${PROJECT_BINARY_DIR}/${CMAKE_INSTALL_BINDIR}/cafrun)
set(EXPECT_EXIT ${CMAKE_CURRENT_SOURCE_DIR}/expect_exit.sh)
set(CAF_TEST_IMAGES 1 2 4 7 CACHE STRING
  "Image counts every Fortran test runs with")

# caf_test(NAME [EXIT_CODE code])
function(caf_test name)
  cmake_parse_arguments(T "" "EXIT_CODE" "" ${ARGN})
  if(NOT DEFINED T_EXIT_CODE)
    set(T_EXIT_CODE 0)
  endif()
  add_executable(${name} fortran/${name}.f90)
  target_compile_options(${name} PRIVATE -fcoarray=lib)
  target_link_libraries(${name} PRIVATE caf_gaspi)
  foreach(n IN LISTS CAF_TEST_IMAGES)
    add_test(NAME ${name}.np${n}
      COMMAND ${EXPECT_EXIT} ${T_EXIT_CODE} ${CAFRUN} -n ${n}
              $<TARGET_FILE:${name}>)
    # GPI-2 uses fixed TCP ports, so runs must not overlap.
    set_tests_properties(${name}.np${n} PROPERTIES TIMEOUT 60
      RESOURCE_LOCK gaspi_ports
      PROCESSORS ${n} LABELS "fortran;np${n}")
  endforeach()
endfunction()

caf_test(hello)
caf_test(sync_all_loop)
caf_test(alloc_dealloc)
caf_test(stop_code EXIT_CODE 3)
caf_test(error_stop EXIT_CODE 7)
caf_test(heap_exhausted)

# A program started without any launcher runs as a single image.
add_test(NAME hello.standalone COMMAND $<TARGET_FILE:hello>)
set_tests_properties(hello.standalone PROPERTIES TIMEOUT 60
  RESOURCE_LOCK gaspi_ports
  PASS_REGULAR_EXPRESSION "Hello from image 1 of 1")
