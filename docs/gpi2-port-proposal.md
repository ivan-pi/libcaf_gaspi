# Proposal for GPI-2: configurable port ranges

Status: draft, not yet sent upstream (cc-hpc-itwm/GPI-2). Written
against GPI-2 1.8.0 and checked against master (November 2026).

## Problem

GPI-2 listens on fixed TCP ports on every node, so two jobs that share
a node collide: the second job fails in `gaspi_proc_init` or
`gaspi_segment_create`. This happens with shared nodes in a batch
system, with test suites that run jobs in parallel (`ctest -j`), and on
workstations. The ports are:

| Use | Port | Configurable |
|---|---|---|
| Control network (SN), per local rank | `sn_port + local_rank` | yes, `gaspi_config_t.sn_port` |
| SN topology exchange, per local rank | `sn_port + GASPI_MAX_PPN + local_rank` | yes, through `sn_port` |
| SN allgather ring (`gaspi_sn_allgather_ring`, used by `gaspi_segment_create`) | `23333 + local_rank` | no, hard-coded (`/* TODO: fixed port numbers */`) |
| TCP device, per local rank | `dev_config.params.tcp.port + local_rank` | no: `gaspi_config_set` does not copy `tcp.port` |

The InfiniBand and OFI devices exchange their connection data over the
SN and open no ports of their own; OFI providers that use sockets bind
ephemeral ports. Only the SN and the TCP device need fixed ports.

A program can only change the ports in code (`gaspi_config_get`,
change, `gaspi_config_set`, before `gaspi_proc_init`). Every program
then has to know the port layout, and programs that do not set the
ports cannot share a node at all. libcaf_gaspi works around this with
`caf_gaspi_configure` (`include/libcaf_gaspi.h`), which GASPI programs
that run coarray code have to call.

## Proposal

1. **Bug fix: honour `tcp.port`.** `gaspi_config_set` copies the TCP
   port (with a range check) in builds with the TCP device, as it does
   for the IB and OFI parameters.
2. **Bug fix: derive the allgather ports from `sn_port`.** Use
   `sn_port + 2 * GASPI_MAX_PPN + local_rank` instead of
   `23333 + local_rank`, so that one setting moves every SN port.
   Items 1 and 2 are `patches/gpi2-1.8.0-configurable-ports.patch`.
3. **Environment variable `GASPI_SN_PORT`.** When it is set,
   GPI-2 uses it as the default `sn_port`: `gaspi_config_get` returns
   it, so a program that changes other settings keeps it, and a program
   that sets `sn_port` explicitly still wins. The default first TCP
   device port becomes `GASPI_SN_PORT + 3 * GASPI_MAX_PPN` (`sn_port +
   768`), unless the program sets `tcp.port`. One variable then gives a
   job a block of `4 * GASPI_MAX_PPN` (1024) ports, for every device.
   An invalid value makes `gaspi_proc_init` fail with
   `GASPI_ERR_CONFIG`.
4. **Launcher support (optional).** `gaspi_run` could choose a free
   block and export `GASPI_SN_PORT`, as libcaf_gaspi's `cafrun` does
   (a lock directory per block plus a check for listening sockets, in a
   range below the kernel's ephemeral ports).

With item 3, launchers and batch scripts give each job its ports
without changes to programs, in C and Fortran alike, and
`caf_gaspi_configure` becomes unnecessary: `cafrun` would export
`GASPI_SN_PORT` instead of `CAF_GASPI_PORT`.

Compatibility: without `GASPI_SN_PORT` nothing changes except item 2,
which moves the allgather ports from 23333 to `sn_port + 512` (12633
by default). Programs that already call `gaspi_config_set` keep their
settings.

## Longer term

Only rank 0's SN port needs to be known in advance: every other rank
could listen on an ephemeral port and report it to rank 0, which sends
the port table with the topology. That removes fixed ports altogether,
but changes the SN start-up protocol, so it is not part of this
proposal.

## Sketch of item 3

In `pgaspi_config_get`, and in `pgaspi_proc_init` before the
configuration is used, if the program has not set the ports yet:

```c
static gaspi_return_t
pgaspi_config_from_env (void)
{
  static int done = 0;
  if (done)
    return GASPI_SUCCESS;
  done = 1;

  const char *s = getenv ("GASPI_SN_PORT");
  if (s == NULL)
    return GASPI_SUCCESS;

  char *end;
  errno = 0;
  const unsigned long port = strtoul (s, &end, 10);
  if (errno != 0 || end == s || *end != '\0'
      || port < 1024 || port > 65536 - 4 * GASPI_MAX_PPN)
    return GASPI_ERR_CONFIG;

  glb_gaspi_cfg.sn_port = port;
#ifdef GPI2_DEVICE_TCP
  glb_gaspi_cfg.dev_config.params.tcp.port = port + 3 * GASPI_MAX_PPN;
#endif
  return GASPI_SUCCESS;
}
```
