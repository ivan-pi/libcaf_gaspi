# SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1

# Compiler wrapper and launcher, usable from the build tree and after
# installation (both find the library relative to their own location).
set(CAF_GASPI_FC "${CMAKE_Fortran_COMPILER}")
foreach(tool caf cafrun)
  configure_file(${tool}.in
    ${PROJECT_BINARY_DIR}/${CMAKE_INSTALL_BINDIR}/${tool}
    @ONLY FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE
    GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
  install(PROGRAMS ${PROJECT_BINARY_DIR}/${CMAKE_INSTALL_BINDIR}/${tool}
    DESTINATION ${CMAKE_INSTALL_BINDIR})
endforeach()
