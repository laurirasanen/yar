#include "render_graph.h"
#include "../public/renderer/irenderer.h"

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <vulkan/vulkan_core.h>

namespace yar
{
constexpr bool IsWrite(RenderGraphAccess access)
{
    return access != RenderGraphAccess::Read;
}

constexpr VkImageUsageFlags UsageForAcces(RenderGraphAccess access)
{
    switch (access)
    {
        case RenderGraphAccess::Read:
            return VK_IMAGE_USAGE_SAMPLED_BIT;
        case RenderGraphAccess::WriteColor:
            return VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        case RenderGraphAccess::WriteDepth:
            return VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    }
    return 0;
}

RenderGraphPassBuilder& RenderGraphPassBuilder::Read(RenderGraphHandle handle)
{
    m_graph.AddDependency(m_pass, {handle, RenderGraphAccess::Read, VK_ATTACHMENT_LOAD_OP_LOAD});
    return *this;
}

RenderGraphPassBuilder& RenderGraphPassBuilder::Write(
    RenderGraphHandle  handle,
    VkAttachmentLoadOp loadOp,
    RenderGraphAccess  access
)
{
    m_graph.AddDependency(m_pass, {handle, access, loadOp});
    return *this;
}

void RenderGraphPassBuilder::Execute(RenderGraphExecuteFunc func)
{
    m_graph.m_passes[m_pass].execute = std::move(func);
}

RenderGraphHandle RenderGraph::AddResource(
    std::string             name,
    const RenderGraphImage& image,
    VkImageAspectFlags      aspect,
    VkImageLayout           srcLayout,
    VkImageLayout           dstLayout
)
{
    // throw on invalid layout
    [[maybe_unused]] const RenderGraphState src(srcLayout);
    [[maybe_unused]] const RenderGraphState dst(dstLayout);

    m_compiled = false;

    RenderGraphResource resource {};
    resource.name      = std::move(name);
    resource.image     = image;
    resource.aspect    = aspect;
    resource.srcLayout = srcLayout;
    resource.dstLayout = dstLayout;
    m_resources.push_back(std::move(resource));

    return RenderGraphHandle(static_cast<uint32_t>(m_resources.size() - 1));
}

RenderGraphHandle RenderGraph::CreateImage(std::string name, const RenderGraphImageDesc& desc)
{
    if (desc.width == 0 || desc.height == 0 || desc.format == VK_FORMAT_UNDEFINED)
    {
        throw std::runtime_error(std::format("Invalid image description for {}", name));
    }

    m_compiled = false;

    RenderGraphResource resource {};
    resource.name        = std::move(name);
    resource.aspect      = ImageAspectFromFormat(desc.format);
    resource.srcLayout   = VK_IMAGE_LAYOUT_UNDEFINED;
    resource.dstLayout   = VK_IMAGE_LAYOUT_UNDEFINED;
    resource.isTransient = true;
    resource.desc        = desc;
    m_resources.push_back(std::move(resource));

    return RenderGraphHandle(static_cast<uint32_t>(m_resources.size() - 1));
}

const RenderGraphImage& RenderGraph::GetImage(RenderGraphHandle handle) const
{
    CheckHandle(handle);

    const auto& resource = m_resources[handle.index];
    if (resource.isTransient && (!m_compiled || resource.slot == RG_INVALID_INDEX))
    {
        throw std::runtime_error(std::format("Resource {} has no backing image", resource.name));
    }
    return resource.image;
}

void RenderGraph::MarkOutput(RenderGraphHandle resource)
{
    CheckHandle(resource);
    m_compiled                           = false;
    m_resources[resource.index].isOutput = true;
}

RenderGraphPassBuilder RenderGraph::AddPass(std::string name)
{
    m_compiled = false;
    RenderGraphPass pass {};
    pass.name = std::move(name);
    m_passes.push_back(pass);
    return RenderGraphPassBuilder(*this, static_cast<uint32_t>(m_passes.size() - 1));
}

void RenderGraph::Compile()
{
    Cull();

    const auto startTime = Time::Now();

    std::vector<RenderGraphState> states;
    states.reserve(m_resources.size());
    for (const auto& resource : m_resources)
    {
        states.push_back(RenderGraphState(resource.srcLayout));
    }

    const auto                                   pooledImageCount = AllocateImages();
    std::vector<std::optional<RenderGraphState>> imageStates(pooledImageCount);
    std::vector<bool>                            imageVisited(m_resources.size(), false);

    for (auto& pass : m_passes)
    {
        pass.barriers.clear();

        if (pass.culled)
        {
            continue;
        }

        const RenderGraphImage* firstAttachment = nullptr;
        for (const auto& dep : pass.dependencies)
        {
            if (!IsWrite(dep.access))
            {
                continue;
            }

            const auto& image = m_resources[dep.resource.index].image;
            if (firstAttachment != nullptr
                && (image.width != firstAttachment->width
                    || image.height != firstAttachment->height))
            {
                throw std::runtime_error(
                    std::format("Pass {} writes attachments of different sizes", pass.name)
                );
            }
            firstAttachment = &image;
        }

        for (const auto& dep : pass.dependencies)
        {
            const auto& resource = m_resources[dep.resource.index];
            auto&       current  = states[dep.resource.index];
            const auto  next     = RenderGraphState(dep.access, dep.loadOp);

            if (resource.isTransient && !imageVisited[dep.resource.index])
            {
                imageVisited[dep.resource.index] = true;
                if (imageStates[resource.slot])
                {
                    current        = *imageStates[resource.slot];
                    current.layout = VK_IMAGE_LAYOUT_UNDEFINED;
                }
            }

            if (current.layout != next.layout || current.isWrite || next.isWrite)
            {
                pass.barriers.push_back(RenderGraphBarrier(dep.resource, current, next));
                current = next;
            }
            else
            {
                current.stage |= next.stage;
            }
        }

        for (const auto& dep : pass.dependencies)
        {
            const auto& resource = m_resources[dep.resource.index];
            if (resource.isTransient)
            {
                imageStates[resource.slot] = states[dep.resource.index];
            }
        }
    }

    m_finalBarriers.clear();
    for (uint32_t i = 0; i < m_resources.size(); i++)
    {
        const auto dstLayout = m_resources[i].dstLayout;

        if (dstLayout == VK_IMAGE_LAYOUT_UNDEFINED)
        {
            continue;
        }

        if (states[i].layout != dstLayout || states[i].isWrite)
        {
            m_finalBarriers.push_back(
                RenderGraphBarrier(RenderGraphHandle(i), states[i], RenderGraphState(dstLayout))
            );
        }
    }

    m_compiled = true;

    if (g_renderer)
    {
        g_renderer->GetRenderStats().RenderGraphCompileTime = Time::Now() - startTime;
    }
}

void RenderGraph::Execute(VkCommandBuffer commandBuffer) const
{
    if (!m_compiled)
    {
        throw std::runtime_error("Tried to execute uncompiled render graph");
    }

    const auto startTime = Time::Now();

    for (const auto& pass : m_passes)
    {
        if (pass.culled)
        {
            continue;
        }

        const auto passStartTime = Time::Now();

        RecordBarriers(commandBuffer, pass.barriers);

        if (m_debug.begin)
        {
            m_debug.begin(commandBuffer, pass.name.c_str());
        }

        const bool rendering = BeginRendering(commandBuffer, pass);

        if (pass.execute)
        {
            pass.execute(commandBuffer, *this);
        }

        if (rendering)
        {
            vkCmdEndRendering(commandBuffer);
        }

        if (m_debug.end)
        {
            m_debug.end(commandBuffer);
        }

        g_renderer->GetRenderStats().RenderGraphPasses.push_back(
            {pass.name, Time::Now() - passStartTime}
        );
    }

    RecordBarriers(commandBuffer, m_finalBarriers);

    if (g_renderer)
    {
        g_renderer->GetRenderStats().RenderGraphExecuteTime = Time::Now() - startTime;
    }
}

void RenderGraph::Cull()
{
    const auto startTime = Time::Now();

    std::vector<bool> needed(m_resources.size());
    for (size_t i = 0; i < m_resources.size(); i++)
    {
        needed[i] = m_resources[i].isOutput;
    }

    for (auto pass = m_passes.rbegin(); pass != m_passes.rend(); ++pass)
    {
        bool alive = false;
        for (const auto& dep : pass->dependencies)
        {
            alive |= IsWrite(dep.access) && needed[dep.resource.index];
        }

        pass->culled = !alive;
        if (!alive)
        {
            continue;
        }

        for (const auto& dep : pass->dependencies)
        {
            if (!IsWrite(dep.access))
            {
                needed[dep.resource.index] = true;
            }
            else if (dep.loadOp != VK_ATTACHMENT_LOAD_OP_LOAD)
            {
                needed[dep.resource.index] = false;
            }
        }
    }

    if (g_renderer)
    {
        g_renderer->GetRenderStats().RenderGraphCullTime = Time::Now() - startTime;
    }
}

uint32_t RenderGraph::AllocateImages()
{
    std::vector<uint32_t> firstUse(m_resources.size(), RG_INVALID_INDEX);
    std::vector<uint32_t> lastUse(m_resources.size(), 0);

    for (auto& resource : m_resources)
    {
        if (resource.isTransient)
        {
            resource.usage = 0;
            resource.slot  = RG_INVALID_INDEX;
            resource.image = {};
        }
    }

    for (uint32_t p = 0; p < m_passes.size(); p++)
    {
        if (m_passes[p].culled)
        {
            continue;
        }

        for (const auto& dep : m_passes[p].dependencies)
        {
            const auto r = dep.resource.index;

            firstUse[r] = std::min(firstUse[r], p);
            lastUse[r]  = p;

            if (m_resources[r].isTransient)
            {
                m_resources[r].usage |= UsageForAcces(dep.access);
            }
        }
    }

    std::vector<uint32_t> order;
    for (uint32_t r = 0; r < m_resources.size(); r++)
    {
        if (!m_resources[r].isTransient || firstUse[r] == RG_INVALID_INDEX)
        {
            continue;
        }

        if (m_resources[r].isOutput)
        {
            lastUse[r] = static_cast<uint32_t>(m_passes.size());
        }

        order.push_back(r);
    }

    if (order.empty())
    {
        return 0;
    }

    if (m_pool == nullptr)
    {
        throw std::runtime_error("Render graph owns images but has no poool");
    }

    // The same graph should always map to the same pool instances.
    std::ranges::stable_sort(order, {}, [&](uint32_t r) { return firstUse[r]; });

    struct ImageSlot
    {
        RenderGraphImageKey key;
        uint32_t            instance;
        uint32_t            lastUse;
        RenderGraphImage    image;
    };

    std::vector<ImageSlot> slots;

    for (const auto r : order)
    {
        auto&                     resource = m_resources[r];
        const RenderGraphImageKey imageKey {
            resource.desc.width,
            resource.desc.height,
            resource.desc.format,
            resource.usage
        };

        auto slot = std::ranges::find_if(slots, [&](const ImageSlot& s) {
            return s.key == imageKey && s.lastUse < firstUse[r];
        });

        if (slot == slots.end())
        {
            const auto instance = static_cast<uint32_t>(
                std::ranges::count_if(slots, [&](const ImageSlot& s) { return s.key == imageKey; })
            );
            slots.push_back({imageKey, instance, 0, m_pool->GetImage(imageKey, instance)});
            slot = std::prev(slots.end());
        }

        slot->lastUse  = lastUse[r];
        resource.slot  = static_cast<uint32_t>(std::distance(slots.begin(), slot));
        resource.image = slot->image;
    }

    return static_cast<uint32_t>(slots.size());
}

void RenderGraph::RecordBarriers(
    VkCommandBuffer                        commandBuffer,
    const std::vector<RenderGraphBarrier>& barriers
) const
{
    if (barriers.empty())
    {
        return;
    }

    std::vector<VkImageMemoryBarrier2> vkBarriers;
    vkBarriers.reserve(barriers.size());

    for (const auto& b : barriers)
    {
        const auto& resource = m_resources[b.resource.index];

        VkImageSubresourceRange range {};
        range.aspectMask     = resource.aspect;
        range.baseMipLevel   = 0;
        range.levelCount     = 1;
        range.baseArrayLayer = 0;
        range.layerCount     = 1;

        VkImageMemoryBarrier2 vkb {};
        vkb.sType            = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        vkb.srcStageMask     = b.srcStage;
        vkb.dstStageMask     = b.dstStage;
        vkb.srcAccessMask    = b.srcAccess;
        vkb.dstAccessMask    = b.dstAccess;
        vkb.oldLayout        = b.srcLayout;
        vkb.newLayout        = b.dstLayout;
        vkb.image            = resource.image.image;
        vkb.subresourceRange = range;

        vkBarriers.push_back(vkb);
    }

    VkDependencyInfo dep {};
    dep.sType                   = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    dep.imageMemoryBarrierCount = static_cast<uint32_t>(vkBarriers.size());
    dep.pImageMemoryBarriers    = vkBarriers.data();

    vkCmdPipelineBarrier2(commandBuffer, &dep);
}

void RenderGraph::AddDependency(uint32_t pass, RenderGraphDependency dep)
{
    CheckHandle(dep.resource);

    m_compiled = false;

    auto& dependencies = m_passes[pass].dependencies;
    for (const auto& existing : dependencies)
    {
        if (existing.resource.index != dep.resource.index)
        {
            continue;
        }

        if (IsWrite(existing.access) || IsWrite(dep.access))
        {
            throw std::runtime_error(
                std::format(
                    "Pass {} uses {} as both input and output",
                    m_passes[pass].name,
                    m_resources[dep.resource.index].name
                )
            );
        }

        return;
    }
    dependencies.push_back(dep);
}

void RenderGraph::CheckHandle(RenderGraphHandle handle) const
{
    if (!handle.IsValid() || handle.index >= m_resources.size())
    {
        throw std::runtime_error("Invalid render graph handle");
    }
}

bool RenderGraph::BeginRendering(VkCommandBuffer commandBuffer, const RenderGraphPass& pass) const
{
    std::vector<VkRenderingAttachmentInfo> colors;
    VkRenderingAttachmentInfo              depth {};
    bool                                   hasDepth = false;
    VkExtent2D                             extent {};

    for (const auto& dep : pass.dependencies)
    {
        if (!IsWrite(dep.access))
        {
            continue;
        }

        const auto& image = m_resources[dep.resource.index].image;

        extent.width  = image.width;
        extent.height = image.height;

        VkRenderingAttachmentInfo info {};
        info.sType     = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        info.imageView = image.imageView;
        info.loadOp    = dep.loadOp;
        info.storeOp   = VK_ATTACHMENT_STORE_OP_STORE;

        if (dep.access == RenderGraphAccess::WriteDepth)
        {
            info.imageLayout             = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            info.clearValue.depthStencil = {1.0f, 0};
            depth                        = info;
            hasDepth                     = true;
        }
        else
        {
            info.imageLayout      = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            info.clearValue.color = {
                {0.0f, 0.0f, 0.0f, 1.0f}
            };
            colors.push_back(info);
        }
    }

    if (colors.empty() && !hasDepth)
    {
        return false;
    }

    VkRenderingInfo renderingInfo {};
    renderingInfo.sType      = VK_STRUCTURE_TYPE_RENDERING_INFO;
    renderingInfo.renderArea = {
        {0, 0},
        extent
    };
    renderingInfo.layerCount           = 1;
    renderingInfo.colorAttachmentCount = static_cast<uint32_t>(colors.size());
    renderingInfo.pColorAttachments    = colors.data();
    renderingInfo.pDepthAttachment     = hasDepth ? &depth : nullptr;

    vkCmdBeginRendering(commandBuffer, &renderingInfo);

    VkViewport viewport {};
    viewport.x        = 0.0f;
    viewport.y        = 0.0f;
    viewport.width    = static_cast<float>(extent.width);
    viewport.height   = static_cast<float>(extent.height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(commandBuffer, 0, 1, &viewport);

    VkRect2D scissor {};
    scissor.offset = {0, 0};
    scissor.extent = extent;
    vkCmdSetScissor(commandBuffer, 0, 1, &scissor);

    return true;
}

}; // namespace yar
