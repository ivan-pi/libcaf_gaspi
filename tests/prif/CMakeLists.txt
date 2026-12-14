# SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1
#
# Tests of libprif_gaspi, labelled "prif".  See README.md.

set(CAFRUN ${PROJECT_BINARY_DIR}/${CMAKE_INSTALL_BINDIR}/cafrun)
set(CAF_PRIF_TEST_IMAGES 1 2 4 7 CACHE STRING
  "Image counts every PRIF test runs with")

# Flags that make the Fortran compiler lower coarrays to PRIF; empty if
# it cannot (then the coarray programs are not built).
if(CMAKE_Fortran_COMPILER_ID STREQUAL "LFortran")
  set(prif_coarray_default "--coarray=true")
else()
  set(prif_coarray_default "")
endif()
set(CAF_PRIF_COARRAY_FLAGS "${prif_coarray_default}" CACHE STRING
  "Flags with which the Fortran compiler lowers coarrays to PRIF")

option(CAF_PRIF_CAFFEINE_TESTS
  "Fetch Caffeine's PRIF test suite (pinned commit) and run it" OFF)

# LFortran needs llvm-dwarfdump (from its own environment) to link with
# -g; the test programs do without debug information.
if(CMAKE_Fortran_COMPILER_ID STREQUAL "LFortran")
  foreach(config DEBUG RELWITHDEBINFO)
    string(REGEX REPLACE "(^| )-g( |$)" " " CMAKE_Fortran_FLAGS_${config}
      "${CMAKE_Fortran_FLAGS_${config}}")
  endforeach()
endif()

# prif_test(NAME SOURCE [COARRAY] [IMAGES n...])
function(prif_test name source)
  cmake_parse_arguments(T "COARRAY" "" "IMAGES" ${ARGN})
  if(NOT DEFINED T_IMAGES)
    set(T_IMAGES ${CAF_PRIF_TEST_IMAGES})
  endif()
  if(T_COARRAY AND NOT CAF_PRIF_COARRAY_FLAGS)
    return()
  endif()
  add_executable(prif_${name} ${source})
  target_link_libraries(prif_${name} PRIVATE prif_gaspi)
  set_target_properties(prif_${name} PROPERTIES
    Fortran_MODULE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/mod_${name})
  if(T_COARRAY)
    separate_arguments(flags NATIVE_COMMAND "${CAF_PRIF_COARRAY_FLAGS}")
    target_compile_options(prif_${name} PRIVATE ${flags})
  endif()
  if(CMAKE_Fortran_COMPILER_ID STREQUAL "LFortran")
    target_compile_options(prif_${name} PRIVATE --separate-compilation)
    # LFortran links with clang by default, which need not be on PATH.
    target_link_options(prif_${name} PRIVATE --separate-compilation
      --linker=gcc)
  endif()
  foreach(n IN LISTS T_IMAGES)
    add_test(NAME prif.${name}.np${n}
      COMMAND ${CAFRUN} -n ${n} $<TARGET_FILE:prif_${name}>)
    set_tests_properties(prif.${name}.np${n} PROPERTIES TIMEOUT 120
      PROCESSORS ${n} LABELS "prif;np${n}")
  endforeach()
endfunction()

prif_test(locks_notify locks_notify.f90)
prif_test(stopped_image stopped_image.f90)
prif_test(failed_image failed_image.f90 IMAGES 2 4 7)
prif_test(collective_sections collective_sections.f90)
prif_test(coindexed coindexed.f90 COARRAY)
prif_test(teams teams.f90 COARRAY)

# Caffeine's suite, one test per group that libprif_gaspi supports.  Its
# prif_stop / prif_error_stop tests launch Caffeine's examples through
# fpm and are left out.
if(CAF_PRIF_CAFFEINE_TESTS)
  set(caffeine_dir ${CMAKE_CURRENT_BINARY_DIR}/caffeine)
  add_test(NAME prif.caffeine.build
    COMMAND ${PROJECT_SOURCE_DIR}/tests/caffeine/build-caffeine-tests.sh
            -p ${PROJECT_BINARY_DIR} -c ${CMAKE_Fortran_COMPILER}
            -C ${CMAKE_C_COMPILER} -o ${caffeine_dir})
  set_tests_properties(prif.caffeine.build PROPERTIES TIMEOUT 1800
    FIXTURES_SETUP caffeine LABELS "prif;caffeine")
  set(groups
    "prif_init" "prif_num_images" "prif_this_image_no_coarray"
    "PRIF Image Queries" "PRIF Types" "prif_co_broadcast" "prif_co_sum"
    "prif_co_max" "prif_co_min" "prif_co_reduce" "PRIF Allocation"
    "PRIF Coarray Inquiries" "prif_image_index" "PRIF RMA"
    "PRIF Strided RMA" "PRIF Events" "PRIF Atomics" "prif_sync_images"
    "PRIF Teams")
  foreach(group IN LISTS groups)
    string(MAKE_C_IDENTIFIER "${group}" slug)
    string(TOLOWER "${slug}" slug)
    foreach(n 1 2 4)
      add_test(NAME prif.caffeine.${slug}.np${n}
        COMMAND ${CAFRUN} -n ${n} ${caffeine_dir}/caffeine_tests
                --contains "${group}")
      set_tests_properties(prif.caffeine.${slug}.np${n} PROPERTIES
        TIMEOUT 180 PROCESSORS ${n} FIXTURES_REQUIRED caffeine
        LABELS "prif;caffeine;np${n}")
    endforeach()
  endforeach()
endif()
