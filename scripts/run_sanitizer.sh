#!/bin/bash

set -euo pipefail

cd build
meson compile
LD_LIBRARY_PATH="/usr/local/lib" \
    LSAN_OPTIONS="suppressions=../suppr-asan.txt" \
    TSAN_OPTIONS="suppressions=../suppr-tsan.txt" \
    ./sample |& tee log.txt

