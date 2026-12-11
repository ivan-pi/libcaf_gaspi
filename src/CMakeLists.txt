# SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1

add_library(caf_gaspi SHARED
  accessor.cc
  am.cc
  atomics.cc
  collectives.cc
  error.cc
  heap.cc
  init.cc
  locks.cc
  random.cc
  register.cc
  rma.cc
  stubs.cc
  sync.cc
  teams.cc)

set_target_properties(caf_gaspi PROPERTIES
  OUTPUT_NAME caf_gaspi
  VERSION ${PROJECT_VERSION}
  SOVERSION ${PROJECT_VERSION_MAJOR}
  CXX_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON)

if(CAF_GASPI_IPO_OK)
  set_target_properties(caf_gaspi PROPERTIES INTERPROCEDURAL_OPTIMIZATION ON)
endif()

target_include_directories(caf_gaspi
  PUBLIC $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
  PRIVATE ${GPI2_INCLUDE_DIRS})
target_link_libraries(caf_gaspi PRIVATE ${GPI2_LIBRARY_SELECTED}
  Threads::Threads rt)
target_compile_options(caf_gaspi PRIVATE -Wall -Wextra -Wshadow
  -Wnon-virtual-dtor -Wcast-align -Wold-style-cast -Wnull-dereference)

if(CAF_GASPI_ENABLE_ASAN)
  target_compile_options(caf_gaspi PUBLIC -fsanitize=address
    -fno-omit-frame-pointer)
  target_link_options(caf_gaspi PUBLIC -fsanitize=address)
endif()

install(TARGETS caf_gaspi
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES ${PROJECT_SOURCE_DIR}/include/libcaf.h
  ${PROJECT_SOURCE_DIR}/include/gfc_descriptor.h
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/libcaf_gaspi)
