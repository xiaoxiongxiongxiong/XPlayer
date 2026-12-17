struct VS_OUTPUT {
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD;
};

// 顶点着色器入口点：VSMain
VS_OUTPUT VSMain(uint id : SV_VertexID) {
    VS_OUTPUT output;
    output.uv = float2((id << 1) & 2, id & 2);
    output.pos = float4(output.uv * float2(2, -2) + float2(-1, 1), 0, 1);
    return output;
}

Texture2D<float> YTex : register(t0);
Texture2D<float2> UVTex : register(t1);
SamplerState sam : register(s0);

// 像素着色器入口点：PSMain
float4 PSMain(VS_OUTPUT input) : SV_Target {
    float y = YTex.Sample(sam, input.uv).r;
    float2 uv = UVTex.Sample(sam, input.uv).rg;
    
    y = (y - 16.0/255.0) * (255.0/219.0);
    float u = (uv.x - 16.0/255.0) * (255.0/224.0) - 0.5;
    float v = (uv.y - 16.0/255.0) * (255.0/224.0) - 0.5;
    
    float r = y + 1.5748 * v;
    float g = y - 0.1873 * u - 0.4681 * v;
    float b = y + 1.8556 * u;
    
    return float4(saturate(float3(r, g, b)), 1.0);
}