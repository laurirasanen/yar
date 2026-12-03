#pragma once

#include "../renderer/data_types.h"
#include "../resource/mesh.h"
#include "../resource/resource.h"
#include "../resource/shader.h"
#include "component.h"

#include <cstdint>

namespace yar
{
class PlaneMeshComponent : public Component
{
  public:
    PlaneMeshComponent(Entity* owner, const glm::vec3& origin, const glm::vec2& size) :
        Component(owner)
    {
        const glm::vec2 uvScale = 2.0f * size;
        // clang-format off
        std::vector<ShaderVertex> vertices = {
            {{ size.x,  0.0f,  size.y},  {0.0f,  1.0f,  0.0f}, {}, {uvScale.x, uvScale.y}},
            {{ size.x,  0.0f, -size.y},  {0.0f,  1.0f,  0.0f}, {}, {uvScale.x, 0.0f}},
            {{-size.x,  0.0f,  size.y},  {0.0f,  1.0f,  0.0f}, {}, {0.0f,      uvScale.y}},
            {{-size.x,  0.0f, -size.y},  {0.0f,  1.0f,  0.0f}, {}, {0.0f,      0.0f}},
        };
        std::vector<uint32_t> indices = {
            0, 3, 2,  1, 3, 0,
        };
        // clang-format on
        auto indexBuffer = g_renderer->CreateBuffer(
            IndexBuffer,
            indices.data(),
            sizeof(uint32_t),
            static_cast<uint32_t>(indices.size())
        );
        Mesh::CalculateTangents(vertices, indices);

        auto shader = g_resources->LoadAsync<Shader>("uber.slang");
        auto tex    = g_resources->Load<Texture>(
            "assets/textures/dark_green.png",
            TextureType::TEX_ALBEDO,
            false
        );

        auto material = std::make_shared<Material>();
        material->SetShader(shader);
        material->SetTextures({tex});

        for (auto& v : vertices)
        {
            v.position += origin;
        }

        auto aabb = AABB(vertices);

        m_triangles.reserve(indices.size());
        for (const auto i : indices)
        {
            m_triangles.push_back(vertices[i]);
        }

        m_mesh =
            std::make_shared<SubMesh>(std::move(vertices), std::move(indexBuffer), material, aabb);
    }

    const std::shared_ptr<SubMesh> GetSubMesh() const
    {
        return m_mesh;
    }

    const std::vector<ShaderVertex>& GetTriangles() const
    {
        return m_triangles;
    }

  private:
    std::shared_ptr<SubMesh>  m_mesh;
    std::vector<ShaderVertex> m_triangles;
};
}; // namespace yar
