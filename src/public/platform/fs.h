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

    friend FileInfo operator+(const FileInfo& lhs, const FileInfo& rhs)
    {
        if (!lhs.exists || !rhs.exists)
        {
            throw std::runtime_error("Tried to combine FileInfo that doesn't exist");
        }

        FileInfo info;
        info.exists   = true;
        info.size     = lhs.size + rhs.size;
        info.editTime = std::max(lhs.editTime, rhs.editTime);
        return info;
    }

    friend FileInfo& operator+=(FileInfo& lhs, const FileInfo& rhs)
    {
        if (!lhs.exists || !rhs.exists)
        {
            throw std::runtime_error("Tried to combine FileInfo that doesn't exist");
        }

        lhs.size += rhs.size;
        lhs.editTime = std::max(lhs.editTime, rhs.editTime);
        return lhs;
    }
};

bool fs_exists(const char* path);
bool fs_exists(const std::filesystem::path path);

std::string fs_read_text(const char* path);
std::string fs_read_text(const std::filesystem::path path);

std::vector<uint8_t> fs_read_data(const char* path);
std::vector<uint8_t> fs_read_data(const std::filesystem::path path);

bool fs_write_text(const char* path, const std::string& text);
bool fs_write_text(const std::filesystem::path path, const std::string& text);

bool fs_write_data(const char* path, const std::vector<uint8_t>& data);
bool fs_write_data(const std::filesystem::path path, const std::vector<uint8_t>& data);

std::vector<std::filesystem::path> fs_iter(const char* path, const char* ext, bool recursive);
std::filesystem::path              fs_program_root();

// FIXME: this name is confusing, really converts path relative to the project to absolute
std::filesystem::path fs_relative_path(const char* path);
std::filesystem::path fs_relative_path(const std::filesystem::path path);

std::filesystem::path fs_tmp_path(const char* path);
std::filesystem::path fs_tmp_path(const std::filesystem::path path);

std::filesystem::path fs_append(const std::filesystem::path path, const char* append);

FileInfo fs_info(const char* path);
FileInfo fs_info(const std::filesystem::path path);

void fs_copy(const char* src, const char* dest);
void fs_copy(const std::filesystem::path src, const std::filesystem::path dest);

void fs_remove(const char* path);
void fs_remove(const std::filesystem::path path);
} // namespace yar
