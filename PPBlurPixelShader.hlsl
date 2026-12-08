cbuffer externalData : register(b0)
{
    int blurRadius;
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
    // Track the total color and number of samples
    float3 total = 0;
    int sampleCount = 0;
    
    // Loop through the "box"
    for (int x = -blurRadius; x <= blurRadius; x++)
    {
        for (int y = -blurRadius; y <= blurRadius; y++)
        {
            // Calculate the UV for this sample
            float2 uv = input.uv;
            uv.x += x * pixelWidth;
            uv.y += y * pixelHeight;
            
            // Add this color to the running total
            total += Pixels.Sample(ClampSampler, uv).rgb;
            sampleCount++;
        }
    }
    
    // Return the average
    return float4(total / sampleCount, 1);
}