! gfortran -fcoarray=lib -c: "Cannot find keyword named 'team_number'"
program p
  implicit none
  print *, num_images(team_number=-1)
end program p
