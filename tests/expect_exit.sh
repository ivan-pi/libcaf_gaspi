#!/bin/bash
# Run a command and succeed only if it exits with the expected status.
# Usage: expect_exit.sh STATUS command [args...]
# STATUS is a number, or "nonzero" for any failing status.
expected=$1
shift
"$@"
rc=$?
if [ "$expected" = nonzero ]; then
  [ "$rc" -ne 0 ] && exit 0
  echo "expect_exit.sh: exit status 0, expected nonzero" >&2
  exit 1
fi
if [ "$rc" -ne "$expected" ]; then
  echo "expect_exit.sh: exit status $rc, expected $expected" >&2
  exit 1
fi
exit 0
