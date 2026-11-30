#include <gtest/gtest.h>

#include "renderer/render_graph.h"

using namespace yar;

namespace
{
RenderGraphHandle Color(
    RenderGraph&  rg,
    const char*   name,
    VkImageLayout srcLayout,
    VkImageLayout dstLayout = VK_IMAGE_LAYOUT_UNDEFINED
)
{
    return rg.AddResource(name, {}, VK_IMAGE_ASPECT_COLOR_BIT, srcLayout, dstLayout);
}
}; // namespace

TEST(render_graph, execute_before_compile_throws)
{
    RenderGraph rg;
    EXPECT_THROW(rg.Execute(VK_NULL_HANDLE), std::runtime_error);
}

TEST(render_graph, invalid_handle_throws)
{
    RenderGraph       rg;
    RenderGraphHandle handle;
    auto              pass = rg.AddPass("a");
    EXPECT_THROW(pass.Read(handle), std::runtime_error);
}

TEST(render_graph, same_input_output_throws)
{
    RenderGraph rg;
    const auto  input = Color(rg, "input", VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    auto        pass  = rg.AddPass("a").Read(input);
    EXPECT_THROW(pass.Write(input), std::runtime_error);
}

TEST(render_graph, double_write_throws)
{
    RenderGraph rg;
    const auto  output = Color(rg, "output", VK_IMAGE_LAYOUT_UNDEFINED);
    auto        pass   = rg.AddPass("a").Write(output);
    EXPECT_THROW(pass.Write(output), std::runtime_error);
}

TEST(render_graph, unsupported_layout_throws)
{
    RenderGraph rg;
    EXPECT_THROW(Color(rg, "input", VK_IMAGE_LAYOUT_GENERAL), std::runtime_error);
    EXPECT_THROW(
        Color(rg, "output", VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL),
        std::runtime_error
    );
}

TEST(render_graph, mark_output_invalid_handle_throws)
{
    RenderGraph rg;
    EXPECT_THROW(rg.MarkOutput(RenderGraphHandle {}), std::runtime_error);
    EXPECT_THROW(rg.MarkOutput(RenderGraphHandle {3}), std::runtime_error);
}

TEST(render_graph, pass_without_writes_is_culled)
{
    RenderGraph rg;
    const auto  input = Color(rg, "input", VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    const auto  a     = rg.AddPass("a").Read(input).Index();
    rg.Compile();
    EXPECT_TRUE(rg.IsCulled(a));
}

TEST(render_graph, adding_pass_after_compile_requires_recompile)
{
    RenderGraph rg;
    const auto  output = Color(rg, "output", VK_IMAGE_LAYOUT_UNDEFINED);
    rg.MarkOutput(output);
    rg.AddPass("a").Write(output);
    rg.Compile();

    rg.AddPass("b").Write(output, VK_ATTACHMENT_LOAD_OP_LOAD);

    EXPECT_THROW(rg.Execute(VK_NULL_HANDLE), std::runtime_error);
}

TEST(render_graph, compile_twice_gives_same_barriers)
{
    RenderGraph rg;
    const auto  input = Color(rg, "input", VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    const auto  output =
        Color(rg, "output", VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    rg.MarkOutput(output);
    const auto a = rg.AddPass("a").Read(input).Write(output).Index();

    rg.Compile();
    const auto passBarriers  = rg.GetBarriers(a).size();
    const auto finalBarriers = rg.GetFinalBarriers().size();
    rg.Compile();

    EXPECT_EQ(rg.GetBarriers(a).size(), passBarriers);
    EXPECT_EQ(rg.GetFinalBarriers().size(), finalBarriers);
}

TEST(render_graph, no_final_barrier_when_read_in_final_layout)
{
    RenderGraph rg;
    const auto  input = Color(
        rg,
        "input",
        VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
    );
    const auto output = Color(rg, "output", VK_IMAGE_LAYOUT_UNDEFINED);
    rg.MarkOutput(output);
    rg.AddPass("a").Read(input).Write(output);

    rg.Compile();

    EXPECT_TRUE(rg.GetFinalBarriers().empty());
}

// IMGUI writes to the same output outside the graph
TEST(render_graph, final_barrier_after_write_in_same_layout)
{
    RenderGraph rg;
    const auto  output =
        Color(rg, "output", VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    rg.MarkOutput(output);
    rg.AddPass("a").Write(output);

    rg.Compile();

    const auto& fb = rg.GetFinalBarriers();
    ASSERT_EQ(fb.size(), 1u);
    EXPECT_EQ(fb[0].srcLayout, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    EXPECT_EQ(fb[0].dstLayout, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    EXPECT_TRUE(fb[0].srcAccess & VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
}

TEST(render_graph, depth_write_barriers)
{
    RenderGraph rg;
    const auto  depth = rg.AddResource(
        "depth",
        {},
        VK_IMAGE_ASPECT_DEPTH_BIT,
        VK_IMAGE_LAYOUT_UNDEFINED,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
    );
    rg.MarkOutput(depth);

    const auto a = rg.AddPass("a")
                       .Write(depth, VK_ATTACHMENT_LOAD_OP_CLEAR, RenderGraphAccess::WriteDepth)
                       .Index();

    rg.Compile();

    const auto& ab = rg.GetBarriers(a);
    ASSERT_EQ(ab.size(), 1u);
    EXPECT_EQ(ab[0].dstLayout, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
    EXPECT_EQ(
        ab[0].dstStage,
        VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT
    );

    const auto& fb = rg.GetFinalBarriers();
    ASSERT_EQ(fb.size(), 1u);
    EXPECT_EQ(fb[0].srcLayout, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
    EXPECT_EQ(fb[0].dstLayout, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    EXPECT_TRUE(fb[0].srcAccess & VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
}

TEST(render_graph, mismatched_attachment_sizes_throw)
{
    RenderGraph rg;
    const auto  big = rg.AddResource(
        "big",
        {.width = 64, .height = 32},
        VK_IMAGE_ASPECT_COLOR_BIT,
        VK_IMAGE_LAYOUT_UNDEFINED
    );
    const auto small = rg.AddResource(
        "small",
        {.width = 32, .height = 32},
        VK_IMAGE_ASPECT_COLOR_BIT,
        VK_IMAGE_LAYOUT_UNDEFINED
    );
    rg.MarkOutput(big);
    rg.MarkOutput(small);
    rg.AddPass("a").Write(big).Write(small);

    EXPECT_THROW(rg.Compile(), std::runtime_error);
}

TEST(render_graph, matching_attachment_sizes_compile)
{
    RenderGraph rg;
    const auto  first = rg.AddResource(
        "first",
        {.width = 64, .height = 32},
        VK_IMAGE_ASPECT_COLOR_BIT,
        VK_IMAGE_LAYOUT_UNDEFINED
    );
    const auto second = rg.AddResource(
        "second",
        {.width = 64, .height = 32},
        VK_IMAGE_ASPECT_COLOR_BIT,
        VK_IMAGE_LAYOUT_UNDEFINED
    );
    rg.MarkOutput(first);
    rg.MarkOutput(second);
    rg.AddPass("a").Write(first).Write(second);

    EXPECT_NO_THROW(rg.Compile());
}

TEST(render_graph, pass_without_execute_is_allowed)
{
    RenderGraph rg;
    const auto  output = Color(rg, "output", VK_IMAGE_LAYOUT_UNDEFINED);
    rg.MarkOutput(output);
    const auto a = rg.AddPass("a").Write(output).Index();
    EXPECT_NO_THROW(rg.Compile());
    EXPECT_FALSE(rg.IsCulled(a));
}

TEST(render_graph, chain_barriers)
{
    RenderGraph rg;
    const auto  input  = Color(rg, "input", VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    const auto  middle = Color(rg, "middle", VK_IMAGE_LAYOUT_UNDEFINED);
    const auto  output =
        Color(rg, "output", VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    rg.MarkOutput(output);

    const auto a = rg.AddPass("a").Read(input).Write(middle).Index();
    const auto b = rg.AddPass("b").Read(middle).Write(output).Index();

    rg.Compile();

    const auto& ab = rg.GetBarriers(a);
    ASSERT_EQ(ab.size(), 2);
    EXPECT_EQ(ab[0].srcLayout, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    EXPECT_EQ(ab[0].dstLayout, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    EXPECT_EQ(ab[0].srcStage, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT);
    EXPECT_TRUE(ab[0].srcAccess & VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);

    EXPECT_EQ(ab[1].srcLayout, VK_IMAGE_LAYOUT_UNDEFINED);
    EXPECT_EQ(ab[1].srcStage, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT);

    const auto& bb = rg.GetBarriers(b);
    ASSERT_EQ(bb.size(), 2);
    EXPECT_EQ(bb[0].resource.index, middle.index);
    EXPECT_EQ(bb[0].dstLayout, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

    const auto& fb = rg.GetFinalBarriers();
    ASSERT_EQ(fb.size(), 1);
    EXPECT_EQ(fb[0].dstLayout, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
}

TEST(render_graph, culls_unused_pass)
{
    RenderGraph rg;
    const auto  input  = Color(rg, "input", VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    const auto  unused = Color(rg, "unused", VK_IMAGE_LAYOUT_UNDEFINED);
    const auto  output = Color(rg, "output", VK_IMAGE_LAYOUT_UNDEFINED);
    rg.MarkOutput(output);

    const auto dead  = rg.AddPass("dead").Read(input).Write(unused).Index();
    const auto alive = rg.AddPass("alive").Write(output).Index();

    rg.Compile();

    EXPECT_TRUE(rg.IsCulled(dead));
    EXPECT_TRUE(rg.GetBarriers(dead).empty());
    EXPECT_FALSE(rg.IsCulled(alive));
}

TEST(render_graph, clear_overwrites_earlier_writer)
{
    RenderGraph rg;
    const auto  output = Color(rg, "output", VK_IMAGE_LAYOUT_UNDEFINED);
    rg.MarkOutput(output);

    const auto a = rg.AddPass("a").Write(output).Index();
    const auto b = rg.AddPass("b").Write(output, VK_ATTACHMENT_LOAD_OP_CLEAR).Index();

    rg.Compile();

    EXPECT_TRUE(rg.IsCulled(a));
    EXPECT_FALSE(rg.IsCulled(b));
}

TEST(render_graph, load_keeps_earlier_writer)
{
    RenderGraph rg;
    const auto  output = Color(rg, "output", VK_IMAGE_LAYOUT_UNDEFINED);
    rg.MarkOutput(output);

    const auto a = rg.AddPass("a").Write(output).Index();
    const auto b = rg.AddPass("b").Write(output, VK_ATTACHMENT_LOAD_OP_LOAD).Index();

    rg.Compile();

    EXPECT_FALSE(rg.IsCulled(a));

    const auto& bb = rg.GetBarriers(b);
    ASSERT_EQ(bb.size(), 1);
    EXPECT_TRUE(bb[0].srcAccess & VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
}

TEST(render_graph, read_after_read_has_no_barrier)
{
    RenderGraph rg;
    const auto  input   = Color(rg, "input", VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    const auto  output1 = Color(rg, "output1", VK_IMAGE_LAYOUT_UNDEFINED);
    const auto  output2 = Color(rg, "output2", VK_IMAGE_LAYOUT_UNDEFINED);
    rg.MarkOutput(output1);
    rg.MarkOutput(output2);

    rg.AddPass("a").Read(input).Write(output1);
    const auto b = rg.AddPass("b").Read(input).Write(output2).Index();

    rg.Compile();

    for (const auto& barrier : rg.GetBarriers(b))
    {
        EXPECT_NE(barrier.resource.index, input.index);
    }
}

TEST(render_graph, duplicate_read_is_ignored)
{
    RenderGraph rg;
    const auto  input  = Color(rg, "input", VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    const auto  output = Color(rg, "output", VK_IMAGE_LAYOUT_UNDEFINED);
    rg.MarkOutput(output);

    const auto a = rg.AddPass("a").Read(input).Read(input).Write(output).Index();

    rg.Compile();

    ASSERT_EQ(rg.GetBarriers(a).size(), 2);
}
