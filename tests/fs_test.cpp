#include <cstdint>
#include <gtest/gtest.h>

#include "platform/fs.h"

using namespace yar;

TEST(fs, relative_path_from_project)
{
    EXPECT_EQ(fs_relative_path("assets"), fs_program_root() / "assets");
}

TEST(fs, absolute_path_from_project)
{
    EXPECT_EQ(fs_relative_path("/tmp"), std::filesystem::path("/tmp"));
}

TEST(fs, info_size)
{
    const char* path = "assets/scenes/DamagedHelmet.glb";
    const auto  info = fs_info(path);
    EXPECT_TRUE(info.exists);

    const auto bytes = fs_read_data(path);
    EXPECT_EQ(info.size, bytes.size());
}

TEST(fs, info_recursive)
{
    const auto folderInfo = fs_info("assets/scenes");
    EXPECT_TRUE(folderInfo.exists);

    uintmax_t glbSize = 0;
    for (const auto& path : fs_iter("assets/scenes", ".glb", true))
    {
        const auto glbInfo = fs_info(path);
        glbSize += glbInfo.size;
    }

    EXPECT_EQ(folderInfo.size, glbSize);
}

TEST(fs, info_missing)
{
    const auto info = fs_info("assets/this-does-not-exist");
    EXPECT_FALSE(info.exists);
}
