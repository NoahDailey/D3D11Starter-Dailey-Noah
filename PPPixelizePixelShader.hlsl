cbuffer externalData : register(b0)
{
    float pixelWidth;
    float pixelHeight;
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
    float4 color = Pixels.Sample(ClampSampler, input.uv);
    
    //if (color.a > threshold)
    //{
    //    color.r = 255 - color.r;
    //    color.g = 255 - color.g;
    //    color.b = 255 - color.b;
    //}
    
    return sin(color * 3.1415926 / 255) * 255;
}