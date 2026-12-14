! SPDX-License-Identifier: BSD-3-Clause
! STOP with a code on every image: the run exits with that code.
program stop_code
  implicit none
  sync all
  stop 3
end program stop_code
