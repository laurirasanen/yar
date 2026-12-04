#pragma once

#include "vulkan/vulkan_core.h"

#include "../public/ecs/grass_lod.h"
#include "../public/log.h"
#include "../public/resource/shader.h"
#include "../public/shader/compiler.h"
#include "../public/window/iwindow.h"
#include "common.h"

namespace yar
{
class VulkanPipeline
{
  public:
    VulkanPipeline() = delete;

    VulkanPipeline(
        const VkDevice                            device,
        const ResourceHandle<Shader>&             shader,
        const std::vector<VkDescriptorSetLayout>& descriptorLayouts,
        VkFormat                                  colorFormat,
        VkFormat                                  depthFormat,
        bool                                      enableCulling = true,
        bool                                      enableDepth   = true,
        VkSampleCountFlagBits                     samples       = VK_SAMPLE_COUNT_1_BIT
    ) :
        m_device(device),
        m_shader(shader)
    {
        LOG_DEBUG("Creating VulkanPipeline");

        int width;
        int height;
        g_window->GetFramebufferSize(&width, &height);

        const std::vector dynamicStates = {
            VK_DYNAMIC_STATE_VIEWPORT,
            VK_DYNAMIC_STATE_SCISSOR,
        };

        VkPipelineDynamicStateCreateInfo dynamicState {};
        dynamicState.sType             = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
        dynamicState.dynamicStateCount = static_cast<uint32_t>(dynamicStates.size());
        dynamicState.pDynamicStates    = dynamicStates.data();

        VkPipelineInputAssemblyStateCreateInfo inputAssemblyState {};
        inputAssemblyState.sType    = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        inputAssemblyState.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        inputAssemblyState.primitiveRestartEnable = VK_FALSE;

        VkViewport viewport {};
        viewport.x        = 0.0f;
        viewport.y        = 0.0f;
        viewport.width    = static_cast<float>(width);
        viewport.height   = static_cast<float>(height);
        viewport.minDepth = 0.0f;
        viewport.maxDepth = 1.0f;

        VkRect2D scissor {};
        scissor.extent = VkExtent2D {
            .width  = static_cast<uint32_t>(width),
            .height = static_cast<uint32_t>(height)
        };
        scissor.offset = {0, 0};

        VkPipelineViewportStateCreateInfo viewportState {};
        viewportState.sType         = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        viewportState.viewportCount = 1;
        viewportState.pViewports    = &viewport;
        viewportState.scissorCount  = 1;
        viewportState.pScissors     = &scissor;

        VkPipelineRasterizationStateCreateInfo rasterizationState {};
        rasterizationState.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        rasterizationState.depthClampEnable        = VK_FALSE;
        rasterizationState.rasterizerDiscardEnable = VK_FALSE;
        rasterizationState.polygonMode             = VK_POLYGON_MODE_FILL;
        rasterizationState.lineWidth               = 1.0f;
        rasterizationState.cullMode  = enableCulling ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE;
        rasterizationState.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        rasterizationState.depthBiasEnable = VK_FALSE;

        VkPipelineMultisampleStateCreateInfo multisampleState {};
        multisampleState.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        multisampleState.sampleShadingEnable  = VK_FALSE;
        multisampleState.rasterizationSamples = samples;

        VkPipelineColorBlendAttachmentState colorBlendAttachment {};
        colorBlendAttachment.blendEnable    = VK_TRUE;
        colorBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT
                                              | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        colorBlendAttachment.colorBlendOp        = VK_BLEND_OP_ADD;
        colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
        colorBlendAttachment.alphaBlendOp        = VK_BLEND_OP_ADD;

        VkPipelineColorBlendStateCreateInfo colorBlendState {};
        colorBlendState.sType           = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        colorBlendState.logicOpEnable   = VK_FALSE;
        colorBlendState.attachmentCount = 1;
        colorBlendState.pAttachments    = &colorBlendAttachment;

        VkPushConstantRange pushConstantRange {
            .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
            .offset     = 0,
            .size       = sizeof(VkDeviceAddress) + sizeof(GrassDrawData)
        };

        VkPipelineLayoutCreateInfo pipelineLayoutInfo {};
        pipelineLayoutInfo.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pipelineLayoutInfo.setLayoutCount         = static_cast<uint32_t>(descriptorLayouts.size());
        pipelineLayoutInfo.pSetLayouts            = descriptorLayouts.data();
        pipelineLayoutInfo.pushConstantRangeCount = 1;
        pipelineLayoutInfo.pPushConstantRanges    = &pushConstantRange;

        VK_CHECK(
            vkCreatePipelineLayout(m_device, &pipelineLayoutInfo, nullptr, &m_vkPipelineLayout),
            "Failed to create pipeline layout"
        );

        VkPipelineDepthStencilStateCreateInfo depthStencilState {};
        depthStencilState.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        depthStencilState.depthTestEnable       = enableDepth ? VK_TRUE : VK_FALSE;
        depthStencilState.depthWriteEnable      = enableDepth ? VK_TRUE : VK_FALSE;
        depthStencilState.depthCompareOp        = VK_COMPARE_OP_LESS;
        depthStencilState.depthBoundsTestEnable = VK_FALSE;
        depthStencilState.minDepthBounds        = 0.0f;
        depthStencilState.maxDepthBounds        = 1.0f;
        depthStencilState.stencilTestEnable     = VK_FALSE;
        depthStencilState.front                 = {};
        depthStencilState.back                  = {};

        VkPipelineRenderingCreateInfo pipelineCreateInfo {};
        pipelineCreateInfo.sType                = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
        pipelineCreateInfo.pNext                = VK_NULL_HANDLE;
        pipelineCreateInfo.colorAttachmentCount = 1;
        pipelineCreateInfo.pColorAttachmentFormats = &colorFormat;
        pipelineCreateInfo.depthAttachmentFormat   = depthFormat;
        pipelineCreateInfo.stencilAttachmentFormat = VK_FORMAT_UNDEFINED;

        std::vector<VkPipelineShaderStageCreateInfo> shaderStages = {};
        if (m_shader->HasEntry(SHADER_ENTRY_VERTEX))
        {
            shaderStages.push_back(m_shader->GetStageInfo(SHADER_ENTRY_VERTEX));
        }
        if (m_shader->HasEntry(SHADER_ENTRY_PIXEL))
        {
            shaderStages.push_back(m_shader->GetStageInfo(SHADER_ENTRY_PIXEL));
        }

        VkPipelineVertexInputStateCreateInfo vertexInputState {};
        vertexInputState.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

        VkGraphicsPipelineCreateInfo graphicsCreateInfo {};
        graphicsCreateInfo.sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        graphicsCreateInfo.pNext               = &pipelineCreateInfo;
        graphicsCreateInfo.renderPass          = VK_NULL_HANDLE;
        graphicsCreateInfo.pVertexInputState   = &vertexInputState;
        graphicsCreateInfo.pInputAssemblyState = &inputAssemblyState;
        graphicsCreateInfo.pViewportState      = &viewportState;
        graphicsCreateInfo.pRasterizationState = &rasterizationState;
        graphicsCreateInfo.pMultisampleState   = &multisampleState;
        graphicsCreateInfo.pDepthStencilState  = &depthStencilState;
        graphicsCreateInfo.pColorBlendState    = &colorBlendState;
        graphicsCreateInfo.pDynamicState       = &dynamicState;
        graphicsCreateInfo.stageCount          = static_cast<uint32_t>(shaderStages.size());
        graphicsCreateInfo.pStages             = shaderStages.data();
        graphicsCreateInfo.layout              = m_vkPipelineLayout;

        VK_CHECK(
            vkCreateGraphicsPipelines(
                m_device,
                VK_NULL_HANDLE,
                1,
                &graphicsCreateInfo,
                nullptr,
                &m_vkPipeline
            ),
            "Failed to create graphics pipeline"
        );
    }

    ~VulkanPipeline()
    {
        LOG_DEBUG("Destroying VulkanPipeline");

        vkDestroyPipeline(m_device, m_vkPipeline, nullptr);
        vkDestroyPipelineLayout(m_device, m_vkPipelineLayout, nullptr);
    }

    VulkanPipeline(const VulkanPipeline&)            = delete;
    VulkanPipeline(VulkanPipeline&&)                 = default;
    VulkanPipeline& operator=(const VulkanPipeline&) = delete;
    VulkanPipeline& operator=(VulkanPipeline&&)      = delete;

    void Bind(VkCommandBuffer commandBuffer, VkPipelineBindPoint bindPoint);

    void BindDescriptor(
        VkCommandBuffer     commandBuffer,
        VkPipelineBindPoint bindPoint,
        uint32_t            frameIndex,
        uint32_t            objectIndex
    );

    VkPipelineLayout GetVkPipelineLayout() const
    {
        return m_vkPipelineLayout;
    }

    VkPipeline GetVkPipeline() const
    {
        return m_vkPipeline;
    }

  private:
    VkDevice m_device;

    ResourceHandle<Shader> m_shader;

    VkPipelineLayout m_vkPipelineLayout;
    VkPipeline       m_vkPipeline;
};

class VulkanComputePipeline
{
  public:
    VulkanComputePipeline(
        const VkDevice                device,
        const ResourceHandle<Shader>& shader,
        uint32_t                      pushConstantSize
    ) :
        m_device(device),
        m_shader(shader)
    {
        LOG_DEBUG("Creating VulkanComputePipeline");

        VkPushConstantRange pushConstantRange {
            .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
            .offset     = 0,
            .size       = pushConstantSize,
        };

        VkPipelineLayoutCreateInfo pipelineLayoutInfo {};
        pipelineLayoutInfo.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pipelineLayoutInfo.pushConstantRangeCount = 1;
        pipelineLayoutInfo.pPushConstantRanges    = &pushConstantRange;

        VK_CHECK(
            vkCreatePipelineLayout(m_device, &pipelineLayoutInfo, nullptr, &m_vkPipelineLayout),
            "Failed to create pipeline layout"
        );

        VkComputePipelineCreateInfo info {};
        info.sType  = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
        info.stage  = m_shader->GetStageInfo(SHADER_ENTRY_COMPUTE);
        info.layout = m_vkPipelineLayout;

        VK_CHECK(
            vkCreateComputePipelines(m_device, VK_NULL_HANDLE, 1, &info, nullptr, &m_vkPipeline),
            "Failed to create compute pipeline"
        );
    }

    ~VulkanComputePipeline()
    {
        LOG_DEBUG("Destroying VulkanComputePipeline");

        vkDestroyPipeline(m_device, m_vkPipeline, nullptr);
        vkDestroyPipelineLayout(m_device, m_vkPipelineLayout, nullptr);
    }

    VulkanComputePipeline(const VulkanComputePipeline&)            = delete;
    VulkanComputePipeline(VulkanComputePipeline&&)                 = default;
    VulkanComputePipeline& operator=(const VulkanComputePipeline&) = delete;
    VulkanComputePipeline& operator=(VulkanComputePipeline&&)      = delete;

    VkPipelineLayout GetVkPipelineLayout() const
    {
        return m_vkPipelineLayout;
    }

    VkPipeline GetVkPipeline() const
    {
        return m_vkPipeline;
    }

  private:
    VkDevice m_device;

    ResourceHandle<Shader> m_shader;

    VkPipelineLayout m_vkPipelineLayout;
    VkPipeline       m_vkPipeline;
};
} // namespace yar
