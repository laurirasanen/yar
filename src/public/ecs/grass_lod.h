#pragma once

#include "../geometry.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <random>
#include <tuple>
#include <vector>

namespace yar
{
struct GrassChunk
{
    AABB     bounds;
    uint32_t first;
    uint32_t count;
};

struct GrassLod
{
    uint8_t segments;
    float   fraction;
};

// Should match grass.slang
struct GrassDrawData
{
    uint32_t segments;
    float    visibleCount;
    float    widthScale;
};

constexpr uint8_t MaxGrassSegments   = 7;
constexpr float   GrassMaxDistance   = 50.0f;
constexpr float   GrassBoundsPadding = 0.2f;

inline std::vector<GrassChunk> BuildGrassChunks(std::vector<GrassBlade>& blades, float cellSize)
{
    std::map<std::tuple<int, int, int>, std::vector<GrassBlade>> cells;
    float                                                        maxScale = 1.0f;
    for (const auto& blade : blades)
    {
        const glm::ivec3 c = glm::floor(blade.position / cellSize);
        cells[{c.x, c.y, c.z}].push_back(blade);
        maxScale = std::max(maxScale, static_cast<float>(blade.scale));
    }

    std::mt19937 fixedRng(0x0451);

    std::vector<GrassChunk> chunks;
    chunks.reserve(cells.size());

    // Reorder blades so each chunk is a contiguous range.
    blades.clear();

    for (auto& [_, cell] : cells)
    {
        std::ranges::shuffle(cell, fixedRng);

        std::vector<glm::vec3> positions;
        positions.reserve(cell.size());
        for (const auto& blade : cell)
        {
            positions.push_back(blade.position);
        }

        AABB bounds(positions);
        bounds.min -= glm::vec3(maxScale * GrassBoundsPadding);
        bounds.max += glm::vec3(maxScale * GrassBoundsPadding);

        chunks.push_back(
            {.bounds = bounds,
             .first  = static_cast<uint32_t>(blades.size()),
             .count  = static_cast<uint32_t>(cell.size())}
        );
        blades.insert(blades.end(), cell.begin(), cell.end());
    }

    return chunks;
}

inline GrassLod SelectGrassLod(float distance)
{
    if (distance >= GrassMaxDistance)
    {
        return {.segments = 0, .fraction = 0.0f};
    }

    uint8_t     segments       = 1;
    const float minLodDistance = 1.0f;
    const float maxLodDistance = 10.0f;

    if (distance < minLodDistance)
    {
        segments = MaxGrassSegments;
    }
    else
    {
        const float t =
            std::clamp((distance - minLodDistance) / (maxLodDistance - minLodDistance), 0.0f, 1.0f);
        segments =
            static_cast<uint8_t>(std::lerp(static_cast<float>(MaxGrassSegments - 1), 1.0f, t));
    }

    const float densityDropStart = 10.0f;
    const float f                = std::clamp(
        (distance - densityDropStart) / (GrassMaxDistance - densityDropStart),
        0.0f,
        1.0f
    );
    const float fraction = std::lerp(1.0f, 0.1f, f);

    return {.segments = segments, .fraction = fraction};
}
}; // namespace yar
