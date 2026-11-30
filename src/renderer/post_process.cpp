#include "post_process.h"
#include "common.h"
#include "device.h"
#include "renderer.h"

#include <vulkan/vulkan_core.h>

namespace yar
{
PostProcessPass::~PostProcessPass()
{
    vkDestroyDescriptorSetLayout(m_vkDevice, m_descriptorSetLayout, nullptr);
};

PostProcessPass::PostProcessPass(
    const char*      name,
    const char*      shaderName,
    uint32_t         numTextures,
    VkDevice         device,
    VkDescriptorPool descriptorPool,
    VkFormat         outputColorFormat,
    VkFormat         outputDepthFormat
) :
    m_name(name),
    m_vkDevice(device),
    m_outputColorformat(outputColorFormat),
    m_outputDepthformat(outputDepthFormat)
{
    std::vector<VkDescriptorSetLayoutBinding> texBindings = {};
    texBindings.resize(numTextures);

    for (uint32_t i = 0; i < numTextures; i++)
    {
        texBindings[i].binding            = i;
        texBindings[i].descriptorCount    = 1;
        texBindings[i].descriptorType     = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        texBindings[i].stageFlags         = VK_SHADER_STAGE_FRAGMENT_BIT;
        texBindings[i].pImmutableSamplers = nullptr;
    }

    VkDescriptorSetLayoutCreateInfo layoutInfo = {};
    layoutInfo.sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = static_cast<uint32_t>(texBindings.size());
    layoutInfo.pBindings    = texBindings.data();

    m_descriptorSets.resize(MAX_FRAMES_IN_FLIGHT);

    VK_CHECK(
        vkCreateDescriptorSetLayout(m_vkDevice, &layoutInfo, nullptr, &m_descriptorSetLayout),
        "Failed to create descriptor set layout"
    );

    for (uint32_t i = 0; i < m_descriptorSets.size(); i++)
    {
        VkDescriptorSetAllocateInfo allocInfo {};
        allocInfo.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        allocInfo.descriptorPool     = descriptorPool;
        allocInfo.descriptorSetCount = 1;
        allocInfo.pSetLayouts        = &m_descriptorSetLayout;

        VK_CHECK(
            vkAllocateDescriptorSets(m_vkDevice, &allocInfo, &m_descriptorSets[i]),
            "Failed to allocate descriptor set"
        );
    }

    const std::vector<VkDescriptorSetLayout> layouts = {m_descriptorSetLayout};

    auto shader = g_resources->Load<Shader>(shaderName);
    if (!shader.IsValid())
    {
        m_pipeline = nullptr;
        LOG_ERROR("Post-process pass {} has no valid shader", name);
        return;
    }

    m_pipeline = std::make_shared<VulkanPipeline>(
        m_vkDevice,
        shader,
        layouts,
        outputColorFormat,
        outputDepthFormat,
        false,
        false
    );
}

void PostProcessPass::SetInputs(std::vector<RenderAttachment> inputs, uint32_t frameIndex)
{
    const auto  renderer = static_pointer_cast<Renderer>(g_renderer);
    const auto& device   = renderer->GetDevice();

    std::vector<VkDescriptorImageInfo> imageInfos = {};
    std::vector<VkWriteDescriptorSet>  writes     = {};
    imageInfos.resize(inputs.size());
    writes.resize(inputs.size());

    for (uint32_t i = 0; i < inputs.size(); i++)
    {
        imageInfos[i].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        imageInfos[i].imageView   = inputs[i].ImageView;
        imageInfos[i].sampler     = inputs[i].Sampler;

        writes[i].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[i].dstSet          = m_descriptorSets[frameIndex];
        writes[i].dstBinding      = i;
        writes[i].dstArrayElement = 0;
        writes[i].descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        writes[i].descriptorCount = 1;
        writes[i].pImageInfo      = &imageInfos[i];
    }

    vkUpdateDescriptorSets(
        device.GetVkDevice(),
        static_cast<uint32_t>(writes.size()),
        writes.data(),
        0,
        nullptr
    );
}

void PostProcessPass::Draw(VkCommandBuffer commandBuffer, uint32_t frameIndex)
{
    if (m_pipeline == nullptr)
    {
        return;
    }

    const auto renderer = static_pointer_cast<Renderer>(g_renderer);

    vkCmdBindDescriptorSets(
        commandBuffer,
        VK_PIPELINE_BIND_POINT_GRAPHICS,
        m_pipeline->GetVkPipelineLayout(),
        0,
        1,
        &m_descriptorSets[frameIndex],
        0,
        nullptr
    );
    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipeline->GetVkPipeline());
    vkCmdPushConstants(
        commandBuffer,
        m_pipeline->GetVkPipelineLayout(),
        VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
        0,
        sizeof(VkDeviceAddress),
        renderer->GetShaderGlobalBuffer()->GetDeviceAddress()
    );
    vkCmdDraw(commandBuffer, 3, 1, 0, 0);
}
}; // namespace yar
