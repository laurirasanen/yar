#include "bindings.slang"
#include "common.slang"
#include "math.slang"
#include "brdf.slang"

struct VertexOut
{
    float4 pos  : SV_Position;
    float2 uv   : TEXCOORD;
    float3 normal;
    float3 tangent;
    float3 viewDir;
    uint instanceIndex;
};

[shader("vertex")] VertexOut vertex(
    uint baseInstance : SV_StartInstanceLocation,
    uint instanceID : SV_InstanceID,
    uint vertexID : SV_VertexID,
    uniform GlobalData* globalData
) {
    VertexOut output;

    const uint instanceIndex = baseInstance + instanceID;
    const uint firstVert = objects[instanceIndex].params[0];
    Vertex input = vertices[firstVert + vertexID];

    output.uv = input.uv;

    float4 worldPosition  = mul(float4(input.position, 1.0), objects[instanceIndex].model);

    output.normal  = normalize(mul(float4(input.normal, 0.0), objects[instanceIndex].normal).xyz);
    output.tangent = normalize(mul(float4(input.tangent, 0.0), objects[instanceIndex].normal).xyz);
    output.viewDir = normalize(globalData->eye.xyz - worldPosition.xyz);

    output.pos = mul(worldPosition, globalData->viewProj);

    output.instanceIndex = instanceIndex;

    return output;
}

[shader("pixel")] PixelOut pixel(
    VertexOut input,
    uniform GlobalData* globalData
)
{
    PixelOut output;

    const float4 albedo = SampleAlbedo(input.uv, input.instanceIndex);
    if (albedo.a < 0.01)
    {
        discard;
    }

    const float3 orm = SampleORM(input.uv, input.instanceIndex);
    const float occlusion = orm.r;
    const float roughness = orm.g;
    const float metallic  = orm.b;

    // Done per pixel to avoid interpolation.
    const float3 N = normalize(input.normal);
    const float3 T = normalize(input.tangent - dot(input.tangent, N) * N);
    const float3 B = cross(N, T);

    const float3 normalTex   = SampleNormal(input.uv, input.instanceIndex) * 2.0 - 1.0;
    const float3 worldNormal = normalize(normalTex.x * T + normalTex.y * B + normalTex.z * N);
    const float3 worldView   = normalize(input.viewDir);

    float3 color;
    if (SKY_ENABLED)
    {
        color = BRDF_IBL(
            globalData,
            worldNormal,
            worldView,
            albedo.rgb,
            roughness,
            metallic,
            occlusion
        );
    }
    else
    {
        color = albedo.rgb;
    }

    const float3 emissive = SampleEmissive(input.uv, input.instanceIndex);
    color += emissive;

    output.color.rgb = color;
    output.color.a = albedo.a;

    return output;
}
