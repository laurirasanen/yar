#include "render_graph_pool.h"

#include <stdexcept>

namespace yar
{
RenderGraphPool::RenderGraphPool(
    CreateImageFunc  createImage,
    DestroyImageFunc destroyImage,
    uint32_t         framesInFlight
) :
    m_createImage(std::move(createImage)),
    m_destroyImage(std::move(destroyImage)),
    m_framesInFlight(framesInFlight)
{
    if (!m_createImage || !m_destroyImage)
    {
        throw std::invalid_argument("RenderGraphPool needs create/destroy image funcs");
    }
    if (m_framesInFlight == 0)
    {
        throw std::invalid_argument("RenderGraphPool needs frames in flight > 0");
    }
}

RenderGraphPool::~RenderGraphPool()
{
    Clear();
}

void RenderGraphPool::BeginFrame()
{
    m_frame++;

    std::erase_if(m_images, [this](const PooledImage& image) {
        if (image.lastUsedFrame + m_framesInFlight >= m_frame)
        {
            return false;
        }
        m_destroyImage(image.pooled);
        return true;
    });
}

RenderGraphImage RenderGraphPool::GetImage(const RenderGraphImageKey& key, uint32_t instance)
{
    for (auto& image : m_images)
    {
        if (image.key == key && image.instance == instance)
        {
            image.lastUsedFrame = m_frame;
            return image.pooled.image;
        }
    }

    const auto pooled = m_createImage(key);
    m_images.push_back({key, instance, pooled, m_frame});
    return pooled.image;
}

void RenderGraphPool::Clear()
{
    for (const auto& image : m_images)
    {
        m_destroyImage(image.pooled);
    }
    m_images.clear();
}
}; // namespace yar
