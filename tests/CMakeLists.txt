# SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1

set(CAFRUN ${PROJECT_BINARY_DIR}/${CMAKE_INSTALL_BINDIR}/cafrun)
set(EXPECT_EXIT ${CMAKE_CURRENT_SOURCE_DIR}/expect_exit.sh)
set(CAF_TEST_IMAGES 1 2 4 7 CACHE STRING
  "Image counts every Fortran test runs with")

# The same programs also run against GCC's own libcaf_shmem, when the
# Fortran compiler provides it, to check that the tests themselves are
# right and that both libraries agree.
execute_process(
  COMMAND ${CMAKE_Fortran_COMPILER} -print-file-name=libcaf_shmem.a
  OUTPUT_VARIABLE CAF_SHMEM_LIBRARY OUTPUT_STRIP_TRAILING_WHITESPACE)
if(IS_ABSOLUTE "${CAF_SHMEM_LIBRARY}" AND EXISTS "${CAF_SHMEM_LIBRARY}")
  set(CAF_TEST_SHMEM_DEFAULT ON)
else()
  set(CAF_TEST_SHMEM_DEFAULT OFF)
endif()
option(CAF_TEST_SHMEM "Also run the tests against GCC's libcaf_shmem"
  ${CAF_TEST_SHMEM_DEFAULT})
if(CAF_TEST_SHMEM)
  message(STATUS "Tests also run against ${CAF_SHMEM_LIBRARY}")
endif()

# caf_test(NAME [EXIT_CODE code] [GASPI_ONLY] [SHMEM_BROKEN_FROM n]
#          [IMAGES n...])
#   EXIT_CODE  expected exit status with libcaf_gaspi; with libcaf_shmem,
#              which reports any failing image as status 1, a nonzero
#              EXIT_CODE means "any nonzero status".
#   GASPI_ONLY the test checks libcaf_gaspi-specific behaviour.
#   IMAGES     image counts to run with (default CAF_TEST_IMAGES).
#   SHMEM_BROKEN_FROM  libcaf_shmem misbehaves from this many images on;
#              those runs are disabled (see docs/shmem-differences.md).
function(caf_test name)
  cmake_parse_arguments(T "GASPI_ONLY" "EXIT_CODE;SHMEM_BROKEN_FROM" "IMAGES" ${ARGN})
  if(NOT DEFINED T_EXIT_CODE)
    set(T_EXIT_CODE 0)
  endif()
  if(NOT DEFINED T_IMAGES)
    set(T_IMAGES ${CAF_TEST_IMAGES})
  endif()
  add_executable(${name} fortran/${name}.f90)
  target_compile_options(${name} PRIVATE -fcoarray=lib)
  target_link_libraries(${name} PRIVATE caf_gaspi)
  foreach(n IN LISTS T_IMAGES)
    add_test(NAME ${name}.np${n}
      COMMAND ${EXPECT_EXIT} ${T_EXIT_CODE} ${CAFRUN} -n ${n}
              $<TARGET_FILE:${name}>)
    set_tests_properties(${name}.np${n} PROPERTIES TIMEOUT 60
      PROCESSORS ${n} LABELS "gaspi;fortran;np${n}")
  endforeach()

  if(CAF_TEST_SHMEM AND NOT T_GASPI_ONLY)
    set(shmem_exit ${T_EXIT_CODE})
    if(NOT T_EXIT_CODE STREQUAL "0")
      set(shmem_exit nonzero)
    endif()
    add_executable(${name}_shmem fortran/${name}.f90)
    set_target_properties(${name}_shmem PROPERTIES
      Fortran_MODULE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/shmem_mod)
    target_compile_options(${name}_shmem PRIVATE -fcoarray=lib)
    target_link_libraries(${name}_shmem PRIVATE ${CAF_SHMEM_LIBRARY}
      Threads::Threads rt)
    foreach(n IN LISTS T_IMAGES)
      add_test(NAME ${name}.shmem.np${n}
        COMMAND ${EXPECT_EXIT} ${shmem_exit} $<TARGET_FILE:${name}_shmem>)
      set_tests_properties(${name}.shmem.np${n} PROPERTIES TIMEOUT 60
        ENVIRONMENT "GFORTRAN_NUM_IMAGES=${n}"
        PROCESSORS ${n} LABELS "shmem;fortran;np${n}")
      if(DEFINED T_SHMEM_BROKEN_FROM AND n GREATER_EQUAL T_SHMEM_BROKEN_FROM)
        set_tests_properties(${name}.shmem.np${n} PROPERTIES DISABLED ON)
      endif()
    endforeach()
  endif()
endfunction()

caf_test(hello)
caf_test(sync_all_loop)
caf_test(alloc_dealloc)
caf_test(stop_code EXIT_CODE 3)
# libcaf_shmem 16.2 hangs: the other images stay in SYNC ALL.
caf_test(error_stop EXIT_CODE 7 SHMEM_BROKEN_FROM 2)
# libcaf_shmem has no fixed heap and the allocation succeeds lazily.
caf_test(heap_exhausted GASPI_ONLY)
# libcaf_shmem 16.2 crashes intermittently (SIGSEGV) on these transfers.
caf_test(large_transfer IMAGES 1 2 4 SHMEM_BROKEN_FROM 1)
caf_test(get_put_scalar)
caf_test(get_put_array)
caf_test(alloc_coarray_access)
caf_test(derived_type_access)
caf_test(sync_images)
# libcaf_shmem 16.2 does not report STAT_LOCKED when an image locks a
# lock it already holds, and then hangs.
caf_test(locks_critical SHMEM_BROKEN_FROM 1)
caf_test(events)
caf_test(atomics)
caf_test(atomic_lanes)
caf_test(collectives)
# libcaf_shmem 16.2 breaks F2023 16.9.167 cases (ii) and (iv).
caf_test(random_init SHMEM_BROKEN_FROM 1)
# libcaf_shmem 16.2 does not resolve TEAM_NUMBER= to a sibling team and
# leaves coarrays allocated in a team allocated after END TEAM.
caf_test(teams SHMEM_BROKEN_FROM 1)
# Failed and stopped images (meaningful with 3 or more images).
# libcaf_shmem 16.2 returns FAILED_IMAGES/STOPPED_IMAGES with bounds
# 1:n, which gfortran reads as one element too many.
caf_test(fail_image SHMEM_BROKEN_FROM 2)
caf_test(stopped_image SHMEM_BROKEN_FROM 2)
# The killed image ends the job with status 137 (SIGKILL).
caf_test(killed_image EXIT_CODE nonzero GASPI_ONLY IMAGES 4 7)
caf_test(access_failed GASPI_ONLY IMAGES 4 7)
caf_test(collective_failed GASPI_ONLY IMAGES 4 7)
# libcaf_shmem 16.2 supports only integer and real(4/8) in CO_SUM,
# CO_MIN and CO_MAX.
caf_test(collectives_more_types GASPI_ONLY)
caf_test(broadcast_alloc_comp GASPI_ONLY)
caf_test(failed_holder GASPI_ONLY IMAGES 3 4 7)
caf_test(critical_teams IMAGES 2 4)
caf_test(error_stop_high EXIT_CODE 200 GASPI_ONLY IMAGES 2 4)
caf_test(callback_crossed IMAGES 2 4)
# libcaf_shmem 16.2 puts such components in its shared heap too.
caf_test(component_assign SHMEM_BROKEN_FROM 2)
caf_test(move_alloc_coarray)
caf_test(failed_atomics GASPI_ONLY IMAGES 2 4)
caf_test(barrier_failed GASPI_ONLY IMAGES 4 7)

# A program started without any launcher runs as a single image.
add_test(NAME hello.standalone COMMAND $<TARGET_FILE:hello>)
set_tests_properties(hello.standalone PROPERTIES TIMEOUT 60
  PASS_REGULAR_EXPRESSION "Hello from image 1 of 1")

# The optional introspection module.
if(TARGET caf_gaspi_info)
  caf_test(introspection GASPI_ONLY)
  target_link_libraries(introspection PRIVATE caf_gaspi_info)
  add_test(NAME introspection.standalone COMMAND $<TARGET_FILE:introspection>)
  set_tests_properties(introspection.standalone PROPERTIES TIMEOUT 60
    PASS_REGULAR_EXPRESSION "introspection: ok")
endif()

# A GASPI program that runs a coarray part on its own GASPI
# (gaspi_program/main.cc: modes and expected exit statuses).
add_executable(gaspi_program gaspi_program/main.cc
  gaspi_program/coarray_part.f90)
target_compile_options(gaspi_program PRIVATE
  $<$<COMPILE_LANGUAGE:Fortran>:-fcoarray=lib>)
target_include_directories(gaspi_program SYSTEM PRIVATE ${GPI2_INCLUDE_DIRS})
target_link_libraries(gaspi_program PRIVATE caf_gaspi ${GPI2_LIBRARY_SELECTED})
set_target_properties(gaspi_program PROPERTIES LINKER_LANGUAGE Fortran
  Fortran_MODULE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/gaspi_program_mod)
foreach(mode_exit IN ITEMS 0:0 1:0 2:7 3:1 4:0)
  string(REPLACE ":" ";" pair ${mode_exit})
  list(GET pair 0 mode)
  list(GET pair 1 status)
  foreach(n IN ITEMS 2 4)
    add_test(NAME gaspi_program.mode${mode}.np${n}
      COMMAND ${EXPECT_EXIT} ${status} ${CAFRUN} -n ${n}
              $<TARGET_FILE:gaspi_program> ${mode})
    set_tests_properties(gaspi_program.mode${mode}.np${n} PROPERTIES
      TIMEOUT 60 PROCESSORS ${n} LABELS "gaspi;np${n}")
  endforeach()
endforeach()
set_tests_properties(gaspi_program.mode0.np2 gaspi_program.mode0.np4
  PROPERTIES PASS_REGULAR_EXPRESSION "gaspi_program: ok")

# The same from a Fortran main program, which calls caf_gaspi_configure
# (libcaf_gaspi.h) and starts the coarray runtime itself.
add_executable(gaspi_program_fortran gaspi_program/fortran_main.f90
  gaspi_program/coarray_part.f90)
set_source_files_properties(gaspi_program/coarray_part.f90
  PROPERTIES COMPILE_OPTIONS -fcoarray=lib)
target_link_libraries(gaspi_program_fortran PRIVATE caf_gaspi
  ${GPI2_LIBRARY_SELECTED})
set_target_properties(gaspi_program_fortran PROPERTIES
  Fortran_MODULE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/gaspi_program_f_mod)
foreach(n IN ITEMS 2 4)
  add_test(NAME gaspi_program_fortran.np${n}
    COMMAND ${CAFRUN} -n ${n} $<TARGET_FILE:gaspi_program_fortran>)
  set_tests_properties(gaspi_program_fortran.np${n} PROPERTIES TIMEOUT 60
    PROCESSORS ${n} LABELS "gaspi;np${n}"
    PASS_REGULAR_EXPRESSION "gaspi_program_fortran: ok")
endforeach()
