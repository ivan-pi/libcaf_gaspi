#!/bin/bash
# Run a command and succeed only if it exits with the expected status.
# Usage: expect_exit.sh STATUS command [args...]
expected=$1
shift
"$@"
rc=$?
if [ "$rc" -ne "$expected" ]; then
  echo "expect_exit.sh: exit status $rc, expected $expected" >&2
  exit 1
fi
exit 0
