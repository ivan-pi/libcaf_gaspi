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
