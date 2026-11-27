#pragma once

#include <filesystem>

namespace yar
{
class HotReload
{
  public:
    HotReload();
    ~HotReload();

    HotReload(const HotReload&)            = delete;
    HotReload(HotReload&&)                 = delete;
    HotReload& operator=(const HotReload&) = delete;
    HotReload& operator=(HotReload&&)      = delete;

    void Poll();

  private:
    void CheckSourceAssetEdits();

    std::filesystem::file_time_type GetShaderEditTime();

    void CheckFiles();

    static constexpr double PollInterval = 1.0;

    double m_lastPoll;

    std::filesystem::file_time_type m_shaderEditTime;
};
}; // namespace yar
