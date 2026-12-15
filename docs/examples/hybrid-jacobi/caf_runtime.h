/* Start and stop a coarray runtime from a C++ main program.
   SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1

   A gfortran main program calls _gfortran_caf_init and
   _gfortran_caf_finalize itself; a C or C++ main program has to make
   these calls.  This header keeps them in one place, so that the rest
   of the program does not depend on the runtime's ABI:

     gaspi_proc_init (GASPI_BLOCK);     // the program's GASPI
     ...
     {
       caf::runtime caf (argc, argv);   // coarray runtime started
       ...                              // coarray code
     }                                  // coarray runtime stopped
     ...
     gaspi_proc_term (GASPI_BLOCK);

   libcaf_gaspi uses the program's GASPI if it is initialised, and
   initialises (and terminates) GASPI itself otherwise.  Any runtime with
   gfortran's coarray ABI (libcaf_gaspi, OpenCoarrays' libcaf_mpi, GCC's
   libcaf_shmem) works by linking it instead.  A runtime with another
   ABI, such as PRIF, needs another version of this header.  */

#ifndef CAF_RUNTIME_H
#define CAF_RUNTIME_H

extern "C"
{
  /* From libgfortran/caf/libcaf.h (GCC 16).  */
  void _gfortran_caf_init (int *argc, char ***argv);
  void _gfortran_caf_finalize (void);
  int _gfortran_caf_this_image (void *team);
  int _gfortran_caf_num_images (void *team, int *team_number);
  [[noreturn]] void _gfortran_caf_error_stop (int code, bool quiet);
}

namespace caf
{

/* The coarray runtime runs for the lifetime of this object, on all
   images (construct it on every rank).  Its destructor waits for all
   images, like the end of a Fortran main program; with libcaf_gaspi it
   terminates GASPI only if the runtime initialised it.  There is one
   coarray runtime per program run: do not construct a second one.  */
class runtime
{
public:
  runtime (int &argc, char **&argv) { _gfortran_caf_init (&argc, &argv); }
  ~runtime () { _gfortran_caf_finalize (); }
  runtime (const runtime &) = delete;
  runtime &operator= (const runtime &) = delete;
  runtime (runtime &&) = delete;
  runtime &operator= (runtime &&) = delete;
};

/* Image index in the current team (1-based).  */
[[nodiscard]] inline int
this_image ()
{
  return _gfortran_caf_this_image (nullptr);
}

/* Number of images in the current team.  */
[[nodiscard]] inline int
num_images ()
{
  return _gfortran_caf_num_images (nullptr, nullptr);
}

/* ERROR STOP CODE: ends all images.  */
[[noreturn]] inline void
error_stop (int code)
{
  _gfortran_caf_error_stop (code, false);
}

} // namespace caf

#endif /* CAF_RUNTIME_H */
