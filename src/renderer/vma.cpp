#define VMA_IMPLEMENTATION
#define VMA_VULKAN_VERSION 1004000

#include "../public/log.h"

// This will spam a lot
/*
#define VMA_DEBUG_LOG_FORMAT(format, ...)                                      \
    {                                                                          \
        const int         sz = std::snprintf(nullptr, 0, format, __VA_ARGS__); \
        std::vector<char> buf(sz + 1);                                         \
        std::sprintf(buf.data(), format, __VA_ARGS__);                         \
        LOG_DEBUG(buf.data());                                                 \
    }
*/

#if !NDEBUG
#define VMA_LEAK_LOG_FORMAT(format, ...)                                \
    {                                                                   \
        const int sz = std::snprintf(nullptr, 0, format, __VA_ARGS__);  \
        if (sz >= 0)                                                    \
        {                                                               \
            std::vector<char> buf(static_cast<size_t>(sz) + 1);         \
            std::snprintf(buf.data(), buf.size(), format, __VA_ARGS__); \
            LOG_ERROR("{}", buf.data());                                \
        }                                                               \
    }
#endif

#include <vk_mem_alloc.h>

#include "common.h"
#include "vma.h"

namespace yar
{
VmaAllocator g_vma;

void CreateVulkanAllocator(VkInstance instance, VkPhysicalDevice physicalDevice, VkDevice device)
{
    VmaAllocatorCreateInfo createInfo {};
    createInfo.flags            = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT;
    createInfo.instance         = instance;
    createInfo.physicalDevice   = physicalDevice;
    createInfo.device           = device;
    createInfo.vulkanApiVersion = VK_API_VERSION_1_4;
    VK_CHECK(vmaCreateAllocator(&createInfo, &g_vma), "Failed to crate vulkan allocator");
}

void DestroyVulkanAllocator()
{
    vmaDestroyAllocator(g_vma);
}

VmaTotalStatistics GetVulkanAllocatorTotalStatistics()
{
    VmaTotalStatistics stats {};
    vmaCalculateStatistics(g_vma, &stats);
    return stats;
}
} // namespace yar
