# gfortran: let the coarray library use one-sided RMA for simple coindexed accesses

Status: **draft proposal, not sent**.  The intended audience is the
fortran@gcc.gnu.org list, possibly as an enhancement request in Bugzilla
(component `fortran`, keyword `missed-optimization`).

## Summary

Since GCC 15, every coindexed read or write is compiled into an accessor
function.  The accessor runs on the image that owns the data, and the
call into the library carries no description of the remote location.  A
library can therefore implement `x(i:j)[k] = y` only by asking image `k`
to run the accessor.  On a distributed-memory transport that is an
active message: a request, work by a thread on the target, and a reply.

We propose that for simple coindexed references gfortran also tells the
library where the data is: the coarray's token, the byte offset of the
first element, the element size, and the extents and byte strides of the
section.  This is what GCC 14 passed (`_gfortran_caf_get`/`_send`) and
what PRIF passes.  The accessor stays: the library uses the location
when it can do one-sided RMA, and otherwise calls the accessor as today.

## Why it is needed

### The accessor ABI hides the remote address

The call for `y(1:n) = x(1:n)[img]`, where `x` is a SAVEd coarray
(`-fdump-tree-original`, GCC 16.2), is:

```
_gfortran_caf_get_from_remote (caf_token.14, 0B, 0B, *img, ...,
                               &D.4905, 0B, &atmp.21, ...,
                               __caf_get_from_remote_fn_index_2,
                               (void *) &__caf_get_from_remote_add_data_2,
                               8, 0B, 0B, 0B);
```

The section bounds are only in `add_data`, an opaque record that only
the accessor can read:

```c
D.4811 = __add_send_data_main_x_3->caf_temp___convert_i4_i8_1;
...
(*x)[S.10 + -1] = (*D.4806)[(S.10 + D.4812) + D.4807];
```

The second argument, `opt_src_desc`, is NULL here.  For an allocatable
coarray it describes the whole coarray, not the section.  Only scalar
getters return a pointer (`*__buffer = &(*x)[2]`), and only on the
target.  The library cannot compute the remote address of a single
element.

### What it costs

The measurements below compare libcaf_gaspi (a GASPI/GPI-2 coarray
library implementing the GCC ABI) with raw GPI-2 on the same machine.
They used 2 images on one node, an Intel i7-11700K, GPI-2 1.8.0, and
show median latencies in microseconds.  "raw" is the GPI-2 benchmark
suite (NeuwirthLab/gpi-2-benchmarks: `gbs_write_lat`, `gbs_read_lat`),
which does one `gaspi_write`/`gaspi_read` and waits for its completion.
"libcaf" is the equivalent coindexed statement (`bench/cafgbs.f90` in
libcaf_gaspi).

| | TCP device: raw / libcaf | libfabric shm: raw / libcaf |
|---|---|---|
| put, 8 bytes | 15 / 30 | 0.4 / 2.0 |
| get, 8 bytes | 15 / 30 | 14 / 2.2 |
| put, 64 KB | 22 / 67 | 17 / 14 |
| put, 512 KB | 65 / 145 | 41 / 72 |

Small puts cost twice the raw time on TCP and five times on shm.  The
cost is the active message: the request travels, a thread on the target
wakes up, runs the accessor and replies.  On InfiniBand or Slingshot
the gap grows.  An RDMA write completes in 1–2 µs without the target's
CPU, while the active message needs the target thread to be awake and
scheduled.  (libfabric's shm provider emulates RDMA reads with commands
for the target, hence its slow raw read.)

Latency is not the only cost:

- **The target's CPU is interrupted for every access.**  With one-sided
  RMA the owner of the data is not involved at all.  With accessors,
  every remote access needs a thread on the owner to run.  This competes
  with the program's OpenMP threads inside the image, which is the common
  way to use coarrays across nodes (one image per node or socket).  The
  thread either burns a core polling or is slow to wake up.
- **No overlap.**  A one-sided put can be issued and completed at the
  next image control statement.  An accessor call needs its reply before
  the library can reuse its buffers.
- **Copies.**  The data passes through the request buffer, the target's
  accessor and, for gets, a temporary the accessor allocates.

### Why the library cannot work around it

We tried.  The only places where the library sees an address are scalar
getters run on the owner.  Recovering the address of a section would
mean running the accessor locally against fake memory: the access
pattern encoded in the values, or traced with page protection.  That is
fragile, costs as much as the transfer, and is unsafe for setters.

## Contrast with PRIF

PRIF (the Parallel Runtime Interface for Fortran, used by LLVM flang
with Caffeine) takes the opposite approach.  The compiler computes the
remote location and the runtime only moves bytes:

- `prif_get` / `prif_put (image_num, coarray_handle, offset,
  current_image_buffer, size_in_bytes, ...)` for contiguous data;
- `prif_get_strided` / `prif_put_strided` with `remote_stride(:)`,
  `extent(:)` and `element_size` for sections;
- `prif_get_indirect` / `prif_put_indirect` with a remote address, for
  data reached through pointer or allocatable components (the compiler
  first reads the remote descriptor, then the data);
- `prif_put_with_notify` to combine a put with a notification.

libcaf_gaspi also has a PRIF implementation, on a branch not merged
yet.  There every coindexed read and write is a direct `gaspi_read` or
`gaspi_write`: one network operation, with no work on the target.

| | gfortran accessors (GCC ≥ 15) | PRIF |
|---|---|---|
| Who computes the remote location | the accessor, on the target | the compiler, on the caller |
| Simple access | active message (request + reply) | one RMA operation |
| Target CPU involved | always | never |
| Allocatable/pointer components | one round trip, accessor follows the pointers on the target | two or more RMA operations (descriptor, then data) |
| Polymorphic and deep-copy assignments | handled by the accessor | must be split by the compiler |
| Memory that is not RMA-registered (e.g. allocatable components outside the symmetric heap) | works | needs registered memory, or an AM fallback in the runtime |
| Runtime complexity | needs a progress thread and an AM layer | a thin layer over RMA |

The two approaches complement each other.  Accessors are the right tool
for data reached through allocatable, pointer or polymorphic components,
where PRIF needs several round trips and registered memory.  Plain
addresses are the right tool for the common case, a coarray or a
section of one.

## Proposal

For a coindexed reference whose path from the coarray to the data has no
pointer or allocatable component after the coarray itself (such as
`x(i:j:s)[k]`, `x(i,:)[k]` or `t[k]%a(1:n)` with `a` a plain array
component), pass the remote location in addition to the accessor:

```c
/* Location of the data on the remote image, relative to TOKEN, or NULL
   if gfortran cannot describe it (the library then calls the accessor).  */
typedef struct caf_remote_loc
{
  size_t offset;            /* Byte offset of the first element.  */
  size_t elem_size;         /* Bytes per element.  */
  int rank;                 /* 0 for a scalar.  */
  ptrdiff_t stride[GFC_MAX_DIMENSIONS];   /* Byte strides.  */
  size_t extent[GFC_MAX_DIMENSIONS];
} caf_remote_loc_t;

void _gfortran_caf_get_from_remote (..., const caf_remote_loc_t *opt_loc);
void _gfortran_caf_send_to_remote (..., const caf_remote_loc_t *opt_loc);
void _gfortran_caf_transfer_between_remotes (...,
        const caf_remote_loc_t *opt_dst_loc,
        const caf_remote_loc_t *opt_src_loc);
```

Notes:

- The offset is the same on every image because coarray allocation is
  collective and symmetric.  For a coarray in a team, gfortran already
  passes the token of that allocation.
- Type conversion (`dst_kind != src_kind`) and character length changes
  can stay with the accessor: pass `opt_loc` only when the types match.
- The existing arguments are unchanged.  A library that ignores
  `opt_loc` keeps working, and libcaf_single and libcaf_shmem need no
  change.  This changes the ABI (an extra argument), so it would come
  with a libcaf ABI version bump, and could go into GCC 17.
- Most of the logic existed before GCC 15.  `_gfortran_caf_get` and
  `_gfortran_caf_send` in GCC 14 took `(token, offset, image_index,
  descriptor, ...)`, and their callers computed the offset and the
  section descriptor.

## Not part of this proposal

Asynchronous puts that complete at the next image control statement are
allowed by the segment rules, and would help with either interface.
They are a separate, library-side matter.
