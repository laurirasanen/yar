#pragma once

#include "../public/ecs/sky.h"
#include "node.h"

#include <memory>
#include <vector>

namespace yar
{
struct RenderBatch
{
    std::shared_ptr<SubMesh>  Mesh;
    std::shared_ptr<Material> Mat;
    uint32_t                  First;
    uint32_t                  Count;
    std::vector<uint32_t>     NodeIndices;
};

class Scene
{
  public:
    Scene();
    ~Scene();

    Scene(const Scene&)            = delete;
    Scene(Scene&&)                 = delete;
    Scene& operator=(const Scene&) = delete;
    Scene& operator=(Scene&&)      = delete;

    void Update(const std::vector<std::shared_ptr<Entity>>& entities);

    void SetSky(SkyComponent* sky)
    {
        m_sky = sky;
    }

    void Render();

  private:
    void CullNodes();

    void BatchNodes();

    void UpdateDescriptor();

    std::vector<std::shared_ptr<Node>> m_nodes;
    std::vector<RenderBatch>           m_batches;

    SkyComponent* m_sky;
};

extern std::shared_ptr<Scene> g_scene;
}; // namespace yar
