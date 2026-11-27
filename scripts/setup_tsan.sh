#!/bin/bash

set -euo pipefail

rm -rf ./build

meson setup build -Dbuildtype=debug -Doptimization=0 -Db_sanitize=thread
meson compile -C build

