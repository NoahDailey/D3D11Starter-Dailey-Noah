#include "ShaderInclude.hlsli"

// Identify the constant buffer of external data
// on the GPU to the Vertex Shader
cbuffer ExternalData : register(b0)
{
    float4x4 ViewMatrix; // A camera view matrix
    float4x4 ProjectionMatrix; // A camera projection matrix
}

VertexToPixel_Sky main(VertexShaderInput input)
{
    // Set up output struct
    VertexToPixel_Sky output;
    
    float4x4 viewNoTranslation = ViewMatrix;
    viewNoTranslation._14 = 0;
    viewNoTranslation._24 = 0;
    viewNoTranslation._34 = 0;
    
    /* CONTINUE SKYBOX IMPLEMENTATION FROM PAGE 6 */
    matrix viewProj = mul(ProjectionMatrix, viewNoTranslation);
    output.position = mul(viewProj, float4(input.localPosition, 1.0f));
    
    output.position.z = output.position.w;
    
    output.sampleDir = input.localPosition;
    
    return output;
}