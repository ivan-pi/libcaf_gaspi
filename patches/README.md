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
  job per host can run at a time.  To be proposed upstream, together
  with an environment variable for the port base
  (`docs/gpi2-port-proposal.md`).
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
