#ifndef __GGP_SHADER_INCLUDES__ // Each .hlsli file needs a unique identifier
#define __GGP_SHADER_INCLUDES__

// ALL of your code pieces (structs, functions, etc.) go here!

// Struct representing a single vertex worth of data
// - This should match the vertex definition in our C++ code
// - By "match", I mean the size, order and number of members
// - The name of the struct itself is unimportant, but should be descriptive
// - Each variable must have a semantic, which defines its usage
struct VertexShaderInput
{
    float3 localPosition    : POSITION; // XYZ position
    float2 uv               : TEXCOORD; // RG uv
    float3 normal           : NORMAL; // RGB normal
    float3 tangent          : TANGENT; // A line across teh vertex
};

// Struct representing the data we expect to receive from earlier pipeline stages
// - Should match the output of our corresponding vertex shader
// - The name of the struct itself is unimportant
// - The variable names don't have to match other shaders (just the semantics)
// - Each variable must have a semantic, which defines its usage
struct VertexToPixel
{
    float4 screenPosition   : SV_POSITION;
    float2 uv               : TEXCOORD;
    float3 normal           : NORMAL;
    float3 worldPosiiton    : POSITION;
    float3 tangent          : TANGENT;
    float4 shadowMapPos     : SHADOW_POSITION;
};

struct VertexToPixel_Sky
{
    float4 position     : SV_POSITION;
    float3 sampleDir    : DIRECITON;
};

#endif