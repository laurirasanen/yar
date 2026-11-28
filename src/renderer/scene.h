#pragma once

#include "../public/ecs/sky.h"
#include "../renderer/pipeline.h"
#include "node.h"

#include <memory>
#include <vector>

namespace yar
{
struct BatchKey
{
    std::shared_ptr<SubMesh>        Mesh;
    std::shared_ptr<VulkanPipeline> Pipe;

    friend bool operator==(const BatchKey& lhs, const BatchKey& rhs)
    {
        return lhs.Mesh == rhs.Mesh && lhs.Pipe == rhs.Pipe;
    }
};

struct KeyHash
{
    std::size_t operator()(const BatchKey& k) const
    {
        return (
            (std::hash<std::shared_ptr<SubMesh>>()(k.Mesh)
             ^ (std::hash<std::shared_ptr<VulkanPipeline>>()(k.Pipe) << 1))
            >> 1
        );
    }
};

struct RenderBatch
{
    uint32_t              First;
    uint32_t              Count;
    std::vector<uint32_t> NodeIndices;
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

    std::vector<std::shared_ptr<Node>>                 m_nodes;
    std::unordered_map<BatchKey, RenderBatch, KeyHash> m_batches;

    SkyComponent* m_sky;
};

extern std::shared_ptr<Scene> g_scene;
}; // namespace yar
