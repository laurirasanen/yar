#pragma once

#include <cgltf.h>

#include "../resource/resource.h"
#include "../resource/texture.h"

#include <string>
#include <vector>

namespace yar
{
struct GltfTextures
{
    ResourceHandle<Texture> albedo;
    ResourceHandle<Texture> orm;
    ResourceHandle<Texture> normal;
    ResourceHandle<Texture> emissive;
};

struct GltfParameters
{
    float metallic;
    float roughness;
    float emissive[3];
};

struct GltfData
{
    std::vector<uint32_t> indices;
    std::vector<float>    positions;
    std::vector<float>    normals;
    std::vector<float>    uvs;
    GltfTextures          textures;
    GltfParameters        parameters;
};

class GLTF
{
  public:
    GLTF()                       = delete;
    ~GLTF()                      = delete;
    GLTF(const GLTF&)            = delete;
    GLTF(GLTF&&)                 = delete;
    GLTF& operator=(const GLTF&) = delete;
    GLTF& operator=(GLTF&&)      = delete;

    static bool Load(const std::string& path, std::vector<GltfData>& data);

  private:
    static bool ReadIndices(const cgltf_primitive& primitive, uint32_t vertexCount, GltfData& data);

    static bool ReadVertices(const cgltf_primitive& primitive, GltfData& data);
    static bool ReadFloats(cgltf_accessor* accessor, std::vector<float>& floats);

    static bool ReadTextures(
        const std::string&     prefix,
        const cgltf_primitive& primitive,
        GltfData&              data
    );
    static ResourceHandle<Texture> ReadTexture(
        const std::string&        prefix,
        const cgltf_texture_view* view,
        TextureType               type
    );
};
}; // namespace yar
