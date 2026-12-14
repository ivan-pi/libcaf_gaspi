! SPDX-License-Identifier: BSD-3-Clause
! nagfor -c: the compiler never finishes (gfortran and ifx compile it).
pure subroutine p(c)
  class(*), intent(inout) :: c
  associate (a => c)
    select type (a)
    type is (integer)
      a = 1
    end select
  end associate
end subroutine p
