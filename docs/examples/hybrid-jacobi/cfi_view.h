/* A Fortran array view of C/C++ memory, for passing it to an
   assumed-shape dummy argument of a BIND(C) procedure.
   SPDX-License-Identifier: GPL-3.0-or-later WITH GCC-exception-3.1

     double *x = ...;                    // n contiguous values
     cfi::view xv (x, n);                // real(c_double) :: x(:)
     fortran_procedure (xv);             // takes CFI_cdesc_t *

   The memory is column-major and the extents are given in Fortran
   order: cfi::view av (a, m, n) is the Fortran array a(m, n), whose
   element (i, j) (0-based) is a[i + j * m].  */

#ifndef CFI_VIEW_H
#define CFI_VIEW_H

#include <ISO_Fortran_binding.h>

#include <cstdio>
#include <cstdlib>
#include <type_traits>

namespace cfi
{

/* A Fortran array view of contiguous memory: a C descriptor
   (ISO_Fortran_binding.h) for an assumed-shape dummy argument of type T
   and rank RANK, which converts to CFI_cdesc_t *.  A trimmed-down
   version of Fcpp::cdesc (https://github.com/ivan-pi/fcpp).  */
template <typename T, int Rank> class view
{
  static_assert (Rank >= 1 && Rank <= CFI_MAX_RANK);

public:
  /* View the memory at BASE with EXTENTS, in Fortran order (the first
     extent varies fastest).  */
  template <typename... Extents> explicit view (T *base, Extents... extents)
  {
    static_assert (sizeof...(extents) == Rank,
                   "one extent per dimension is required");
    const CFI_index_t ext[Rank] = { static_cast<CFI_index_t> (extents)... };
    if (CFI_establish (get (), base, CFI_attribute_other, type (), sizeof (T),
                       Rank, ext)
        != CFI_SUCCESS)
      {
        std::fprintf (stderr, "cfi::view: CFI_establish failed\n");
        std::abort ();
      }
  }

  /* A view stays in the scope that made it.  */
  view (const view &) = delete;
  view &operator= (const view &) = delete;
  view (view &&) = delete;
  view &operator= (view &&) = delete;
  ~view () = default;

  [[nodiscard]] CFI_cdesc_t *
  get ()
  {
    return reinterpret_cast<CFI_cdesc_t *> (&desc_);
  }
  [[nodiscard]] const CFI_cdesc_t *
  get () const
  {
    return reinterpret_cast<const CFI_cdesc_t *> (&desc_);
  }
  operator CFI_cdesc_t * () { return get (); }
  operator const CFI_cdesc_t * () const { return get (); }

private:
  [[nodiscard]] static constexpr CFI_type_t
  type ()
  {
    if constexpr (std::is_same_v<T, double>)
      return CFI_type_double;
    else if constexpr (std::is_same_v<T, float>)
      return CFI_type_float;
    else
      {
        static_assert (std::is_same_v<T, int>,
                       "cfi::view supports double, float and int");
        return CFI_type_int;
      }
  }

  CFI_CDESC_T (Rank) desc_;
};

/* Deduce T from the pointer and RANK from the number of extents:
   cfi::view av (a, n, m) is a cfi::view<double, 2> for double *a.  */
template <typename T, typename... Extents>
view (T *, Extents...) -> view<T, static_cast<int> (sizeof...(Extents))>;

} // namespace cfi

#endif /* CFI_VIEW_H */
