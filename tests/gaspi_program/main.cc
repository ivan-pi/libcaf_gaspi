/* A GASPI program with a coarray part: libcaf_gaspi must use the GASPI
   that the program initialised, and leave it usable afterwards.
   SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1

   Usage: gaspi_program MODE
     0  coarray part returns; GASPI is used again, then terminated
     1  STOP in the coarray part (exit status 0)
     2  ERROR STOP 7 on image 2 (exit status 7)
     3  rank 0 owns one more segment than the others: the runtime
        reports it (exit status 1)
     4  STOP on image 2 only: the program ends on all ranks at the end
        of the coarray part (exit status 0)  */

#include <GASPI.h>
#include <GASPI_Ext.h>

#include <cstdio>
#include <cstdlib>
#include <string>

extern "C"
{
  void _gfortran_caf_init (int *argc, char ***argv);
  void _gfortran_caf_finalize ();
  void coarray_part (int mode);
}

#define CHECK(call)                                                           \
  do                                                                          \
    {                                                                         \
      if (const gaspi_return_t check_ret_ = (call);                           \
          check_ret_ != GASPI_SUCCESS)                                        \
        {                                                                     \
          std::fprintf (stderr, "%s:%d: %s: %s\n", __FILE__, __LINE__, #call, \
                        gaspi_error_str (check_ret_));                        \
          std::exit (EXIT_FAILURE);                                           \
        }                                                                     \
    }                                                                         \
  while (0)

int
main (int argc, char **argv)
{
  const int mode = argc > 1 ? std::stoi (argv[1]) : 0;

  /* cafrun's port range, as libcaf_gaspi would apply it.  */
  if (const char *port = std::getenv ("CAF_GASPI_PORT"); port != nullptr)
    {
      const auto base
          = static_cast<gaspi_uint> (std::strtoul (port, nullptr, 10));
      gaspi_config_t config;
      CHECK (gaspi_config_get (&config));
      config.sn_port = base;
      config.dev_config.params.tcp.port = base + 768;
      CHECK (gaspi_config_set (config));
    }
  CHECK (gaspi_proc_init (GASPI_BLOCK));
  gaspi_rank_t rank = 0;
  CHECK (gaspi_proc_rank (&rank));

  /* A segment and a queue of the program's own, in use across the
     coarray part.  */
  CHECK (gaspi_segment_create (0, 64, GASPI_GROUP_ALL, GASPI_BLOCK,
                               GASPI_MEM_INITIALIZED));
  gaspi_queue_id_t queue = 0;
  CHECK (gaspi_queue_create (&queue, GASPI_BLOCK));
  if (mode == 3 && rank == 0)
    CHECK (gaspi_segment_alloc (1, 64, GASPI_MEM_INITIALIZED));

  _gfortran_caf_init (&argc, &argv);
  coarray_part (mode);
  _gfortran_caf_finalize ();

  /* GASPI works as before, and the runtime's segments and queues are
     gone: their IDs can be used again.  */
  gaspi_rank_t nranks = 0;
  CHECK (gaspi_proc_num (&nranks));
  const auto next = static_cast<gaspi_rank_t> ((rank + 1) % nranks);
  CHECK (gaspi_notify (0, next, 0, 1, queue, GASPI_BLOCK));
  gaspi_notification_id_t id = 0;
  gaspi_notification_t value = 0;
  CHECK (gaspi_notify_waitsome (0, 0, 1, &id, GASPI_BLOCK));
  CHECK (gaspi_notify_reset (0, id, &value));
  CHECK (gaspi_segment_create (1, 64, GASPI_GROUP_ALL, GASPI_BLOCK,
                               GASPI_MEM_INITIALIZED));
  gaspi_queue_id_t again = 0;
  CHECK (gaspi_queue_create (&again, GASPI_BLOCK));
  if (again != queue + 1)
    {
      std::fprintf (stderr, "queue %d after the coarray part, expected %d\n",
                    again, queue + 1);
      return 1;
    }
  CHECK (gaspi_queue_delete (again));
  CHECK (gaspi_wait (queue, GASPI_BLOCK));
  CHECK (gaspi_queue_delete (queue));
  CHECK (gaspi_barrier (GASPI_GROUP_ALL, GASPI_BLOCK));
  CHECK (gaspi_proc_term (GASPI_BLOCK));
  if (rank == 0)
    std::printf ("gaspi_program: ok\n");
  return 0;
}
