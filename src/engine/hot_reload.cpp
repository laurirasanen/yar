#include "hot_reload.h"
#include "../public/log.h"
#include "../public/platform/fs.h"
#include "../public/renderer/irenderer.h"
#include "../public/resource/resource.h"
#include "../public/shader/compiler.h"
#include "../public/time_util.h"

namespace yar
{
HotReload::HotReload()
{
    m_shaderEditTime = GetShaderEditTime();
    m_lastPoll       = Time::Now();
}

HotReload::~HotReload()
{
}

void HotReload::Poll()
{
    const double now = Time::Now();
    if (now > m_lastPoll + PollInterval)
    {
        m_lastPoll = now;
        CheckFiles();
    }
}

std::filesystem::file_time_type HotReload::GetShaderEditTime()
{
    const auto path = fs_relative_path("assets/shaders");
    if (!fs_exists(path))
    {
        return {};
    }

    const auto info = fs_info(path);
    return info.editTime;
}

void HotReload::CheckFiles()
{
    const auto editTime = GetShaderEditTime();
    if (editTime > m_shaderEditTime)
    {
        LOG_DEBUG("Shaders modified, reloading");
        m_shaderEditTime = editTime;
        g_shaderCompiler->CompileShaders();
        auto shaders = g_resources->GetAll<Shader>();
        for (auto s : shaders)
        {
            if (s != nullptr)
            {
                s->Reload();
            }
        }
        g_renderer->ReloadShaders();
    }
}
}; // namespace yar
