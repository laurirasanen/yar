#!/bin/bash

set -euo pipefail

ktx_dir="$(pwd)/build/subprojects/KTX-Software"

if [[ ! -e "$ktx_dir/ktx" && ! -L "$ktx_dir/ktx" ]]; then
    ln -s ktxtools "$ktx_dir/ktx"
fi

export PATH="$ktx_dir:$PATH"

npx @gltf-transform/cli uastc \
    "$(pwd)/assets/scenes/DamagedHelmet.glb" \
    "$(pwd)/assets/scenes/DamagedHelmet.ktx2.glb" \
    --level 2 \
    --rdo \
    --zstd 18

npx @gltf-transform/cli uastc \
    "$(pwd)/assets/scenes/FlightHelmet.glb" \
    "$(pwd)/assets/scenes/FlightHelmet.ktx2.glb" \
    --level 2 \
    --rdo \
    --zstd 18
