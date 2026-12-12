# Benchmarks

`cafgbs.f90`: coarray counterparts of the
[GPI-2 micro-benchmarks](https://github.com/NeuwirthLab/gpi-2-benchmarks)
(`gbs_write_lat`, `gbs_read_lat`, `gbs_atomic_fadd`, `gbs_barrier`,
`gbs_allreduce`), to measure what libcaf_gaspi adds on top of raw GASPI.
Two images; image 1 drives; the median of 200 iterations after 20
warm-up ones is printed in microseconds.

```sh
caf -O2 bench/cafgbs.f90 -o cafgbs
cafrun -n 2 ./cafgbs
```

Run the GPI-2 benchmarks with the same GPI-2 build and
`GASPI_BIND=none`, e.g. `cafrun -n 2 ./gbs_write_lat -i 200 -u 20`.
Note that `gbs_barrier` and `gbs_allreduce` print milliseconds, not
microseconds.
