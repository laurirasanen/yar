#pragma once

#include <map>
#include <memory>

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>
#include <imgui_impl_vulkan.h>
#include <vulkan/vulkan_core.h>

#include "../public/ecs/sky.h"
#include "../public/geometry.h"
#include "../public/log.h"
#include "../public/renderer/data_types.h"
#include "../public/renderer/irenderer.h"
#include "../window/window.h"
#include "buffer.h"
#include "common.h"
#include "descriptor_set.h"
#include "device.h"
#include "instance.h"
#include "node.h"
#include "pipeline.h"

namespace yar
{
class Renderer : public IRenderer
{
  public:
    Renderer(std::shared_ptr<SDLWindow> window);
    ~Renderer();

    Renderer(const Renderer&)            = delete;
    Renderer(Renderer&&)                 = delete;
    Renderer& operator=(const Renderer&) = delete;
    Renderer& operator=(Renderer&&)      = delete;

    void SetWindow(std::shared_ptr<SDLWindow> window);

    void ResetViewport()
    {
        m_device.ResetViewport();
    }

    void SetViewport(Rect rect)
    {
        m_device.SetViewport(rect);
    }

    void Resize() override;

    float GetAspect() override;

    void Setup() override;

    void Begin() override;

    void BeginUI() override
    {
        m_instance.BeginDebugLabel(m_device.GetCommandBuffer(), "UI", {0.5f, 1.0f, 0.5f, 0.8f});
        m_device.BeginUI();
    }

    void EndUI() override
    {
        m_device.EndUI();
        m_instance.EndDebugLabel(m_device.GetCommandBuffer());
    }

    void PostProcess() override;

    void Submit() override;

    void Present() override;

    void UpdateUniforms() override;

    void WaitForIdle() override;

    uint32_t GetMsaaSamples() override
    {
        return m_device.GetMsaaSamples();
    }

    void* GetCommandBuffer()
    {
        return GetVkCommandBuffer();
    };

    void GetImGuiInfo(VulkanImGuiCreationInfo& info);

    VkCommandBuffer GetVkCommandBuffer() const
    {
        return m_device.GetCommandBuffer();
    }

    VkCommandBuffer GetTemporaryCommandBuffer()
    {
        return m_device.GetTemporaryCommandBuffer();
    }

    void SubmitTemporaryCommandBuffer(VkCommandBuffer commandBuffer)
    {
        m_device.SubmitTemporaryCommandBuffer(commandBuffer);
    }

    std::shared_ptr<IBuffer> CreateBuffer(
        BufferType bufferType,
        void*      data,
        uint32_t   elementSize,
        uint32_t   elementCount
    ) override
    {
        auto vkBuffer = std::make_shared<Buffer>(
            m_device.GetVkDevice(),
            bufferType,
            SecretThirdOption,
            elementSize,
            elementCount
        );
        std::memcpy(vkBuffer->GetAllocationInfo().pMappedData, data, elementSize * elementCount);
        return vkBuffer;
    }

    void BindPipeline(const VkPipeline pipeline, const VkPipelineLayout layout) override
    {
        auto commandBuffer = m_device.GetCommandBuffer();
        auto currentFrame  = m_device.GetCurrentFrame();

        vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        vkCmdPushConstants(
            commandBuffer,
            layout,
            VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
            0,
            sizeof(VkDeviceAddress),
            m_shaderGlobalBuffers[currentFrame]->GetDeviceAddress()
        );
    }

    std::shared_ptr<Buffer> GetShaderGlobalBuffer()
    {
        auto currentFrame = m_device.GetCurrentFrame();
        return m_shaderGlobalBuffers[currentFrame];
    }

    void UpdateDescriptor(const std::vector<std::shared_ptr<Node>>& nodes)
    {
        const auto currentFrame = m_device.GetCurrentFrame();
        m_descriptorSet->Update(currentFrame, nodes);
    }

    void BindDescriptor(const VkPipelineLayout layout) override
    {
        const auto currentFrame  = m_device.GetCurrentFrame();
        auto       commandBuffer = GetVkCommandBuffer();

        m_descriptorSet->Bind(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, currentFrame);
    }

    void DrawWithBuffers(
        const std::shared_ptr<IBuffer> indexBuffer,
        uint32_t                       firstInstance = 0,
        uint32_t                       instanceCount = 1
    ) override
    {
        auto index = static_pointer_cast<Buffer>(indexBuffer);

        auto commandBuffer = GetCommandBuffer();
        if (commandBuffer != nullptr)
        {
            index->Bind(commandBuffer);
            index->Draw(commandBuffer, firstInstance, instanceCount);

            m_frameBuffers.push_back(index);
        }
    }

    void Draw(uint32_t vertexCount, uint32_t firstInstance = 0, uint32_t instanceCount = 1)
    {
        auto commandBuffer = GetCommandBuffer();
        if (commandBuffer != nullptr)
        {
            auto vkCommandBuffer = static_cast<VkCommandBuffer>(commandBuffer);
            vkCmdDraw(vkCommandBuffer, vertexCount, instanceCount, 0, firstInstance);
        }
    }

    void DrawIndexed(uint32_t indexCount, uint32_t firstInstance = 0, uint32_t instanceCount = 1)
    {
        auto commandBuffer = GetCommandBuffer();
        if (commandBuffer != nullptr)
        {
            auto vkCommandBuffer = static_cast<VkCommandBuffer>(commandBuffer);
            vkCmdDrawIndexed(vkCommandBuffer, indexCount, instanceCount, 0, 0, firstInstance);
        }
    }

    VulkanDevice& GetDevice()
    {
        return m_device;
    }

    void SetSky(const SkyComponent* sky) override
    {
        m_descriptorSet->SetSky(sky);

        auto mips = sky->GetSpecular()->GetMips();

        for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++)
        {
            m_shaderGlobalData[i]->SetIBLMips(static_cast<float>(mips));
        }
    }

    void SetExposure(float exposure) override
    {
        LOG_INFO("Set exposure to {}", exposure);
        for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++)
        {
            m_shaderGlobalData[i]->SetExposure(exposure);
        }
    }

    float GetExposure() override
    {
        return m_shaderGlobalData[0]->GetExposure();
    }

    void SetContrast(float contrast) override
    {
        LOG_INFO("Set contrast to {}", contrast);
        for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++)
        {
            m_shaderGlobalData[i]->SetContrast(contrast);
        }
    }

    float GetContrast() override
    {
        return m_shaderGlobalData[0]->GetContrast();
    }

    void SetIBLStrength(float strength) override
    {
        LOG_INFO("Set IBL strength to {}", strength);
        for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++)
        {
            m_shaderGlobalData[i]->SetIBLStrength(strength);
        }
    }

    float GetIBLStrength() override
    {
        return m_shaderGlobalData[0]->GetIBLStrength();
    }

    void BeginDebugLabel(const char* name, glm::vec4 color)
    {
        BeginDebugLabel(m_device.GetCommandBuffer(), name, color);
    }

    void BeginDebugLabel(VkCommandBuffer commandBuffer, const char* name, glm::vec4 color)
    {
        m_instance.BeginDebugLabel(commandBuffer, name, color);
    }

    void EndDebugLabel()
    {
        EndDebugLabel(m_device.GetCommandBuffer());
    }

    void EndDebugLabel(VkCommandBuffer commandBuffer)
    {
        m_instance.EndDebugLabel(commandBuffer);
    }

    void SetDebugName(VkObjectType objectType, uint64_t objectHandle, const char* name)
    {
        m_instance.SetDebugName(m_device.GetVkDevice(), objectType, objectHandle, name);
    }

    const char* GetPresentMode() override
    {
        return PresentModeName(m_device.GetPresentMode());
    }

    uint32_t GetSwapchainImageCount() override
    {
        return m_device.GetSwapchainImageCount();
    }

    std::shared_ptr<VulkanPipeline> GetPipeline(const std::shared_ptr<Material> mat)
    {
        if (!mat)
        {
            return nullptr;
        }

        const auto shader = mat->GetShader();
        if (!shader.IsValid())
        {
            return nullptr;
        }

        const auto& id   = shader->GetId();
        auto&       pipe = m_pipelines[id];
        if (pipe == nullptr)
        {
            pipe = std::make_shared<VulkanPipeline>(
                m_device.GetVkDevice(),
                shader,
                m_descriptorSet->GetLayouts(),
                m_device.GetColorFormat(),
                m_device.GetDepthFormat(),
                mat->CullingEnabled(),
                mat->DepthEnabled(),
                m_device.GetMsaaSamples()
            );
        }
        return pipe;
    }

    std::shared_ptr<VulkanComputePipeline> GetComputePipeline(
        const ResourceHandle<Shader>& shader,
        uint32_t                      pushConstantSize
    )
    {
        if (!shader.IsValid() || !shader->HasEntry(SHADER_ENTRY_COMPUTE))
        {
            return nullptr;
        }

        auto& pipe = m_computePipelines[shader->GetId()];
        if (pipe == nullptr)
        {
            pipe = std::make_shared<VulkanComputePipeline>(
                m_device.GetVkDevice(),
                shader,
                pushConstantSize
            );
        }
        return pipe;
    }

    void ReloadShaders() override
    {
        vkDeviceWaitIdle(m_device.GetVkDevice());
        m_pipelines.clear();
        m_device.ResetPipelines();
    }

    template<typename T>
    void PushDrawData(const VkPipelineLayout layout, const T& data)
    {
        vkCmdPushConstants(
            m_device.GetCommandBuffer(),
            layout,
            VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
            sizeof(VkDeviceAddress),
            sizeof(T),
            &data
        );
    }

  private:
    VulkanInstance m_instance;
    VulkanDevice   m_device;

    std::shared_ptr<DescriptorSet> m_descriptorSet;

    std::vector<std::shared_ptr<Buffer>>           m_shaderGlobalBuffers;
    std::vector<std::shared_ptr<ShaderGlobalData>> m_shaderGlobalData;

    std::map<std::string, std::shared_ptr<VulkanPipeline>>        m_pipelines;
    std::map<std::string, std::shared_ptr<VulkanComputePipeline>> m_computePipelines;

    // Hold so we don't call Buffer destructor
    // while still in use by command buffer.
    std::vector<std::shared_ptr<Buffer>> m_frameBuffers;
};
} // namespace yar
