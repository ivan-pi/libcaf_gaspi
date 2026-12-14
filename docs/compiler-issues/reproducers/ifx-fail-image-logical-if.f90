! ifx -coarray -c: error #6343
program p
  implicit none
  if (this_image() == 2) fail image
  sync all
end program p
