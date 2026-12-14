! SPDX-License-Identifier: BSD-3-Clause
module m
  use, intrinsic :: iso_c_binding, only: c_funptr
  implicit none
  interface
    module subroutine s()
    end subroutine
  end interface
end module m

submodule (m) parent
  use, intrinsic :: iso_c_binding, only: c_null_funptr
end submodule parent

submodule (m:parent) child
contains
  module subroutine s()
  end subroutine
end submodule child
