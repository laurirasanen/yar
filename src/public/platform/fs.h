#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace yar
{
struct FileInfo
{
    bool                            exists;
    uintmax_t                       size;
    std::filesystem::file_time_type editTime;
};

bool fs_exists(const char* path);
bool fs_exists(const std::filesystem::path path);

std::string fs_read_text(const char* path);
std::string fs_read_text(const std::filesystem::path path);

std::vector<uint8_t> fs_read_data(const char* path);
std::vector<uint8_t> fs_read_data(const std::filesystem::path path);

std::vector<std::filesystem::path> fs_iter(const char* path, const char* ext, bool recursive);
std::filesystem::path              fs_program_root();

std::filesystem::path fs_relative_path(const char* path);
std::filesystem::path fs_relative_path(const std::filesystem::path path);

std::filesystem::path fs_append(const std::filesystem::path path, const char* append);

FileInfo fs_info(const char* path);
FileInfo fs_info(const std::filesystem::path path);

void fs_copy(const char* src, const char* dest);
void fs_copy(const std::filesystem::path src, const std::filesystem::path dest);

void fs_remove(const char* path);
void fs_remove(const std::filesystem::path path);
} // namespace yar
