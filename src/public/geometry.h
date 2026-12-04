#pragma once

#include "renderer/data_types.h"
#include "transform.h"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace yar
{
struct Plane
{
    glm::vec3 normal;
    float     distance;

    float SignedDistance(const glm::vec3& pos) const
    {
        return glm::dot(normal, pos) - distance;
    }
};

struct FrustumPlane
{
    glm::vec4 clip;

    float SignedDistance(const glm::vec3& pos) const
    {
        return glm::dot(clip, glm::vec4(pos, 1.0f));
    }
};

struct Frustum
{
    FrustumPlane near;
    FrustumPlane far;
    FrustumPlane top;
    FrustumPlane bottom;
    FrustumPlane left;
    FrustumPlane right;
};

struct AABB
{
    glm::vec3 min;
    glm::vec3 max;
    glm::vec3 center;

    AABB()                       = default;
    AABB(const AABB&)            = default;
    AABB(AABB&&)                 = default;
    AABB& operator=(const AABB&) = default;
    AABB& operator=(AABB&&)      = default;

    explicit AABB(const std::vector<glm::vec3>& positions)
    {
        min = positions[0];
        max = positions[0];
        for (size_t i = 1; i < positions.size(); i++)
        {
            min = glm::min(min, positions[i]);
            max = glm::max(max, positions[i]);
        }
        center = min + 0.5f * (max - min);
    }

    explicit AABB(const std::vector<ShaderVertex>& vertices)
    {
        min = vertices[0].position;
        max = vertices[0].position;
        for (size_t i = 1; i < vertices.size(); i++)
        {
            min = glm::min(min, vertices[i].position);
            max = glm::max(max, vertices[i].position);
        }
        center = min + 0.5f * (max - min);
    }

    AABB Transform(const Transform& t) const
    {
        const glm::vec3 corners[8] = {
            t.ToGlobalSpace(glm::vec4(min.x, min.y, min.z, 1.0f)),
            t.ToGlobalSpace(glm::vec4(max.x, min.y, min.z, 1.0f)),
            t.ToGlobalSpace(glm::vec4(min.x, max.y, min.z, 1.0f)),
            t.ToGlobalSpace(glm::vec4(max.x, max.y, min.z, 1.0f)),
            t.ToGlobalSpace(glm::vec4(min.x, min.y, max.z, 1.0f)),
            t.ToGlobalSpace(glm::vec4(max.x, min.y, max.z, 1.0f)),
            t.ToGlobalSpace(glm::vec4(min.x, max.y, max.z, 1.0f)),
            t.ToGlobalSpace(glm::vec4(max.x, max.y, max.z, 1.0f)),
        };

        AABB aabb = {};

        aabb.min = corners[0];
        aabb.max = corners[0];

        for (uint8_t i = 1; i < 8; i++)
        {
            aabb.min = glm::min(aabb.min, corners[i]);
            aabb.max = glm::max(aabb.max, corners[i]);
        }

        aabb.center = aabb.min + 0.5f * (aabb.max - aabb.min);

        return aabb;
    }

    float DistanceTo(const glm::vec3& p) const
    {
        return glm::length(p - glm::clamp(p, min, max));
    }
};

struct Sphere
{
    glm::vec3 center;
    float     radius;
};

struct Rect
{
    glm::ivec2 size;
    glm::ivec2 offset;
};
}; // namespace yar
