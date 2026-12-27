#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
board=.build/xiaozhi/main/boards/pip-zero
test -f "$board/../../device_state.h" || { echo 'Run python3 tools/prepare.py --prepare-only first.'; exit 1; }
for test in firmware/tests/*_test.cpp; do
  out=".build/$(basename "$test" .cpp)"
  "${CXX:-c++}" -I"$board" -std=c++17 -O1 -Wall -Wextra -Werror -no-pie \
    -fsanitize=address,undefined -fno-omit-frame-pointer "$test" -o "$out"
  "$out"
done
