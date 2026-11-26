#!/bin/bash

set -euo pipefail

export PATH="$(pwd)/thirdparty/KTX-Software/build/Release:$PATH"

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
