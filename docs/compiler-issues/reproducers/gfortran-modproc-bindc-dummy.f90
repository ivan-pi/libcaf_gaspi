! SPDX-License-Identifier: BSD-3-Clause
module m
  implicit none
  abstract interface
    subroutine cb() bind(c)
    end subroutine cb
  end interface
  interface
    module subroutine s(p)
      procedure(cb) :: p
    end subroutine s
  end interface
end module m

submodule (m) sm
contains
  module procedure s
  end procedure s
end submodule sm
