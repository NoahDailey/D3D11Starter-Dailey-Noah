#pragma once
#include "DirectXMath.h"
#include "Lights.h"

#include <vector>

/// <summary>
/// A struct that contains data that will be sent and kept
/// on the GPU for the Vertex Shader
/// </summary>
struct VSExternalData
{
	DirectX::XMFLOAT4X4		World;					// A change in transform
	DirectX::XMFLOAT4X4		ViewMatrix;				// A camera view matrix
	DirectX::XMFLOAT4X4		ProjectionMatrix;		// A camera projection matrix
	DirectX::XMFLOAT4X4		WorldInvTranspose;		// An inverse of the world transform
	DirectX::XMFLOAT4X4		LightViewMatrix;		// A light view matrix
	DirectX::XMFLOAT4X4		LightProjectionMatrix;	// A light projection matrix
};

/// <summary>
/// A struct that contains data that will sent sent and kept
/// on the GPU for the Skybox Vertex Shader
/// </summary>
struct SkyVSData
{
	DirectX::XMFLOAT4X4 ViewMatrix;
	DirectX::XMFLOAT4X4 ProjectionMatrix;
};

/// <summary>
/// A struct that contains data that will be sent and kept
/// on the GPU for the Pixel Shader
/// </summary>
struct PSExternalData
{
	Light					Lights[MAX_NUMBER_LIGHTS];			// A test directional Light

	float					LightsCount;
	DirectX::XMFLOAT3		AmbientColor;		// Ambient color of the pixel

	DirectX::XMFLOAT3		CameraPosition;		// Current position of the camera
	float					padding;

	DirectX::XMFLOAT3		ColorTint;			// A tint color of a pixel
	float					morePadding;

	DirectX::XMFLOAT2		UVScale;
	DirectX::XMFLOAT2		UVOffset;
};

/// <summary>
/// A struct that contains data that will be sent and kept
/// on the GPU for the Blur Post Processing Shader
/// </summary>
struct BlurPSExternalData
{
	int blueRadius;
	float pixelWidth;
	float pixelHeight;
};

struct PixelizePSExternalData
{
	int pixelCountWidth;
	int pixelCountHeight;
};