#include "scene.h"
#include "../public/ecs/boxmesh.h"
#include "../public/ecs/entity.h"
#include "../public/ecs/mesh.h"
#include "../public/ecs/planemesh.h"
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
        // TODO: this sucks, shouldn't have to list all mesh types...
        const auto mesh  = ent->GetComponent<MeshComponent>();
        const auto box   = ent->GetComponent<BoxMeshComponent>();
        const auto plane = ent->GetComponent<PlaneMeshComponent>();
        const auto trans = ent->GetComponent<TransformComponent>();
        if (!trans)
        {
            continue;
        }
        const auto t = *trans->GetTransform();

        if (mesh != nullptr && mesh->GetMesh().IsValid())
        {
            const auto subMeshes = mesh->GetMesh()->GetSubMeshes();
            for (const auto& m : subMeshes)
            {
                auto node = std::make_shared<Node>();
                node->SetMesh(m);
                node->SetTransform(t);
                node->SetGrass(ent->GetComponent<GrassComponent>());
                m_nodes.push_back(node);
            }
        }
        if (box != nullptr)
        {
            const auto m    = box->GetSubMesh();
            auto       node = std::make_shared<Node>();
            node->SetMesh(m);
            node->SetTransform(t);
            node->SetGrass(ent->GetComponent<GrassComponent>());
            m_nodes.push_back(node);
        }
        if (plane != nullptr)
        {
            const auto m    = plane->GetSubMesh();
            auto       node = std::make_shared<Node>();
            node->SetMesh(m);
            node->SetTransform(t);
            node->SetGrass(ent->GetComponent<GrassComponent>());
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

    for (const auto& it : m_batches)
    {
        const auto pipe  = it.first.Pipe;
        const auto mesh  = it.first.Mesh;
        const auto batch = it.second;

        if (batch.Count <= 0)
        {
            continue;
        }

        if (pipe == nullptr)
        {
            continue;
        }

        stats.BatchCount++;
        stats.NodeCount += batch.Count;

        renderer->BeginDebugLabel(
            std::format("Batch {} (first: {}, count: {})", batchIdx, batch.First, batch.Count)
                .c_str(),
            {}
        );

        if (pipe != prevPipe)
        {
            g_renderer->BindPipeline(pipe->GetVkPipeline(), pipe->GetVkPipelineLayout());
            g_renderer->BindDescriptor(pipe->GetVkPipelineLayout());
            prevPipe = pipe;
        }

        stats.IndexCount += batch.Count * mesh->GetIndexCount();
        stats.VertexCount += batch.Count * mesh->GetVertexCount();

        // TODO indirect draw
        renderer->DrawWithBuffers(mesh->GetIndexBuffer(), batch.First, batch.Count);

        renderer->EndDebugLabel();
        batchIdx++;
    }

    // TODO this should be shared for all grass components...
    std::shared_ptr<Material> grassMaterial = nullptr;
    for (const auto& node : m_nodes)
    {
        const auto grass = node->GetGrass();
        if (grass)
        {
            if (!grassMaterial)
            {
                grassMaterial = grass->GetMaterial();
            }
        }
    }

    if (grassMaterial)
    {

        const auto& pipe = renderer->GetPipeline(grassMaterial);
        if (pipe)
        {
            const auto camera = renderer->GetCamera();
            const auto eye    = camera->transform.GetPosition();
            const auto layout = pipe->GetVkPipelineLayout();

            renderer->BeginDebugLabel("Grass", {});
            g_renderer->BindPipeline(pipe->GetVkPipeline(), layout);
            g_renderer->BindDescriptor(layout);

            uint32_t baseOffset = 0;
            uint32_t drawn      = 0;
            for (const auto& node : m_nodes)
            {
                const auto grass = node->GetGrass();
                if (!grass)
                {
                    continue;
                }

                for (const auto& chunk : grass->GetChunks())
                {
                    const uint32_t first = baseOffset + chunk.first;
                    if (first >= GRASS_BUFF_SIZE || !camera->IsInFrustum(chunk.bounds))
                    {
                        continue;
                    }

                    const auto lod = SelectGrassLod(chunk.bounds.DistanceTo(eye));
                    if (lod.fraction <= 0.0f)
                    {
                        continue;
                    }

                    const float    visible = static_cast<float>(chunk.count) * lod.fraction;
                    const uint32_t count   = std::min(
                        static_cast<uint32_t>(std::ceil(visible)),
                        GRASS_BUFF_SIZE - first
                    );

                    renderer->PushDrawData(
                        layout,
                        GrassDrawData {
                            .segments     = lod.segments,
                            .visibleCount = visible,
                            .widthScale   = 1.0f / lod.fraction
                        }
                    );
                    renderer->Draw(6 * lod.segments, first, count);
                    drawn += count;
                }

                baseOffset += static_cast<uint32_t>(grass->GetBlades()->size());
            }

            stats.GrassBladeCount = drawn;
            renderer->EndDebugLabel();
        }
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
        const auto  pipe     = renderer->GetPipeline(material);

        if (pipe == nullptr)
        {
            nodeIdx++;
            continue;
        }

        const auto        key   = BatchKey {.Mesh = mesh, .Pipe = pipe};
        const RenderBatch batch = {
            .First       = 0,
            .Count       = 0,
            .NodeIndices = {},
        };
        const auto [it, isNewBatch] = m_batches.try_emplace(key, batch);

        auto& b = it->second;
        b.Count++;
        b.NodeIndices.push_back(nodeIdx);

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
        for (auto& it : m_batches)
        {
            std::ranges::sort(it.second.NodeIndices, {}, byDistance);
        }

        /*
        std::ranges::sort(m_batches, {}, [&](const auto& it) {
            return distances[it.second.NodeIndices[0]];
        });
        */
    }

    uint32_t firstNode = 0;
    for (auto& it : m_batches)
    {
        it.second.First = firstNode;
        firstNode += it.second.Count;
    }

    stats.SceneSortTime = Time::Now() - startTime;
}

void Scene::UpdateDescriptor()
{
    const auto startTime = Time::Now();
    auto&      stats     = g_renderer->GetRenderStats();

    std::vector<std::shared_ptr<Node>> flattened = {};
    flattened.reserve(m_nodes.size());

    for (const auto& it : m_batches)
    {
        for (const auto idx : it.second.NodeIndices)
        {
            flattened.push_back(m_nodes[idx]);
        }
    }

    const auto renderer = static_pointer_cast<Renderer>(g_renderer);
    renderer->UpdateDescriptor(flattened);

    stats.SceneDescriptorTime = Time::Now() - startTime;
}
} // namespace yar
