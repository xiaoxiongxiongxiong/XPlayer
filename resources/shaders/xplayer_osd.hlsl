// ==========================================
// 公共结构体定义
// ==========================================
struct VS_INPUT {
    float2 pos : POSITION;
    float2 uv  : TEXCOORD;
};

struct VS_OUTPUT {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD;
};

// ==========================================
// 顶点着色器 (Vertex Shader)
// ==========================================
VS_OUTPUT VSMain(VS_INPUT input) {
    VS_OUTPUT output;
    output.pos = float4(input.pos, 0.0f, 1.0f);
    output.uv = input.uv;
    return output;
}

// ==========================================
// 像素着色器 (Pixel Shader)
// ==========================================
Texture2D    gTexture : t0;
SamplerState gSampler : s0;

float4 PSMain(float4 pos : SV_POSITION, float2 uv : TEXCOORD) : SV_TARGET{
    return gTexture.Sample(gSampler, uv);
}