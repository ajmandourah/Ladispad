#!/bin/sh
# Builds and runs the screen test with the PC's own gcc. In QMK MSYS: sh tests/run.sh
set -e
cd "$(dirname "$0")"
out="${TMPDIR:-/tmp}/ladispad_screen_test"
gcc -std=gnu11 -Wall -Wextra -Werror -I. -DQMK_KEYBOARD_H='"fake_qmk.h"' -o "$out" screen_test.c ../keymaps/vial/screen.c
"$out"
