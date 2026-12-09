cbuffer externalData : register(b0)
{
    int pixelCount;
}

struct VertexToPixel
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
};

Texture2D Pixels : register(t0);
SamplerState ClampSampler : register(s0);

float4 main(VertexToPixel input) : SV_TARGET
{    
    float2 pixelUV = (floor(input.uv * pixelCount) + 0.5) / pixelCount;
    float4 color = Pixels.Sample(ClampSampler, pixelUV);
    return color;
}