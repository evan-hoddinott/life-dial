#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
c++ -std=c++17 -O1 -g -Wall -Wextra -Wno-format-truncation \
  -fsanitize=address,undefined -fno-omit-frame-pointer \
  -I tests/tour/stubs -I src tests/tour/test.cpp tests/tour/stubs/audio.cpp \
  src/{tour,game,gfx,ui}.cpp -o /tmp/sol-tour-test
# LeakSanitizer cannot enumerate threads in the managed sandbox.
ASAN_OPTIONS=detect_leaks=0 /tmp/sol-tour-test
c++ -std=c++17 -O1 -g -Wall -Wextra \
  -fsanitize=address,undefined -fno-omit-frame-pointer \
  -I tests/tour/stubs -I src tests/tour/audio_test.cpp -o /tmp/sol-audio-test
ASAN_OPTIONS=detect_leaks=0 /tmp/sol-audio-test
