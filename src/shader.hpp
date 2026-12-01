#pragma once

namespace ct {
inline constexpr const char* kShader = R"HLSL(
cbuffer Globals : register(b0) {
    float2 viewportSize;
    float glowIntensity;
    float glowEnabled;
    float4 primaryColor;
    float4 coreColor;
};
struct VSIn {
    float2 position : POSITION;
    float2 uv : TEXCOORD0;
    float opacity : TEXCOORD1;
    float kind : TEXCOORD2;
};
struct PSIn {
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
    float opacity : TEXCOORD1;
    float kind : TEXCOORD2;
};
PSIn VSMain(VSIn input) {
    PSIn output;
    output.position = float4(input.position.x / viewportSize.x * 2.0 - 1.0,
                             1.0 - input.position.y / viewportSize.y * 2.0, 0.0, 1.0);
    output.uv = input.uv;
    output.opacity = input.opacity;
    output.kind = input.kind;
    return output;
}
float4 PSMain(PSIn input) : SV_TARGET {
    float coverage;
    float hot;
    if (input.kind < 0.5) {
        float d = abs(input.uv.y);
        float width = 1.0 / (1.0 + 2.2 * glowIntensity);
        float body = 1.0 - smoothstep(width * 0.45, width, d);
        hot = 1.0 - smoothstep(0.0, width * 0.33, d);
        float halo = pow(saturate(1.0 - d), 2.0) * glowIntensity * 0.38;
        coverage = saturate(body * 0.72 + halo);
    } else {
        float2 p = abs(input.uv);
        float r = length(p);
        float halo = pow(saturate(1.0 - r), 2.0) * (0.35 + 0.22 * glowIntensity) * glowEnabled;
        float cross = (pow(saturate(1.0 - p.x), 9.0) * pow(saturate(1.0 - p.y), 2.0) +
                       pow(saturate(1.0 - p.y), 9.0) * pow(saturate(1.0 - p.x), 2.0)) * 0.55;
        hot = pow(saturate(1.0 - r * 2.3), 2.0);
        coverage = saturate(halo + cross + hot);
    }
    float3 color = lerp(primaryColor.rgb, coreColor.rgb, saturate(hot));
    // The output is straight RGB. The blend state multiplies it by source alpha,
    // and accumulates alpha separately, producing a premultiplied swap-chain pixel.
    return float4(color, saturate(coverage * input.opacity));
}
)HLSL";
}  // namespace ct
