#pragma once

#include <cstdint>
#include <format>
#include <functional>
#include <string>
#include <vector>

#include <vulkan/vulkan_core.h>

#include "render_graph_pool.h"

#define RG_INVALID_INDEX UINT32_MAX

namespace yar
{
struct RenderGraphImageDesc
{
    uint32_t width  = 0;
    uint32_t height = 0;
    VkFormat format = VK_FORMAT_UNDEFINED;
};

struct RenderGraphHandle
{
    uint32_t index = RG_INVALID_INDEX;

    bool IsValid() const
    {
        return index != RG_INVALID_INDEX;
    }
};

enum class RenderGraphAccess : uint8_t
{
    Read,
    WriteColor,
    WriteDepth
};

struct RenderGraphState
{
    VkImageLayout         layout;
    VkPipelineStageFlags2 stage;
    VkAccessFlags2        access;
    bool                  isWrite;

    RenderGraphState(VkImageLayout imageLayout)
    {

        switch (imageLayout)
        {
            case VK_IMAGE_LAYOUT_UNDEFINED:
            case VK_IMAGE_LAYOUT_PRESENT_SRC_KHR:
            {
                layout  = imageLayout;
                stage   = VK_PIPELINE_STAGE_2_NONE;
                access  = VK_ACCESS_2_NONE;
                isWrite = false;
                break;
            }

            case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:
            {
                *this = RenderGraphState(RenderGraphAccess::WriteColor, VK_ATTACHMENT_LOAD_OP_LOAD);
                break;
            }

            case VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL:
            {
                *this = RenderGraphState(RenderGraphAccess::WriteDepth, VK_ATTACHMENT_LOAD_OP_LOAD);
                break;
            }

            case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:
            {
                *this = RenderGraphState(RenderGraphAccess::Read, VK_ATTACHMENT_LOAD_OP_LOAD);
                break;
            }

            default:
            {
                throw std::runtime_error(
                    std::format("Unhandled layout {}", static_cast<uint32_t>(imageLayout))
                );
            }
        }
    }

    RenderGraphState(RenderGraphAccess graphAccess, VkAttachmentLoadOp loadOp)
    {
        switch (graphAccess)
        {
            case RenderGraphAccess::Read:
            {
                layout  = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                stage   = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
                access  = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
                isWrite = false;
                break;
            }

            case RenderGraphAccess::WriteColor:
            {
                layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
                stage  = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
                access = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
                if (loadOp == VK_ATTACHMENT_LOAD_OP_LOAD)
                {
                    access |= VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT;
                }
                isWrite = true;
                break;
            }

            case RenderGraphAccess::WriteDepth:
            {
                layout  = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
                stage   = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT
                          | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
                access  = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT
                          | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
                isWrite = true;
                break;
            }

            default:
            {
                throw std::runtime_error(
                    std::format("Unhandled access {}", static_cast<uint8_t>(graphAccess))
                );
            }
        }
    }
};

struct RenderGraphBarrier
{
    RenderGraphHandle     resource;
    VkImageLayout         srcLayout;
    VkImageLayout         dstLayout;
    VkPipelineStageFlags2 srcStage;
    VkPipelineStageFlags2 dstStage;
    VkAccessFlags2        srcAccess;
    VkAccessFlags2        dstAccess;

    RenderGraphBarrier(RenderGraphHandle handle, RenderGraphState src, RenderGraphState dst)
    {
        resource  = handle;
        srcLayout = src.layout;
        dstLayout = dst.layout;
        srcStage  = src.stage == VK_PIPELINE_STAGE_2_NONE ? dst.stage : src.stage;
        dstStage  = dst.stage;
        srcAccess = src.isWrite ? src.access : VK_ACCESS_2_NONE;
        dstAccess = dst.access;
    }
};

struct RenderGraphDependency
{
    RenderGraphHandle  resource;
    RenderGraphAccess  access;
    VkAttachmentLoadOp loadOp;
};

class RenderGraph;

using RenderGraphExecuteFunc = std::function<void(VkCommandBuffer, const RenderGraph&)>;

struct RenderGraphPass
{
    std::string                        name;
    RenderGraphExecuteFunc             execute;
    std::vector<RenderGraphDependency> dependencies;
    std::vector<RenderGraphBarrier>    barriers;
    bool                               culled = false;
};

struct RenderGraphResource
{
    std::string        name;
    RenderGraphImage   image;
    VkImageAspectFlags aspect;
    VkImageLayout      srcLayout;
    VkImageLayout      dstLayout;
    bool               isOutput = false;

    bool                 isTransient = false;
    RenderGraphImageDesc desc {};
    VkImageUsageFlags    usage = 0;
    uint32_t             slot  = RG_INVALID_INDEX;
};

struct RenderGraphDebugHooks
{
    std::function<void(VkCommandBuffer, const char*)> begin;
    std::function<void(VkCommandBuffer)>              end;
};

class RenderGraphPassBuilder
{
  public:
    RenderGraphPassBuilder(RenderGraph& graph, uint32_t pass) : m_graph(graph), m_pass(pass)
    {
    }

    RenderGraphPassBuilder& Read(RenderGraphHandle handle);
    RenderGraphPassBuilder& Write(
        RenderGraphHandle  handle,
        VkAttachmentLoadOp loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        RenderGraphAccess  access = RenderGraphAccess::WriteColor
    );
    void Execute(RenderGraphExecuteFunc func);

    uint32_t Index() const
    {
        return m_pass;
    }

  private:
    RenderGraph& m_graph;
    uint32_t     m_pass;
};

class RenderGraph
{
    friend RenderGraphPassBuilder;

  public:
    explicit RenderGraph(RenderGraphPool* pool = nullptr) : m_pool(pool)
    {
    }

    RenderGraphHandle AddResource(
        std::string             name,
        const RenderGraphImage& image,
        VkImageAspectFlags      aspect,
        VkImageLayout           srcLayout,
        VkImageLayout           dstLayout = VK_IMAGE_LAYOUT_UNDEFINED
    );

    RenderGraphHandle       CreateImage(std::string name, const RenderGraphImageDesc& desc);
    const RenderGraphImage& GetImage(RenderGraphHandle handle) const;

    void                   MarkOutput(RenderGraphHandle resource);
    RenderGraphPassBuilder AddPass(std::string name);
    void                   Compile();
    void                   Execute(VkCommandBuffer commandBuffer) const;

    void SetDebugHooks(RenderGraphDebugHooks hooks)
    {
        m_debug = std::move(hooks);
    }

    bool IsCulled(uint32_t pass) const
    {
        return m_passes.at(pass).culled;
    }

    const std::vector<RenderGraphBarrier>& GetBarriers(uint32_t pass) const
    {
        return m_passes.at(pass).barriers;
    }

    const std::vector<RenderGraphBarrier>& GetFinalBarriers() const
    {
        return m_finalBarriers;
    }

  private:
    void Cull();

    uint32_t AllocateImages();

    void RecordBarriers(
        VkCommandBuffer                        commandBuffer,
        const std::vector<RenderGraphBarrier>& barriers
    ) const;

    void AddDependency(uint32_t pass, RenderGraphDependency dep);

    void CheckHandle(RenderGraphHandle handle) const;

    bool BeginRendering(VkCommandBuffer commandBuffer, const RenderGraphPass& pass) const;

    std::vector<RenderGraphPass>     m_passes;
    std::vector<RenderGraphResource> m_resources;
    std::vector<RenderGraphBarrier>  m_finalBarriers;
    bool                             m_compiled = false;
    RenderGraphDebugHooks            m_debug;
    RenderGraphPool*                 m_pool = nullptr;
};

}; // namespace yar
