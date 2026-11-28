#pragma once

#include <vector>

#include "../renderer/data_types.h"
#include "../resource/mesh.h"
#include "component.h"
#include "entity.h"
#include "transform.h"

namespace yar
{
class GrassComponent : public Component
{
  public:
    GrassComponent(Entity* owner, std::shared_ptr<SubMesh> mesh) : Component(owner), m_mesh(mesh)
    {
        m_blades    = {};
        m_material  = std::make_shared<Material>();
        auto shader = g_resources->LoadAsync<Shader>("grass.slang");
        m_material->SetShader(shader);
        m_material->EnableCulling(false);
        GenerateBlades();
    }

    const std::vector<GrassBlade>* GetBlades() const
    {
        return &m_blades;
    }

    const std::shared_ptr<Material> GetMaterial() const
    {
        return m_material;
    }

    // Should match spineVertices in grass.slang
    static constexpr uint32_t SpineVertexCount = 8;
    static constexpr uint32_t VertexCount      = 6 * (SpineVertexCount - 1);

  private:
    void GenerateBlades()
    {
        const auto trans = m_owner->GetComponent<TransformComponent>()->GetTransform();

        // TODO: distribute uniformly on surface of m_mesh
        m_blades.push_back(
            {.position = trans->ToGlobalSpace(glm::vec3(0, 0.5f, 0)),
             .normal   = glm::vec3(0, 1.0f, 0),
             .tangent  = glm::vec3(1.0f, 0, 0),
             .scale    = 1.0f}
        );
        m_blades.push_back(
            {.position = trans->ToGlobalSpace(glm::vec3(0.1f, 0.5f, 0)),
             .normal   = glm::vec3(0, 0.707f, 0.707f),
             .tangent  = glm::vec3(1.0f, 0, 0),
             .scale    = 1.0f}
        );
        m_blades.push_back(
            {.position = trans->ToGlobalSpace(glm::vec3(0.2f, 0.7f, 0)),
             .normal   = glm::vec3(0, 0, 1.0f),
             .tangent  = glm::vec3(1.0f, 0, 0),
             .scale    = 1.0f}
        );
        m_blades.push_back(
            {.position = trans->ToGlobalSpace(glm::vec3(0.3f, 0.8f, 0)),
             .normal   = glm::vec3(0, -1.0f, 0),
             .tangent  = glm::vec3(1.0f, 0, 0),
             .scale    = 1.0f}
        );
    }

    std::shared_ptr<SubMesh>  m_mesh;
    std::vector<GrassBlade>   m_blades;
    std::shared_ptr<Material> m_material;
};
}; // namespace yar
