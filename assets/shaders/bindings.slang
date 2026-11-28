#ifndef BINDINGS_SLANG
#define BINDINGS_SLANG

#define SKY_ENABLED (globalData->settings.z >= 0)

#define UINT32_MAX 4294967295

#define TEX_SLOT_ALBEDO   0
#define TEX_SLOT_ORM      1
#define TEX_SLOT_NORMAL   2
#define TEX_SLOT_EMISSIVE 3

bool TextureIndex(uint matIdx, uint slot, out uint texIdx)
{
    const uint firstTexIdx = materials[matIdx].params[0];
    const uint validTexMask = materials[matIdx].params[1];

    const bool isSlotValid = (validTexMask & (1u << slot)) != 0;
    const uint validTexBeforeSlot = countbits(validTexMask & ((1u << slot) - 1u));

    texIdx = firstTexIdx + validTexBeforeSlot;

    return isSlotValid;
}

float4 SampleAlbedo(float2 uv, uint instanceIndex)
{
    const uint matIdx = objects[instanceIndex].params[1];
    const float4 missingAlbedo = float4(1.0, 0, 1.0, 1.0);

    if (matIdx >= UINT32_MAX)
    {
        return missingAlbedo;
    }

    uint texIdx;
    if (!TextureIndex(matIdx, TEX_SLOT_ALBEDO, texIdx))
    {
        return missingAlbedo;
    }

    return textures[NonUniformResourceIndex(texIdx)].Sample(uv).rgba;
}

float3 SampleORM(float2 uv, uint instanceIndex)
{
    const uint matIdx = objects[instanceIndex].params[1];
    const float3 missingORM = float3(1.0f, 0.8f, 0);

    if (matIdx >= UINT32_MAX)
    {
        return missingORM;
    }

    uint texIdx;
    if (!TextureIndex(matIdx, TEX_SLOT_ORM, texIdx))
    {
        return missingORM;
    }

    float3 texVal = textures[NonUniformResourceIndex(texIdx)].Sample(uv).rgb;

    const uint firstParamIdx = materials[matIdx].params[2];
    if (firstParamIdx < UINT32_MAX)
    {
        const uint paramCount = materials[matIdx].params[3];
        if (paramCount > 2)
        {
            const float occlusion = parameters[firstParamIdx];
            const float roughness = parameters[firstParamIdx + 1];
            const float metallic  = parameters[firstParamIdx + 2];
            texVal.r  = pow(texVal.r, occlusion);
            texVal.g *= roughness;
            texVal.b *= metallic;
        }
    }

    return texVal;
}

float3 SampleNormal(float2 uv, uint instanceIndex)
{
    const uint matIdx = objects[instanceIndex].params[1];
    const float3 missingNormal = float3(0.5, 0.5, 1.0);

    if (matIdx >= UINT32_MAX)
    {
        return missingNormal;
    }

    uint texIdx;
    if (!TextureIndex(matIdx, TEX_SLOT_NORMAL, texIdx))
    {
        return missingNormal;
    }

    return textures[NonUniformResourceIndex(texIdx)].Sample(uv).rgb;
}

float3 SampleEmissive(float2 uv, uint instanceIndex)
{
    const uint matIdx = objects[instanceIndex].params[1];
    const float3 missingEmissive = float3(0.0, 0.0, 0.0);

    if (matIdx >= UINT32_MAX)
    {
        return missingEmissive;
    }

    uint texIdx;
    if (!TextureIndex(matIdx, TEX_SLOT_EMISSIVE, texIdx))
    {
        return missingEmissive;
    }

    float3 texVal = textures[NonUniformResourceIndex(texIdx)].Sample(uv).rgb;

    const uint firstParamIdx = materials[matIdx].params[2];
    if (firstParamIdx < UINT32_MAX)
    {
        const uint paramCount = materials[matIdx].params[3];
        if (paramCount > 5)
        {
            texVal.r *= parameters[firstParamIdx + 3];
            texVal.g *= parameters[firstParamIdx + 4];
            texVal.b *= parameters[firstParamIdx + 5];
        }
    }

    return texVal;
}

struct ObjectData
{
    float4x4 model;
    float4x4 normal;
    // first vertex, material
    uint4 params;
};

struct Vertex
{
    float3 position;
    float3 normal;
    float3 tangent;
    float2 uv;
};

struct Material
{
    // first texture, count, first param, count
    uint4 params;
};

struct GrassBlade
{
    float3 position;
    float3 normal;
    float3 tangent;
    float  scale;
};

layout(binding = 0, set = 0)
StructuredBuffer<ObjectData> objects;

layout(binding = 1, set = 0)
StructuredBuffer<Vertex, ScalarDataLayout> vertices;

layout(binding = 2, set = 0)
StructuredBuffer<Material> materials;

layout(binding = 3, set = 0)
StructuredBuffer<float> parameters;

layout(binding = 4, set = 0)
Sampler2D textures[];

// Color, LUT
layout(binding = 5, set = 0)
Sampler2D texIBL[];

// diffuse, specular
layout(binding = 6, set = 0)
SamplerCube texIBLFiltered[];

layout(binding = 7, set = 0)
StructuredBuffer<GrassBlade, ScalarDataLayout> grassBlades;

#endif // BINDINGS_SLANG
