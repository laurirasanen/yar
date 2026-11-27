#include "hot_reload.h"
#include "../public/log.h"
#include "../public/platform/fs.h"
#include "../public/renderer/irenderer.h"
#include "../public/resource/mesh.h"
#include "../public/resource/resource.h"
#include "../public/shader/compiler.h"
#include "../public/time_util.h"

namespace yar
{
HotReload::HotReload()
{
    m_shaderEditTime = GetShaderEditTime();
    m_scenesEditTime = GetScenesEditTime();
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
        CheckSourceAssetEdits();
        CheckFiles();
    }
}

void HotReload::CheckSourceAssetEdits()
{
    // Are we running a dev build with source assets one dir above?
    const auto sourceAssets = fs_relative_path("../assets");
    if (!fs_exists(sourceAssets))
    {
        return;
    }

    const auto buildAssets = fs_relative_path("assets");
    if (!fs_exists(buildAssets))
    {
        return;
    }

    const auto sourceInfo = fs_info(sourceAssets);
    const auto buildInfo  = fs_info(buildAssets);

    if (sourceInfo.editTime > buildInfo.editTime)
    {
        LOG_DEBUG("Source assets modified, overwriting build");
        fs_remove(buildAssets);
        fs_copy(sourceAssets, buildAssets);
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

std::filesystem::file_time_type HotReload::GetScenesEditTime()
{
    const auto path = fs_relative_path("assets/scenes");
    if (!fs_exists(path))
    {
        return {};
    }

    const auto info = fs_info(path);
    return info.editTime;
}

void HotReload::CheckFiles()
{
    const auto shaderEditTime = GetShaderEditTime();
    if (shaderEditTime > m_shaderEditTime)
    {
        LOG_DEBUG("Shaders modified, reloading");
        m_shaderEditTime = shaderEditTime;
        g_shaderCompiler->CompileShaders();

        auto shaders = g_resources->GetAll<Shader>();
        for (auto s : shaders)
        {
            s->Reload();
        }

        // Needed in case the shader ResourceHandle was previously invalid,
        // so there's no Resource to call Reload on, in the loop above.
        auto meshes = g_resources->GetAll<Mesh>();
        for (auto m : meshes)
        {
            m->LoadShader();
        }

        g_renderer->ReloadShaders();
    }

    const auto scenesEditTime = GetScenesEditTime();
    if (scenesEditTime > m_scenesEditTime)
    {
        LOG_DEBUG("Scenes modified, reloading");
        m_scenesEditTime = scenesEditTime;

        auto meshes = g_resources->GetAll<Mesh>();
        for (auto m : meshes)
        {
            m->Reload();
        }
    }
}
}; // namespace yar
