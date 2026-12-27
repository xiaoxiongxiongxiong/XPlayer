// HLSL 像素着色器示例
Texture2DArray<float> texY : register(t0);  // 对应 R16_UNORM，在 Shader 中读作 float
Texture2DArray<float2> texUV : register(t1); // 对应 R16G16_UNORM，在 Shader 中读作 float2
SamplerState samLinear : register(s0);

struct PSInput {
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD;
};

float4 PSMain(PSInput input) : SV_TARGET {
    // 采样 Y 和 UV (由于是 UNORM，返回值已经是 0.0 ~ 1.0)
    float y = texY.Sample(samLinear, float3(input.uv, 0)).r;
    float2 uv = texUV.Sample(samLinear, float3(input.uv, 1)).rg;
    float u = uv.r;
    float v = uv.g;

    // ★ P010 (10-bit) 的 YUV 转 RGB 转换 (BT.709 Studio Range)
    // 10-bit 下，Y 的有效范围是 64 到 940 (归一化后约为 0.0625 到 0.918)
    // UV 的中心点是 512 (归一化后为 0.5)
    
    // 减去偏移并缩放
    y = (y * 1023.0 - 64.0) / 876.0; // 876 = 940 - 64
    u = (u * 1023.0 - 512.0) / 896.0; // 896 = 2 * (512 - 16)
    v = (v * 1023.0 - 512.0) / 896.0;

    // BT.709 矩阵
    float r = y + 1.5748 * v;
    float g = y - 0.1873 * u - 0.4681 * v;
    float b = y + 1.8556 * u;

    // 钳制到 0-1 范围并输出
    return float4(saturate(float3(r, g, b)), 1.0f);
}