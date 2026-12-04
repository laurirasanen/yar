#include "bindings.slang"
#include "common.slang"
#include "math.slang"
#include "brdf.slang"

struct VertexOut
{
    float4 pos         : SV_Position;
    centroid float2 uv : TEXCOORD;
    centroid float3 normal;
    centroid float3 tangent;
    centroid float3 viewDir;
};

struct GrassDraw
{
    uint  segments;
    float visibleCount;
    float widthScale;
};

[shader("vertex")] VertexOut vertex(
    uint baseInstance : SV_StartInstanceLocation,
    uint instanceID : SV_InstanceID,
    uint vertexID : SV_VertexID,
    uniform GlobalData* globalData,
    uniform GrassDraw draw
)
{
    VertexOut output;

    const uint instanceIndex = baseInstance + instanceID;
    GrassBlade blade = grassBlades[instanceIndex];

    const uint segmentCount = draw.segments;

    // Grow blades instead of popping in when visibleCount increases.
    const float grow = saturate(draw.visibleCount - float(instanceID));
    blade.scale *= half(grow);

    const uint triIdx        = vertexID % 6;
    uint segmentOffset = (triIdx + 1) % 3 == 0 ? 1 : 0;
    segmentOffset = segmentOffset + (triIdx == 4 ? 1 : 0);
    const uint segmentIdx    = (vertexID / 6) + segmentOffset;

    float side = 1.0;
    if (triIdx == 1) side = -1.0;
    else if (triIdx == 2) side = -1.0;
    else if (triIdx == 4) side = -1.0;
    const float uvX  = (side + 1.0) / 2.0;
    const float uvY  = float(segmentIdx) / segmentCount;

    const float length = 0.2  * blade.scale * uvY;
    const float width  = 0.008 * draw.widthScale * blade.scale * pow(1.0 - uvY, 0.5);

    const float3 up        = float3(0, 1.0, 0);
    const float horizontal = 1.0 - abs(dot(blade.normal, up));
    const float droop      = 5.0 * blade.scale * pow(length, 2) * horizontal * blade.softness;

    const float3 bitangent = cross(blade.normal, blade.tangent);

    // TODO wind system
    // add some temporary motion for now
    const float3 windDirection = normalize(float3(1.0 + sin(TIME*0.2), 0.4, 0.1));
    const float wind = 2.0 + 2.0 * sin(TIME*0.33) + sin(TIME*1.3 + instanceIndex * 0.01) + 0.2 * cos(TIME*3.45) + 0.01 * cos(TIME*9.71);
    const float tangentOffset   = 0.75 * pow(length, 2.0) * blade.softness * wind * dot(blade.tangent, windDirection);
    const float bitangentOffset = 1.50 * pow(length, 2.0) * blade.softness * wind * dot(bitangent, windDirection);

    const float3 wantedOffset = length * blade.normal
        - up * droop
        + blade.tangent * tangentOffset
        + bitangent * bitangentOffset;
    const float3 direction    = normalize(wantedOffset + 1e-6f * blade.normal);
    const float3 offset       = direction * length;

    const float3 groundSink = -blade.normal * 0.01 * blade.scale;

    const float3 localPos = side * width * blade.tangent + offset + groundSink;
    const float3 worldPos = blade.position + localPos;

    const float  bend    = dot(blade.normal, direction);
    const float3 axis    = cross(blade.normal, direction);
    const float3 tangent = blade.tangent * bend
        + cross(axis, blade.tangent)
        + axis * (dot(axis, blade.tangent) / max(1.0 + bend, 1e-6f));

    output.pos     = mul(float4(worldPos, 1.0), globalData->viewProj);
    output.uv      = float2(uvX, uvY);
    output.normal  = direction;
    output.tangent = tangent;
    output.viewDir = normalize(globalData->eye.xyz - worldPos.xyz);

    return output;
}

[shader("pixel")] PixelOut pixel(
    VertexOut input,
    uniform GlobalData* globalData
)
{
    PixelOut output;

    const float2 uv     = saturate(input.uv);
    const float3 albedo = float3(0.1, lerp(0.2, 0.7, uv.y), 0.1);

    const float center    = 1.0 - abs(2.0 * uv.x - 1.0);
    const float occlusion = lerp(0.9, 0.4, center);
    const float roughness = lerp(0.6, 0.8, center);
    const float metallic  = 0.0;
    const float thickness = lerp(0.2, 0.5, center) * lerp(1.0, 0.7, uv.y);
    const float3 subsurfaceColor = albedo * float3(1.2, 1.5, 0.8);

    const float3 N = normalize(input.normal);
    const float3 T = normalize(input.tangent - dot(input.tangent, N) * N);
    const float3 B = cross(N, T);

    const float3 worldView   = normalize(input.viewDir);
    const float3 worldNormal = dot(B, worldView) < 0 ? -B : B;

    float3 color;
    if (SKY_ENABLED)
    {
        color = BRDF_IBL(
            globalData,
            worldNormal,
            worldView,
            albedo,
            roughness,
            metallic,
            occlusion,
            subsurfaceColor,
            thickness
        );
    }
    else
    {
        color = albedo.rgb;
    }

    output.color.rgb = color;
    output.color.a = 1.0;

    return output;
}
