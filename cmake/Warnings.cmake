# SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1

# caf_gaspi_warnings(TARGET): strict warnings for the C++ (and C) sources
# of TARGET; CAF_GASPI_WERROR turns them into errors.
function(caf_gaspi_warnings target)
  set(w -Wall -Wextra -Wpedantic -Wshadow -Wconversion
    -Wsign-conversion -Wold-style-cast -Wcast-align -Wnull-dereference
    -Wdouble-promotion -Wformat=2 -Wimplicit-fallthrough -Wnon-virtual-dtor
    -Woverloaded-virtual)
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    # Not -Wuseless-cast: size_t <-> uint64_t casts are needed on other
    # targets even where the types coincide.
    list(APPEND w -Wduplicated-cond -Wduplicated-branches -Wlogical-op)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    list(APPEND w -Wno-gnu-anonymous-struct -Wno-nested-anon-types)
  endif()
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:${w}>")
    if(CAF_GASPI_WERROR)
      target_compile_options(${target} PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:-Werror>)
    endif()
  endif()
  if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(${target} PRIVATE
      "$<$<COMPILE_LANGUAGE:C>:-Wall;-Wextra;-Wconversion>")
    if(CAF_GASPI_WERROR)
      target_compile_options(${target} PRIVATE $<$<COMPILE_LANGUAGE:C>:-Werror>)
    endif()
  endif()
endfunction()
