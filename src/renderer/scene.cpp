#include "scene.h"
#include "../public/ecs/boxmesh.h"
#include "../public/ecs/entity.h"
#include "../public/ecs/mesh.h"
#include "../public/ecs/transform.h"
#include "../public/renderer/irenderer.h"
#include "../public/resource/mesh.h"
#include "../public/time_util.h"
#include "../renderer/pipeline.h"
#include "../renderer/renderer.h"

#include <algorithm>

namespace yar
{
Scene::Scene()
{
}

Scene::~Scene()
{
}

void Scene::Update(const std::vector<std::shared_ptr<Entity>>& entities)
{
    const auto startTime = Time::Now();
    auto&      stats     = g_renderer->GetRenderStats();

    m_nodes.clear();
    m_sky = nullptr;

    for (const auto& ent : entities)
    {
        const auto mesh  = ent->GetComponent<MeshComponent>();
        const auto box   = ent->GetComponent<BoxMeshComponent>();
        const auto trans = ent->GetComponent<TransformComponent>();
        if (!trans)
        {
            continue;
        }
        const auto t = *trans->GetTransform();

        if (mesh != nullptr)
        {
            const auto subMeshes = mesh->GetMesh()->GetSubMeshes();
            for (const auto& m : subMeshes)
            {
                auto node = std::make_shared<Node>();
                node->SetMesh(m);
                node->SetTransform(t);
                m_nodes.push_back(node);
            }
        }
        if (box != nullptr)
        {
            const auto m    = box->GetSubMesh();
            auto       node = std::make_shared<Node>();
            node->SetMesh(m);
            node->SetTransform(t);
            m_nodes.push_back(node);
        }
    }

    stats.SceneUpdateTime = Time::Now() - startTime;

    CullNodes();
    BatchNodes();

    UpdateDescriptor();
}

void Scene::Render()
{
    const auto startTime = Time::Now();
    auto&      stats     = g_renderer->GetRenderStats();
    const auto renderer  = static_pointer_cast<Renderer>(g_renderer);

    uint32_t                        batchIdx = 0;
    std::shared_ptr<VulkanPipeline> prevPipe = nullptr;

    for (const auto& batch : m_batches)
    {
        if (batch.Count <= 0)
        {
            continue;
        }

        const auto& pipe = renderer->GetPipeline(batch.Mat);
        if (pipe == nullptr)
        {
            continue;
        }

        stats.BatchCount++;
        stats.NodeCount += batch.Count;

        renderer->BeginDebugLabel(
            std::format("Batch {} (f: {}, c: {})", batchIdx, batch.First, batch.Count).c_str(),
            {}
        );

        if (pipe != prevPipe)
        {
            g_renderer->BindPipeline(pipe->GetVkPipeline(), pipe->GetVkPipelineLayout());
            g_renderer->BindDescriptor(pipe->GetVkPipelineLayout());
            prevPipe = pipe;
        }

        stats.IndexCount += batch.Count * batch.Mesh->GetIndexCount();
        stats.VertexCount += batch.Count * batch.Mesh->GetVertexCount();

        // TODO indirect draw
        renderer->DrawWithBuffers(batch.Mesh->GetIndexBuffer(), batch.First, batch.Count);

        renderer->EndDebugLabel();
        batchIdx++;
    }

    if (m_sky)
    {
        const auto& pipe = renderer->GetPipeline(m_sky->GetMaterial());
        if (pipe)
        {
            renderer->BeginDebugLabel("Sky", {0.5f, 0.75f, 1.0f, 0.8f});
            g_renderer->BindPipeline(pipe->GetVkPipeline(), pipe->GetVkPipelineLayout());
            g_renderer->BindDescriptor(pipe->GetVkPipelineLayout());
            vkCmdDraw(renderer->GetDevice().GetCommandBuffer(), 3, 1, 0, 0);
            renderer->EndDebugLabel();
        }
    }

    stats.SceneRenderTime = Time::Now() - startTime;
}

void Scene::CullNodes()
{
    const auto startTime = Time::Now();
    auto&      stats     = g_renderer->GetRenderStats();
    const auto camera    = g_renderer->GetCamera();

    if (camera == nullptr)
    {
        m_nodes.clear();
        stats.SceneCullTime = Time::Now() - startTime;
        return;
    }

    std::vector<std::shared_ptr<Node>> visible;
    for (auto& node : m_nodes)
    {
        if (!node->IsRenderable() || node->FrustumCull(camera))
        {
            stats.CulledNodeCount++;
            stats.CulledIndexCount += node->GetIndexCount();
            stats.CulledVertexCount += node->GetVertexCount();
        }
        else
        {
            visible.push_back(node);
        }
    }
    m_nodes = visible;

    stats.SceneCullTime = Time::Now() - startTime;
}

void Scene::BatchNodes()
{
    auto       startTime = Time::Now();
    auto&      stats     = g_renderer->GetRenderStats();
    const auto renderer  = static_pointer_cast<Renderer>(g_renderer);
    const auto camera    = renderer->GetCamera();

    m_batches.clear();

    uint32_t nodeIdx = 0;
    for (const auto& node : m_nodes)
    {
        const auto& mesh     = node->GetMesh();
        const auto  material = node->GetMaterial();
        bool        found    = false;

        for (auto& b : m_batches)
        {
            const auto pipe1        = renderer->GetPipeline(b.Mat);
            const auto pipe2        = renderer->GetPipeline(material);
            const auto samePipeline = pipe1 != nullptr && pipe1 == pipe2;
            if (b.Mesh == mesh && samePipeline)
            {
                b.Count++;
                b.NodeIndices.push_back(nodeIdx);
                found = true;
                break;
            }
        }

        if (!found)
        {
            m_batches.push_back({
                .Mesh        = mesh,
                .Mat         = material,
                .First       = 0,
                .Count       = 1,
                .NodeIndices = {nodeIdx},
            });
        }

        nodeIdx++;
    }

    stats.SceneBatchTime = Time::Now() - startTime;
    startTime            = Time::Now();

    if (camera != nullptr)
    {
        const auto         eye = camera->transform.GetPosition();
        std::vector<float> distances(m_nodes.size());

        for (size_t i = 0; i < m_nodes.size(); i++)
        {
            const auto d = m_nodes[i]->GetGlobalTransform().GetPosition() - eye;
            distances[i] = glm::dot(d, d);
        }

        const auto byDistance = [&](uint32_t idx) { return distances[idx]; };
        for (auto& batch : m_batches)
        {
            std::ranges::sort(batch.NodeIndices, {}, byDistance);
        }

        std::ranges::sort(m_batches, {}, [&](const auto& b) {
            return distances[b.NodeIndices[0]];
        });
    }

    uint32_t firstNode = 0;
    for (auto& batch : m_batches)
    {
        batch.First = firstNode;
        firstNode += batch.Count;
    }

    stats.SceneSortTime = Time::Now() - startTime;
}

void Scene::UpdateDescriptor()
{
    const auto startTime = Time::Now();
    auto&      stats     = g_renderer->GetRenderStats();

    std::vector<std::shared_ptr<Node>> flattened = {};
    flattened.reserve(m_nodes.size());

    for (const auto& batch : m_batches)
    {
        for (const auto idx : batch.NodeIndices)
        {
            flattened.push_back(m_nodes[idx]);
        }
    }

    const auto renderer = static_pointer_cast<Renderer>(g_renderer);
    renderer->UpdateDescriptor(flattened);

    stats.SceneDescriptorTime = Time::Now() - startTime;
}
} // namespace yar
