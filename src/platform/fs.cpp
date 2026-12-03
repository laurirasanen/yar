#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>

#if LINUX
#include <unistd.h>
#endif

#include "../public/platform/fs.h"

namespace yar
{
bool fs_exists(const char* path)
{
    std::filesystem::path p = {path};
    return fs_exists(p);
}

bool fs_exists(const std::filesystem::path path)
{
    auto p = fs_relative_path(path);
    return std::filesystem::exists(p);
}

std::string fs_read_text(const char* path)
{
    std::filesystem::path p = {path};
    return fs_read_text(p);
}

std::string fs_read_text(const std::filesystem::path path)
{
    auto          p = fs_relative_path(path);
    std::ifstream ifs(p);
    return std::string(std::istreambuf_iterator<char>(ifs), std::istreambuf_iterator<char>());
}

std::vector<uint8_t> fs_read_data(const char* path)
{
    std::filesystem::path p = {path};
    return fs_read_data(p);
}

std::vector<uint8_t> fs_read_data(const std::filesystem::path path)
{
    auto          p = fs_relative_path(path);
    std::ifstream ifs(p, std::ios::binary);
    return std::vector<uint8_t>(
        std::istreambuf_iterator<char>(ifs),
        std::istreambuf_iterator<char>()
    );
}

bool fs_write_text(const char* path, const std::string& text)
{
    return fs_write_text(std::filesystem::path(path), text);
}

bool fs_write_text(const std::filesystem::path path, const std::string& text)
{
    auto          p = fs_relative_path(path);
    std::ofstream ofs(p, std::ios::trunc);
    if (!ofs)
    {
        return false;
    }
    ofs.write(text.data(), static_cast<std::streamsize>(text.size()));
    return ofs.good();
}

bool fs_write_data(const char* path, const std::vector<uint8_t>& data)
{
    return fs_write_data(std::filesystem::path(path), data);
}

bool fs_write_data(const std::filesystem::path path, const std::vector<uint8_t>& data)
{
    auto          p = fs_relative_path(path);
    std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
    if (!ofs)
    {
        return false;
    }
    ofs.write(
        reinterpret_cast<const char*>(data.data()),
        static_cast<std::streamsize>(data.size())
    );
    return ofs.good();
}

std::vector<std::filesystem::path> fs_iter(const char* path, const char* ext, bool recursive)
{
    std::filesystem::path folder(path);
    if (folder.is_relative())
    {
        folder = fs_program_root().append(path);
    }
    if (!std::filesystem::is_directory(folder))
    {
        throw std::runtime_error(std::format("path {} is not a directory", path));
    }

    std::vector<std::filesystem::path> filepaths;

    for (const auto& entry : std::filesystem::directory_iterator(folder))
    {
        if (entry.is_regular_file() && entry.path().extension() == ext)
        {
            filepaths.push_back(entry);
        }
        else if (recursive && entry.is_directory())
        {
            // filepaths.append_range(fs_iter(entry.path().c_str(), ext, true));
            for (const auto& p : fs_iter(entry.path().c_str(), ext, true))
            {
                filepaths.push_back(p);
            }
        }
    }

    return filepaths;
}

std::filesystem::path fs_program_root()
{
    static std::filesystem::path root {};
    if (!root.empty())
    {
        return root;
    }

    const size_t sz = 256;
    char         buf[sz];
    std::memset(buf, '\0', sz);

#if LINUX
    ssize_t bytes = readlink("/proc/self/exe", buf, sz);
#elif WIN64
    size_t bytes = GetModuleFileName(NULL, buf, sz);
#else
#error implement me
#endif

    if (bytes <= 0)
    {
        throw std::runtime_error("Couldn't get program path");
    }
    buf[sz - 1] = '\0';

    std::filesystem::path p {buf};
    if (!p.has_parent_path())
    {
        throw std::runtime_error("Couldn't get program parent path");
    }
    root = p.parent_path();
    return root;
}

std::filesystem::path fs_relative_path(const char* path)
{
    std::filesystem::path p(path);
    return fs_relative_path(p);
}

std::filesystem::path fs_relative_path(const std::filesystem::path path)
{
    if (path.is_absolute())
    {
        return path;
    }
    auto root = fs_program_root();
    return root.append(path.c_str());
}

std::filesystem::path fs_tmp_path(const char* path)
{
    std::filesystem::path p(path);
    return fs_tmp_path(p);
}

std::filesystem::path fs_tmp_path(const std::filesystem::path path)
{
    if (path.is_absolute())
    {
        throw std::runtime_error("path should be relative to tmp folder");
    }

    // TODO shouldn't allow relative paths upwards (../foo)

    return std::filesystem::temp_directory_path().append(path.c_str());
}

std::filesystem::path fs_append(const std::filesystem::path path, const char* append)
{
    auto newPath = std::filesystem::path(path);
    newPath.append(append);
    return newPath;
}

FileInfo fs_info(const char* path)
{
    std::filesystem::path p(path);
    return fs_info(p);
}

FileInfo fs_info(const std::filesystem::path path)
{
    FileInfo info {};

    auto p = fs_relative_path(path);

    if (!std::filesystem::exists(p))
    {
        return info;
    }

    info.exists = true;
    if (!std::filesystem::is_directory(p))
    {
        info.size = std::filesystem::file_size(p);
    }
    info.editTime = std::filesystem::last_write_time(p);

    if (std::filesystem::is_directory(p))
    {
        for (const auto& entry : std::filesystem::directory_iterator(p))
        {
            info += fs_info(entry);
        }
    }

    return info;
}

void fs_copy(const char* src, const char* dest)
{
    std::filesystem::path s(src);
    std::filesystem::path d(dest);
    fs_copy(s, d);
}

void fs_copy(const std::filesystem::path src, const std::filesystem::path dest)
{
    auto s = fs_relative_path(src);
    auto d = fs_relative_path(dest);

    if (!std::filesystem::exists(s))
    {
        return;
    }

    const auto options =
        std::filesystem::copy_options::recursive | std::filesystem::copy_options::update_existing;
    std::filesystem::copy(s, d, options);
}

void fs_remove(const char* path)
{
    fs_remove(std::filesystem::path(path));
}

void fs_remove(const std::filesystem::path path)
{
    auto p = fs_relative_path(path);

    if (!std::filesystem::exists(p))
    {
        return;
    }

    std::filesystem::remove_all(p);
}
} // namespace yar
