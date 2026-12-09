cbuffer externalData : register(b0)
{
    int pixelCountWidth;
    int pixelCountHeight;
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
    float pixelUVX = (floor(input.uv.x * pixelCountWidth) + 0.5) / pixelCountWidth;
    float pixelUVY = (floor(input.uv.y * pixelCountHeight) + 0.5) / pixelCountHeight;
    float2 pixelUV = float2(pixelUVX, pixelUVY);
    float4 color = Pixels.Sample(ClampSampler, pixelUV);
    return color;
}