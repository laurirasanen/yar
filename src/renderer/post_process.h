#pragma once

#include "common.h"
#include "pipeline.h"

#include <memory>
#include <vulkan/vulkan_core.h>

namespace yar
{
class PostProcessPass
{
  public:
    PostProcessPass() = delete;

    virtual ~PostProcessPass();

    PostProcessPass(const PostProcessPass&)            = delete;
    PostProcessPass(PostProcessPass&&)                 = delete;
    PostProcessPass& operator=(const PostProcessPass&) = delete;
    PostProcessPass& operator=(PostProcessPass&&)      = delete;

    PostProcessPass(
        const char*      name,
        const char*      shader,
        uint32_t         numTextures,
        VkDevice         device,
        VkDescriptorPool descriptorPool,
        VkFormat         outputColorFormat,
        VkFormat         outputDepthFormat
    );

    virtual void SetInputs(std::vector<RenderAttachment> inputs, uint32_t frameIndex);

    virtual void Draw(VkCommandBuffer commandBuffer, uint32_t frameIndex);

  protected:
    const char* m_name;

    VkDevice m_vkDevice;

    std::shared_ptr<VulkanPipeline> m_pipeline;
    VkDescriptorSetLayout           m_descriptorSetLayout;
    std::vector<VkDescriptorSet>    m_descriptorSets;

    VkFormat m_outputColorformat;
    VkFormat m_outputDepthformat;
};

class DownsamplePass : public PostProcessPass
{
  public:
    DownsamplePass(
        VkDevice         device,
        VkDescriptorPool descriptorPool,
        VkFormat         outputColorFormat,
        VkFormat         outputDepthFormat
    ) :
        PostProcessPass(
            "Downsample",
            "downsample.slang",
            1,
            device,
            descriptorPool,
            outputColorFormat,
            outputDepthFormat
        )
    {
    }

    ~DownsamplePass()
    {
    }
};

class UpsamplePass : public PostProcessPass
{
  public:
    UpsamplePass(
        VkDevice         device,
        VkDescriptorPool descriptorPool,
        VkFormat         outputColorFormat,
        VkFormat         outputDepthFormat
    ) :
        PostProcessPass(
            "Upsample",
            "upsample.slang",
            2,
            device,
            descriptorPool,
            outputColorFormat,
            outputDepthFormat
        )
    {
    }

    ~UpsamplePass()
    {
    }
};

class TonemapPass : public PostProcessPass
{
  public:
    TonemapPass(
        VkDevice         device,
        VkDescriptorPool descriptorPool,
        VkFormat         outputColorFormat,
        VkFormat         outputDepthFormat
    ) :
        PostProcessPass(
            "Tonemap",
            "tonemap.slang",
            2,
            device,
            descriptorPool,
            outputColorFormat,
            outputDepthFormat
        )
    {
    }

    ~TonemapPass()
    {
    }
};
}; // namespace yar
