#include <cstdint>

#include <gtest/gtest.h>

#include "platform/fs.h"

using namespace yar;

namespace
{
static std::filesystem::path unique_tmp(const char* suffix)
{
    const auto info = ::testing::UnitTest::GetInstance()->current_test_info();
    return fs_tmp_path(std::format("yar_{}_{}{}", info->test_suite_name(), info->name(), suffix));
}
}; // namespace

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
    const auto root   = unique_tmp("_dir");
    const auto nested = root / "nested";

    fs_remove(root);
    std::filesystem::create_directories(nested);

    ASSERT_TRUE(fs_write_data(root / "a.bin", std::vector<uint8_t>(10)));
    ASSERT_TRUE(fs_write_data(root / "b.bin", std::vector<uint8_t>(20)));
    ASSERT_TRUE(fs_write_data(nested / "c.bin", std::vector<uint8_t>(30)));

    const auto info = fs_info(root);
    EXPECT_TRUE(info.exists);
    EXPECT_EQ(info.size, uintmax_t {60});

    fs_remove(root);
}

TEST(fs, info_missing)
{
    const auto info = fs_info("assets/this-does-not-exist");
    EXPECT_FALSE(info.exists);
}

TEST(fs, tmp_absolute_throws)
{
    EXPECT_THROW(fs_tmp_path("/absolute"), std::runtime_error);
}

TEST(fs, text_roundtrip)
{
    const auto path = unique_tmp(".txt");
    EXPECT_TRUE(fs_write_text(path, "foobar"));
    EXPECT_EQ(fs_read_text(path), "foobar");
    fs_remove(path);
}

TEST(fs, data_roundtrip)
{
    const auto                 path = unique_tmp(".bin");
    const std::vector<uint8_t> data = {0x00, 0x0A, 0x0D, 0x1A, 0x7F, 0x80, 0xFF, 0x00};
    EXPECT_TRUE(fs_write_data(path, data));
    EXPECT_EQ(fs_read_data(path), data);
    EXPECT_EQ(fs_info(path).size, data.size());
    fs_remove(path);
}

TEST(fs, write_data_large)
{
    const auto           path = unique_tmp(".bin");
    std::vector<uint8_t> data(4 * 1024 * 1024);
    for (size_t i = 0; i < data.size(); i++)
    {
        data[i] = static_cast<uint8_t>(i * 31);
    }

    EXPECT_TRUE(fs_write_data(path, data));
    EXPECT_EQ(fs_read_data(path), data);
    fs_remove(path);
}

TEST(fs, write_missing_dir_fails)
{
    const auto path = unique_tmp("_missing_dir").append("file.txt");
    EXPECT_FALSE(fs_write_text(path, "foo"));
    EXPECT_FALSE(fs_write_data(path, {1, 2, 3}));
}

TEST(fs, write_to_directory_fails)
{
    EXPECT_FALSE(fs_write_text(std::filesystem::temp_directory_path(), "foo"));
}
