#pragma once

#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <vector>

#include "../material.h"
#include "../renderer/data_types.h"
#include "../util.h"
#include "component.h"
#include "entity.h"
#include "grass_lod.h"
#include "transform.h"

namespace yar
{
class GrassComponent : public Component
{
  public:
    GrassComponent(Entity* owner, const std::vector<ShaderVertex> triangles, float density = 1.0f) :
        Component(owner)
    {
        m_blades    = {};
        m_material  = std::make_shared<Material>();
        auto shader = g_resources->LoadAsync<Shader>("grass.slang");
        m_material->SetShader(shader);
        m_material->EnableCulling(false);
        GenerateBlades(triangles, density);
        m_chunks = BuildGrassChunks(m_blades, ChunkSize);
    }

    const std::vector<GrassBlade>* GetBlades() const
    {
        return &m_blades;
    }

    const std::vector<GrassChunk>& GetChunks() const
    {
        return m_chunks;
    }

    const std::shared_ptr<Material> GetMaterial() const
    {
        return m_material;
    }

    static constexpr float ChunkSize = 3.0f;

  private:
    void GenerateBlades(const std::vector<ShaderVertex> triangles, float density)
    {
        const auto trans = m_owner->GetComponent<TransformComponent>()->GetTransform();

        const float grassDensity = density * 1000.0f;

        for (uint32_t i = 0; i < triangles.size(); i += 3)
        {
            const auto v0 = triangles[i];
            const auto v1 = triangles[i + 1];
            const auto v2 = triangles[i + 2];

            const float area =
                0.5f
                * glm::length(glm::cross(v1.position - v0.position, v2.position - v0.position));

            const uint32_t bladeCount = static_cast<uint32_t>(std::ceil(area * grassDensity));
            for (uint32_t j = 0; j < bladeCount; j++)
            {
                glm::vec3 pos = {};
                RAND_BARYCENTRIC(pos, v0.position, v1.position, v2.position);

                const float     normalRandomness = 1.0f;
                const float     r0     = Random::Value(normalRandomness) - 0.5f * normalRandomness;
                const float     r1     = Random::Value(normalRandomness) - 0.5f * normalRandomness;
                const float     r2     = Random::Value(normalRandomness) - 0.5f * normalRandomness;
                const glm::vec3 rand   = glm::vec3(r0, r1, r2);
                const glm::vec3 normal = glm::normalize(v0.normal + v1.normal + v2.normal + rand);

                glm::vec3 tangent = glm::normalize(v0.tangent + v1.tangent + v2.tangent);
                tangent           = glm::normalize(tangent - glm::dot(tangent, normal) * normal);
                auto m  = glm::rotate(glm::identity<glm::mat4x4>(), Random::Value(360.0f), normal);
                tangent = m * glm::vec4(tangent, 1.0);

                m_blades.push_back(
                    {.position = trans->ToGlobalSpace(pos),
                     .normal   = glm::vec<3, _Float16>(normal.x, normal.y, normal.z),
                     .tangent  = glm::vec<3, _Float16>(tangent.x, tangent.y, tangent.z),
                     .scale    = 1.5f16,
                     .softness = 0.7f16}
                );
            }
        }
    }

    std::vector<GrassBlade>   m_blades;
    std::vector<GrassChunk>   m_chunks;
    std::shared_ptr<Material> m_material;
};
}; // namespace yar
