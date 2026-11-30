#pragma once

#include <functional>

#include <vulkan/vulkan_core.h>

namespace yar
{
struct RenderGraphImage
{
    VkImage     image     = VK_NULL_HANDLE;
    VkImageView imageView = VK_NULL_HANDLE;
    uint32_t    width     = 0;
    uint32_t    height    = 0;
};

struct RenderGraphImageKey
{
    uint32_t          width  = 0;
    uint32_t          height = 0;
    VkFormat          format = VK_FORMAT_UNDEFINED;
    VkImageUsageFlags usage  = 0;

    bool operator==(const RenderGraphImageKey&) const = default;
};

struct RenderGraphPooledImage
{
    RenderGraphImage image;
    void*            allocation = nullptr;
};

constexpr VkImageAspectFlags ImageAspectFromFormat(VkFormat format)
{
    switch (format)
    {
        case VK_FORMAT_D16_UNORM:
        case VK_FORMAT_X8_D24_UNORM_PACK32:
        case VK_FORMAT_D32_SFLOAT:
            return VK_IMAGE_ASPECT_DEPTH_BIT;
        case VK_FORMAT_D16_UNORM_S8_UINT:
        case VK_FORMAT_D24_UNORM_S8_UINT:
        case VK_FORMAT_D32_SFLOAT_S8_UINT:
            return VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
        case VK_FORMAT_S8_UINT:
            return VK_IMAGE_ASPECT_STENCIL_BIT;
        default:
            return VK_IMAGE_ASPECT_COLOR_BIT;
    }
}

class RenderGraphPool
{
  public:
    using CreateImageFunc  = std::function<RenderGraphPooledImage(const RenderGraphImageKey&)>;
    using DestroyImageFunc = std::function<void(const RenderGraphPooledImage&)>;

    RenderGraphPool(
        CreateImageFunc  createImage,
        DestroyImageFunc destroyImage,
        uint32_t         framesInFlight
    );
    ~RenderGraphPool();

    RenderGraphPool(const RenderGraphPool&)            = delete;
    RenderGraphPool(RenderGraphPool&&)                 = delete;
    RenderGraphPool& operator=(const RenderGraphPool&) = delete;
    RenderGraphPool& operator=(RenderGraphPool&&)      = delete;

    void BeginFrame();

    RenderGraphImage GetImage(const RenderGraphImageKey& key, uint32_t instance);

    void Clear();

    size_t ImageCount() const
    {
        return m_images.size();
    }

  private:
    struct PooledImage
    {
        RenderGraphImageKey    key;
        uint32_t               instance;
        RenderGraphPooledImage pooled;
        uint64_t               lastUsedFrame;
    };

    CreateImageFunc  m_createImage;
    DestroyImageFunc m_destroyImage;

    uint32_t m_framesInFlight;
    uint64_t m_frame = 0;

    std::vector<PooledImage> m_images;
};
}; // namespace yar
