#include <cstdint>
#include <gtest/gtest.h>

#include "renderer/render_graph.h"

using namespace yar;

namespace
{
constexpr RenderGraphImageDesc Desc {64, 32, VK_FORMAT_R16G16B16A16_SFLOAT};
constexpr RenderGraphImageKey
    Key {64, 32, VK_FORMAT_R16G16B16A16_SFLOAT, VK_IMAGE_USAGE_SAMPLED_BIT};

RenderGraphHandle Color(
    RenderGraph&  rg,
    const char*   name,
    VkImageLayout srcLayout,
    VkImageLayout dstLayout = VK_IMAGE_LAYOUT_UNDEFINED
)
{
    return rg.AddResource(name, {}, VK_IMAGE_ASPECT_COLOR_BIT, srcLayout, dstLayout);
}

struct FakePool
{
    std::vector<RenderGraphImageKey> created;
    std::vector<VkImage>             destroyed;
    RenderGraphPool                  pool;

    explicit FakePool(uint32_t framesInFlight = 2) :
        pool(
            [this](const RenderGraphImageKey& key) {
                created.push_back(key);
                RenderGraphPooledImage pooled {};
                pooled.image.image =
                    reinterpret_cast<VkImage>(static_cast<uintptr_t>(created.size()));
                pooled.image.width  = key.width;
                pooled.image.height = key.height;
                return pooled;
            },
            [this](const RenderGraphPooledImage& pooled) {
                destroyed.push_back(pooled.image.image);
            },
            framesInFlight
        )
    {
    }
};
}; // namespace

TEST(render_graph_pool, get_image_before_compile_throws)
{
    FakePool    fake;
    RenderGraph rg(&fake.pool);
    const auto  image = rg.CreateImage("image", Desc);
    EXPECT_THROW(rg.GetImage(image), std::runtime_error);
}

TEST(render_graph_pool, invalid_desc_throws)
{
    RenderGraph rg;
    EXPECT_THROW(rg.CreateImage("w", {0, 32, VK_FORMAT_R8G8B8A8_UNORM}), std::runtime_error);
    EXPECT_THROW(rg.CreateImage("h", {64, 0, VK_FORMAT_R8G8B8A8_UNORM}), std::runtime_error);
    EXPECT_THROW(rg.CreateImage("f", {64, 32, VK_FORMAT_UNDEFINED}), std::runtime_error);
}

TEST(render_graph_pool, transient_without_pool_throws_on_compile)
{
    RenderGraph rg;
    const auto  image = rg.CreateImage("image", Desc);
    rg.MarkOutput(image);
    rg.AddPass("a").Write(image);
    EXPECT_THROW(rg.Compile(), std::runtime_error);
}

TEST(render_graph_pool, rejects_invalid_arguments)
{
    auto create  = [](const RenderGraphImageKey&) { return RenderGraphPooledImage {}; };
    auto destroy = [](const RenderGraphPooledImage&) {};
    EXPECT_THROW(RenderGraphPool(create, destroy, 0), std::invalid_argument);
    EXPECT_THROW(RenderGraphPool(nullptr, destroy, 1), std::invalid_argument);
}

TEST(render_graph_pool, transient_creates_pooled_image)
{
    FakePool    fake;
    RenderGraph rg(&fake.pool);
    const auto  image  = rg.CreateImage("image", Desc);
    const auto  output = Color(rg, "output", VK_IMAGE_LAYOUT_UNDEFINED);
    rg.MarkOutput(output);

    rg.AddPass("a").Write(image);
    rg.AddPass("b").Read(image).Write(output);
    rg.Compile();

    ASSERT_EQ(fake.created.size(), 1u);
    EXPECT_EQ(fake.created[0].width, 64u);
    EXPECT_EQ(fake.created[0].height, 32u);
    EXPECT_EQ(
        fake.created[0].usage,
        VkImageUsageFlags {VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT}
    );
    EXPECT_NE(rg.GetImage(image).image, VK_NULL_HANDLE);
}

TEST(render_graph_pool, culled_transient_is_not_created)
{
    FakePool    fake;
    RenderGraph rg(&fake.pool);
    const auto  unused = rg.CreateImage("unused", Desc);
    const auto  output = Color(rg, "output", VK_IMAGE_LAYOUT_UNDEFINED);
    rg.MarkOutput(output);

    rg.AddPass("dead").Write(unused);
    rg.AddPass("alive").Write(output);
    rg.Compile();

    EXPECT_TRUE(fake.created.empty());
    EXPECT_THROW(rg.GetImage(unused), std::runtime_error);
}

TEST(render_graph_pool, reuses_image_after_lifetime_ends)
{
    FakePool    fake;
    RenderGraph rg(&fake.pool);
    const auto  a      = rg.CreateImage("a", Desc);
    const auto  b      = rg.CreateImage("b", Desc);
    const auto  c      = rg.CreateImage("c", Desc);
    const auto  output = Color(rg, "output", VK_IMAGE_LAYOUT_UNDEFINED);
    rg.MarkOutput(output);

    rg.AddPass("p0").Write(a);
    rg.AddPass("p1").Read(a).Write(b);
    const auto p2 = rg.AddPass("p2").Read(b).Write(c).Index();
    rg.AddPass("p3").Read(c).Write(output);
    rg.Compile();

    EXPECT_EQ(fake.created.size(), 2u);
    EXPECT_EQ(rg.GetImage(a).image, rg.GetImage(c).image);
    EXPECT_NE(rg.GetImage(a).image, rg.GetImage(b).image);

    // in p2: write to c should reuse a's image after waiting for p1's read of a.
    const auto& barriers = rg.GetBarriers(p2);
    ASSERT_EQ(barriers.size(), 2u);
    EXPECT_EQ(barriers[1].resource.index, c.index);
    EXPECT_EQ(barriers[1].srcLayout, VK_IMAGE_LAYOUT_UNDEFINED);
    EXPECT_EQ(barriers[1].srcStage, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT);
}

TEST(render_graph_pool, different_desc_is_not_shared)
{
    FakePool    fake;
    RenderGraph rg(&fake.pool);
    const auto  a      = rg.CreateImage("a", Desc);
    const auto  b      = rg.CreateImage("b", Desc);
    const auto  c      = rg.CreateImage("c", {64, 32, VK_FORMAT_R8G8B8A8_UNORM});
    const auto  output = Color(rg, "output", VK_IMAGE_LAYOUT_UNDEFINED);
    rg.MarkOutput(output);

    rg.AddPass("p0").Write(a);
    rg.AddPass("p1").Read(a).Write(b);
    rg.AddPass("p2").Read(b).Write(c);
    rg.AddPass("p3").Read(c).Write(output);
    rg.Compile();

    EXPECT_EQ(fake.created.size(), 3u);
    EXPECT_NE(rg.GetImage(a).image, rg.GetImage(c).image);
}

TEST(render_graph_pool, transient_output_is_not_reused)
{
    FakePool    fake;
    RenderGraph rg(&fake.pool);
    const auto  a = rg.CreateImage("a", Desc);
    const auto  b = rg.CreateImage("b", Desc);
    rg.MarkOutput(a);
    rg.MarkOutput(b);

    rg.AddPass("p0").Write(a);
    rg.AddPass("p1").Write(b);
    rg.Compile();

    EXPECT_EQ(fake.created.size(), 2u);
}

TEST(render_graph_pool, same_graph_reuses_pool_images_across_frames)
{
    FakePool             fake;
    std::vector<VkImage> images;

    for (int frame = 0; frame < 3; frame++)
    {
        fake.pool.BeginFrame();
        RenderGraph rg(&fake.pool);
        const auto  image  = rg.CreateImage("image", Desc);
        const auto  output = Color(rg, "output", VK_IMAGE_LAYOUT_UNDEFINED);
        rg.MarkOutput(output);
        rg.AddPass("a").Write(image);
        rg.AddPass("b").Read(image).Write(output);
        rg.Compile();
        images.push_back(rg.GetImage(image).image);
    }

    EXPECT_EQ(fake.created.size(), 1u);
    EXPECT_TRUE(fake.destroyed.empty());
    EXPECT_EQ(images[0], images[1]);
    EXPECT_EQ(images[1], images[2]);
}

TEST(render_graph_pool, reuses_same_key_and_instance)
{
    FakePool   fake;
    const auto first  = fake.pool.GetImage(Key, 0);
    const auto second = fake.pool.GetImage(Key, 0);
    const auto other  = fake.pool.GetImage(Key, 1);

    EXPECT_EQ(first.image, second.image);
    EXPECT_NE(first.image, other.image);
    EXPECT_EQ(fake.created.size(), 2u);
}

TEST(render_graph_pool, evicts_after_frames_in_flight)
{
    FakePool fake(2);
    fake.pool.BeginFrame();
    fake.pool.GetImage(Key, 0);

    fake.pool.BeginFrame();
    EXPECT_TRUE(fake.destroyed.empty());

    fake.pool.BeginFrame();
    EXPECT_TRUE(fake.destroyed.empty());

    fake.pool.BeginFrame();
    EXPECT_EQ(fake.destroyed.size(), 1u);
    EXPECT_EQ(fake.pool.ImageCount(), 0u);
}

TEST(render_graph_pool, keeps_images_used_every_frame)
{
    FakePool fake(2);
    for (int frame = 0; frame < 5; frame++)
    {
        fake.pool.BeginFrame();
        fake.pool.GetImage(Key, 0);
    }
    EXPECT_TRUE(fake.destroyed.empty());
    EXPECT_EQ(fake.created.size(), 1u);
}

TEST(render_graph_pool, keeps_images_used_every_frame_with_one_frame_in_flight)
{
    FakePool fake(1);
    for (int frame = 0; frame < 5; frame++)
    {
        fake.pool.BeginFrame();
        fake.pool.GetImage(Key, 0);
    }
    EXPECT_TRUE(fake.destroyed.empty());
    EXPECT_EQ(fake.created.size(), 1u);
}

TEST(render_graph_pool, evicts_only_unused_images)
{
    FakePool fake(1);
    fake.pool.BeginFrame();
    const auto kept = fake.pool.GetImage(Key, 0);
    fake.pool.GetImage(Key, 1);

    fake.pool.BeginFrame();
    fake.pool.GetImage(Key, 0);
    fake.pool.BeginFrame();

    ASSERT_EQ(fake.destroyed.size(), 1u);
    EXPECT_NE(fake.destroyed[0], kept.image);
    EXPECT_EQ(fake.pool.ImageCount(), 1u);
}

TEST(render_graph_pool, different_keys_get_different_images)
{
    FakePool fake;
    auto     other = Key;
    other.width    = 128;

    const auto a = fake.pool.GetImage(Key, 0);
    const auto b = fake.pool.GetImage(other, 0);

    EXPECT_NE(a.image, b.image);
    EXPECT_EQ(fake.created.size(), 2u);
}

TEST(render_graph_pool, aspect_from_format)
{
    EXPECT_EQ(
        ImageAspectFromFormat(VK_FORMAT_D32_SFLOAT),
        VkImageAspectFlags {VK_IMAGE_ASPECT_DEPTH_BIT}
    );
    EXPECT_EQ(
        ImageAspectFromFormat(VK_FORMAT_D32_SFLOAT_S8_UINT),
        VkImageAspectFlags {VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT}
    );
    EXPECT_EQ(
        ImageAspectFromFormat(VK_FORMAT_S8_UINT),
        VkImageAspectFlags {VK_IMAGE_ASPECT_STENCIL_BIT}
    );
    EXPECT_EQ(
        ImageAspectFromFormat(VK_FORMAT_R16G16B16A16_SFLOAT),
        VkImageAspectFlags {VK_IMAGE_ASPECT_COLOR_BIT}
    );
}

TEST(render_graph_pool, depth_image_gets_depth_usage)
{
    FakePool    fake;
    RenderGraph rg(&fake.pool);
    const auto  depth  = rg.CreateImage("depth", {64, 32, VK_FORMAT_D32_SFLOAT});
    const auto  output = Color(rg, "output", VK_IMAGE_LAYOUT_UNDEFINED);
    rg.MarkOutput(output);

    rg.AddPass("a").Write(depth, VK_ATTACHMENT_LOAD_OP_CLEAR, RenderGraphAccess::WriteDepth);
    rg.AddPass("b").Read(depth).Write(output);
    rg.Compile();

    ASSERT_EQ(fake.created.size(), 1u);
    EXPECT_EQ(
        fake.created[0].usage,
        VkImageUsageFlags {VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT}
    );
}

TEST(render_graph_pool, overlapping_images_get_separate_instances)
{
    FakePool    fake;
    RenderGraph rg(&fake.pool);
    const auto  a      = rg.CreateImage("a", Desc);
    const auto  b      = rg.CreateImage("b", Desc);
    const auto  c      = rg.CreateImage("c", Desc);
    const auto  output = Color(rg, "output", VK_IMAGE_LAYOUT_UNDEFINED);
    rg.MarkOutput(output);

    rg.AddPass("p0").Write(a);
    rg.AddPass("p1").Write(b);
    rg.AddPass("p2").Write(c);
    rg.AddPass("p3").Read(a).Read(b).Read(c).Write(output);
    rg.Compile();

    EXPECT_EQ(fake.created.size(), 3u);
    EXPECT_NE(rg.GetImage(a).image, rg.GetImage(b).image);
    EXPECT_NE(rg.GetImage(b).image, rg.GetImage(c).image);
    EXPECT_NE(rg.GetImage(a).image, rg.GetImage(c).image);
}

TEST(render_graph_pool, recompile_reuses_same_images)
{
    FakePool    fake;
    RenderGraph rg(&fake.pool);
    const auto  image  = rg.CreateImage("image", Desc);
    const auto  output = Color(rg, "output", VK_IMAGE_LAYOUT_UNDEFINED);
    rg.MarkOutput(output);
    rg.AddPass("a").Write(image);
    rg.AddPass("b").Read(image).Write(output);

    rg.Compile();
    const auto first = rg.GetImage(image).image;
    rg.Compile();

    EXPECT_EQ(fake.created.size(), 1u);
    EXPECT_EQ(rg.GetImage(image).image, first);
}

TEST(render_graph_pool, clear_destroys_all)
{
    FakePool fake;
    fake.pool.GetImage(Key, 0);
    fake.pool.GetImage(Key, 1);
    fake.pool.Clear();

    EXPECT_EQ(fake.destroyed.size(), 2u);
    EXPECT_EQ(fake.pool.ImageCount(), 0u);
}

TEST(render_graph_pool, destructor_destroys_remaining)
{
    int destroyed = 0;
    {
        RenderGraphPool pool(
            [](const RenderGraphImageKey&) { return RenderGraphPooledImage {}; },
            [&](const RenderGraphPooledImage&) { destroyed++; },
            1
        );
        pool.GetImage(Key, 0);
    }
    EXPECT_EQ(destroyed, 1);
}
