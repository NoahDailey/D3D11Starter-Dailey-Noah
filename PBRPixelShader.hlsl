#include "ShaderInclude.hlsli"
#include "Lighting.hlsli"

// Identify the constant buffer of external data
// on the GPU to the Vertex Shader
cbuffer ExternalData : register(b0)
{
    Light lights[MAX_NUMBER_LIGHTS];
    
    float1 LightsCount;
    float3 AmbientColor; // Ambient color of the pixel
    
    float3 CameraPosition; // Current position of the camera
    float1 padding;
    
    float3 ColorTint; // A tint color of a pixel
    float1 morepadding;
    
    float2 UVScale;
    float2 UVOffset;
}

Texture2D Albedo            : register(t0); // "t" registers for textures
Texture2D NormalMap         : register(t1);
Texture2D RoughnessMap      : register(t2);
Texture2D MetalnessMap      : register(t3);
Texture2D ShadowMap         : register(t4);
SamplerState BasicSampler   : register(s0); // "s" registers for samplers
SamplerComparisonState ShadowSampler : register(s1);

// --------------------------------------------------------
// The entry point (main method) for our pixel shader
// 
// - Input is the data coming down the pipeline (defined by the struct)
// - Output is a single color (float4)
// - Has a special semantic (SV_TARGET), which means 
//    "put the output of this into the current render target"
// - Named "main" because that's the default the shader compiler looks for
// --------------------------------------------------------
float4 main(VertexToPixel input) : SV_TARGET
{    
    // Determine the proper normal and tangent values
    input.normal = normalize(input.normal);
    input.tangent = normalize(input.tangent - dot(input.tangent, input.normal) * input.normal);
    
    // Set the uv scale and offset appropriately for textures
    input.uv = input.uv * UVScale + UVOffset;
    
    // Determine the surface and texture color of the pixel
    float3 surfaceColor = Albedo.Sample(BasicSampler, input.uv).rgb;
    //surfaceColor *= ColorTint;
    surfaceColor.rgb = pow(surfaceColor.rgb, 2.2f);
    
    // Determine how to get the normal map
    float3 unpackedNormals = NormalMap.Sample(BasicSampler, input.uv).rgb * 2 - 1;
    float3 bitangent = cross(input.tangent, input.normal);
    
    float3x3 TBN = float3x3(input.tangent, bitangent, input.normal);
    float3 finalNormals = mul(unpackedNormals, TBN);
    
    // Get the various map textures
    float roughness = RoughnessMap.Sample(BasicSampler, input.uv).r;
    float metalness = MetalnessMap.Sample(BasicSampler, input.uv).r;
    
    // Specular color
    float3 specularColor = lerp(0.04f, surfaceColor.rgb, metalness);
    
    // Perform the perspective divide (divide by w) ourselves
    //input.shadowMapPos /= input.shadowMapPos.w;
    
    // Convert the normalized device coordinates to UVs for sampling
    //float2 shadowUV = input.shadowMapPos.xy * 0.5f + 0.5f;
    //shadowUV.y = 1.0f - shadowUV.y; // Flip the Y
    
    // Grab the distances we need: light-to-pixel and closest-surface;
    //float distToLight = input.shadowMapPos.z;
    //float distShadowMap = ShadowMap.Sample(BasicSampler, shadowUV).r;
    //if(distShadowMap < distToLight)
    //   return float4(0, 0, 0, 1);
    
    // Get a ratio of comparison results using SampleCmpLevelZero()
    //float shadowAmount = ShadowMap.SampleCmpLevelZero(
        //ShadowSampler,
        //shadowUV,
        //distToLight);
        
    // Lighting calculations
    // Value to be used as the final color applied to the material
    float3 finalColor = float3(0, 0, 0);
    
    // Ambiant term
    float3 ambientTerm = AmbientColor * surfaceColor;
    finalColor += ambientTerm  * (1 - metalness);
    
    // A specular scaling factor might come from a texture (just the red channel)
    float specScale = Albedo.Sample(BasicSampler, input.uv).r;
    
    // Calculate the lighting
    for (int i = 0; i < LightsCount; i++)
    {
        if (lights[i].Type == 0)
        {
            float3 lightResult = DirLightPBR(lights[i], finalNormals, CameraPosition, input.worldPosiiton,
                surfaceColor, specularColor, roughness, metalness);
            
            // If this is the first light, apply the shadowing result
            if (i == 0)
            {
            //    lightResult *= shadowAmount;
            }
            
            // Add the light's result to the total light for this pixel
            finalColor += lightResult;
        }
        
        if (lights[i].Type == 1)
        {
            finalColor += PointLight(lights[i], finalNormals, surfaceColor, CameraPosition,
                input.worldPosiiton, specScale);
        }
        
        if (lights[i].Type == 2)
        {
            finalColor += SpotLight(lights[i], finalNormals, surfaceColor, CameraPosition,
                input.worldPosiiton, specScale);

        }
    }
    
    // Calculate the required gamma adjustment for the lighting
    float3 gammaAdjustedColor = pow(finalColor, 1.0f / 2.2f);
    
    return float4(gammaAdjustedColor, 1);
}