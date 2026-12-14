# Patches for dependencies

`scripts/build-gpi2.sh` applies the patches for the GPI-2 version it
builds.

- `gpi2-1.8.0-configurable-ports.patch`: GPI-2 listens on fixed ports,
  so two jobs cannot run on one host at the same time (the second fails
  in `gaspi_proc_init` or `gaspi_segment_create`).  Two places ignore
  the configured `sn_port`:
  - `gaspi_config_set` does not copy `dev_config.params.tcp.port`, so
    the TCP device always uses 19000 + local rank;
  - the allgather in `GPI2_SN.c` uses the hard-coded port 23333.

  The patch copies the TCP port and places the allgather ports at
  `sn_port + 512`.  libcaf_gaspi sets both from `CAF_GASPI_PORT`, which
  `cafrun` chooses.  Without the patch everything works, but only one
  job per host can run at a time.  To be proposed upstream.
- `gpi2-1.8.0-tcp-atomics.patch`: the TCP device thread carries out
  `gaspi_atomic_fetch_add` and `gaspi_atomic_compare_swap` as plain
  loads and stores (`*ptr += value`, `if (*ptr == cmp) *ptr = swap`).
  That is atomic only with respect to other GASPI atomics, which the
  same thread serialises.  A store by the owning process to another
  part of the same 64-bit word between the load and the store is lost.
  libcaf_gaspi keeps a 4-byte Fortran atomic variable in one half of
  such a word, so a plain assignment to the variable next to it can be
  undone by a remote `ATOMIC_ADD` (found by `adjacent_amo.f90`, a coarray rewrite of
  `tests/thirdparty/adjacent_32bit_amo.c` from
  [jeffhammond/oshmpi](https://github.com/jeffhammond/oshmpi), commit
  31dd851, BSD-3-Clause; with 2 images:
  `two(1)[1] = v` on image 1 while image 2 runs `ATOMIC_ADD
  (two(2)[1], 1)`).  The patch uses `__atomic_fetch_add` and
  `__atomic_compare_exchange_n` for both the local and the remote
  case.  Still present on GPI-2 master; to be proposed upstream.
- `gpi2-1.8.0-tcp-wc-leak.patch`: the TCP device allocates a work
  completion (`malloc` in `_tcp_dev_post_wc`) for every completed
  operation and never frees it (`tcp_dev_return_wc` copies it out of the
  ring buffer and drops the pointer).  Each `gaspi_write`, `gaspi_notify`,
  passive send and so on leaks about 50 bytes on both sides, so a
  long-running job grows without bound (cafbench reached 2 GB per image).
  The patch frees the completion after copying it, and sets the `sender`
  field before the completion is published instead of after.  Still
  present on GPI-2 master; to be proposed upstream.

These patches modify GPI-2 and, like GPI-2, are licensed under the GNU
GPL version 3 only (without the GCC Runtime Library Exception).
