#include "Game.h"
#include "Graphics.h"
#include "Vertex.h"
#include "Input.h"
#include "PathHelpers.h"
#include "Window.h"
#include "BufferStructs.h"

// Add the ImGui header files
#include "ImGUI/imgui.h"
#include "ImGUI/imgui_impl_dx11.h"
#include "ImGUI/imgui_impl_win32.h"

// Needed for a helper function to load pre-compiled shader files
#pragma comment(lib, "d3dcompiler.lib")
#include <d3dcompiler.h>
#include <WICTextureLoader.h>

// For the DirectX Math library
using namespace DirectX;

// --------------------------------------------------------
// The constructor is called after the window and graphics API
// are initialized but before the game loop begins
// --------------------------------------------------------
Game::Game()
{
	// Initialize all variables
	backgroundColor = { 0.4f, 0.6f, 0.75f, 1.0f };
	demoVisible = false;
	menuStyle = 1;
	colorTints.push_back({ 1.0f,1.0f,1.0f,1.0f });
	colorTints.push_back({ 1.0f, 0.0f, 0.0f, 1.0f});
	colorTints.push_back({ 0.0f, 1.0f, 0.0f, 1.0f });
	colorTints.push_back({ 0.0f, 0.0f, 1.0f, 1.0f });
	offset = { 1.0f, 0.0f, 0.0f };
	shadowMapResolution = 1024;
	lightProjectionSize = 10.0f; // Tweak as needed for my scene
	drawSkybox = true;
	postProcessing = false;
	postProcessEffect = 0;
	blurEffect = true;
	blurDistance = 0;
	pixelizeEffect = false;
	pixelCountWidth = Window::Width();
	pixelCountHeight = Window::Height();

	// Helper methods for loading shaders, creating some basic
	// geometry to draw and some simple camera matrices.
	//  - You'll be expanding and/or replacing these later
	LoadShadersAndCreateGeometry();
	
	// Tell the input assembler (IA) stage of the pipeline what kind of
	// geometric primitives (points, lines or triangles) we want to draw.  
	// Essentially: "What kind of shape should the GPU draw with our vertices?"
	Graphics::Context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	// Ensure the pipeline knows how to interpret all the numbers stored in
	// the vertex buffer. For this course, all of your vertices will probably
	// have the same layout, so we can just set this once at startup.
	D3D11_INPUT_ELEMENT_DESC inputElements[4] = {};

	// Set up the first element - a position, which is 3 float values
	inputElements[0].Format = DXGI_FORMAT_R32G32B32_FLOAT;				// Most formats are described as color channels; really it just means "Three 32-bit floats"
	inputElements[0].SemanticName = "POSITION";							// This is "POSITION" - needs to match the semantics in our vertex shader input!
	inputElements[0].AlignedByteOffset = D3D11_APPEND_ALIGNED_ELEMENT;	// How far into the vertex is this?  Assume it's after the previous element

	// Set up the second element - uv values, which is 2 more float values
	inputElements[1].Format = DXGI_FORMAT_R32G32_FLOAT;					// 2x 32-bit floats
	inputElements[1].SemanticName = "TEXCOORD";							// Match our vertex shader input!
	inputElements[1].AlignedByteOffset = D3D11_APPEND_ALIGNED_ELEMENT;	// After the previous element

	// Set up the third element - normal values, which is 3 more float values
	inputElements[2].Format = DXGI_FORMAT_R32G32B32_FLOAT;				// 3x 32-bit floats
	inputElements[2].SemanticName = "NORMAL";							// Match our vertex shader input!
	inputElements[2].AlignedByteOffset = D3D11_APPEND_ALIGNED_ELEMENT;	// After the previous element

	// Set up the fourth element - a tangent, which is 3 more float values
	inputElements[3].Format = DXGI_FORMAT_R32G32B32_FLOAT;				// 3x 32-bit floats
	inputElements[3].SemanticName = "TANGENT";							// Match our vertex shader input!
	inputElements[3].AlignedByteOffset = D3D11_APPEND_ALIGNED_ELEMENT;	// After the previous element

	// Create the input layout, verifying our description against actual shader code
	ID3DBlob* vertexShaderBlob;
	D3DReadFileToBlob(FixPath(L"VertexShader.cso").c_str(), &vertexShaderBlob);
	Graphics::Device->CreateInputLayout(
		inputElements,							// An array of descriptions
		4,										// How many elements in that array?
		vertexShaderBlob->GetBufferPointer(),	// Pointer to the code of a shader that uses this layout
		vertexShaderBlob->GetBufferSize(),		// Size of the shader code that uses this layout
		inputLayout.GetAddressOf());			// Address of the resulting ID3D11InputLayout pointer

	Graphics::Context->IASetInputLayout(inputLayout.Get());

	// Create the Ring Constant Buffer for easier use 
	// Grab the Direct3D 11.1 version of the context for later
	Graphics::Context->QueryInterface<ID3D11DeviceContext1>(Context1.GetAddressOf());
	cbHeapOffsetInBytes = 0;
	cbHeapSizeInBytes = 1000 * 256; // More than enough for now
	// Ensure 256-byte alignment in the event the above calculation changes!
	cbHeapSizeInBytes = (cbHeapSizeInBytes + 255) / 256 * 256;

	// Create the actual ring buffer
	D3D11_BUFFER_DESC cbHeapDesc{};
	cbHeapDesc.Usage = D3D11_USAGE_DYNAMIC;
	cbHeapDesc.ByteWidth = cbHeapSizeInBytes;
	cbHeapDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	cbHeapDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	cbHeapDesc.MiscFlags = 0;
	cbHeapDesc.StructureByteStride = 0;

	Graphics::Device->CreateBuffer(&cbHeapDesc, 0, ConstantBufferHeap.GetAddressOf());

	// Initialize ImGui itself & platform/renderer backends
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGui_ImplWin32_Init(Window::Handle());
	ImGui_ImplDX11_Init(Graphics::Device.Get(), Graphics::Context.Get());
	ImGui::StyleColorsDark();

	// Initialize the Camera
	cameras.push_back(std::make_shared<Camera>(Window::AspectRatio(), XMFLOAT3(0.0f, +2.0f, -20.0f),
		45 * (XM_PI / 180), 0.01f, 100.0f, 5.0f, 5.0f));
	cameras.push_back(std::make_shared<Camera>(Window::AspectRatio(), XMFLOAT3(-0.5f, 0.0f, -10.0f),
		90 * (XM_PI / 180), 0.01f, 100.0f, 5.0f, 5.0f));
	activeCamera = 0;

	// Create Shadow Map Data
	CreateShadowResources();

	// Sampler state for post processing
	D3D11_SAMPLER_DESC ppSampDesc = {};
	ppSampDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
	ppSampDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
	ppSampDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	ppSampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
	ppSampDesc.MaxLOD = D3D11_FLOAT32_MAX;
	Graphics::Device->CreateSamplerState(&ppSampDesc, ppSampler.GetAddressOf());

	// Post Processing setup call
	UpdatePostProcessResources();
}

// --------------------------------------------------------
// Clean up memory or objects created by this class
// 
// Note: Using smart pointers means there probably won't
//       be much to manually clean up here!
// --------------------------------------------------------
Game::~Game()
{
	// ImGui clean up
	ImGui_ImplDX11_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();
}

void Game::CreateShadowResources()
{
	D3D11_TEXTURE2D_DESC shadowDesc = {};
	shadowDesc.Width = shadowMapResolution; // Ideally a power of 2 (like 1024)
	shadowDesc.Height = shadowMapResolution; // Ideally a power of 2 (like 1024)
	shadowDesc.ArraySize = 1;
	shadowDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
	shadowDesc.CPUAccessFlags = 0;
	shadowDesc.Format = DXGI_FORMAT_R32_TYPELESS;
	shadowDesc.MipLevels = 1;
	shadowDesc.MiscFlags = 0;
	shadowDesc.SampleDesc.Count = 1;
	shadowDesc.SampleDesc.Quality = 0;
	shadowDesc.Usage = D3D11_USAGE_DEFAULT;
	Microsoft::WRL::ComPtr<ID3D11Texture2D> shadowTexture;
	Graphics::Device->CreateTexture2D(&shadowDesc, 0, shadowTexture.GetAddressOf());

	// Create the depth/stencil view
	D3D11_DEPTH_STENCIL_VIEW_DESC shadowDSDesc = {};
	shadowDSDesc.Format = DXGI_FORMAT_D32_FLOAT;
	shadowDSDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	shadowDSDesc.Texture2D.MipSlice = 0;
	Graphics::Device->CreateDepthStencilView(shadowTexture.Get(), &shadowDSDesc, shadowDSV.GetAddressOf());

	// Create the SRV for the shadow map
	D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
	srvDesc.Format = DXGI_FORMAT_R32_FLOAT;
	srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Texture2D.MipLevels = 1;
	srvDesc.Texture2D.MostDetailedMip = 0;
	Graphics::Device->CreateShaderResourceView(shadowTexture.Get(), &srvDesc, shadowSRV.GetAddressOf());

	D3D11_SAMPLER_DESC shadowSampDesc = {};
	shadowSampDesc.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_MIP_LINEAR;
	shadowSampDesc.ComparisonFunc = D3D11_COMPARISON_LESS;
	shadowSampDesc.AddressU = D3D11_TEXTURE_ADDRESS_BORDER;
	shadowSampDesc.AddressV = D3D11_TEXTURE_ADDRESS_BORDER;
	shadowSampDesc.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
	shadowSampDesc.BorderColor[0] = 1.0f; // Only need the first component
	Graphics::Device->CreateSamplerState(&shadowSampDesc, shadowSampler.GetAddressOf());

	D3D11_RASTERIZER_DESC shadowRastDesc = {};
	shadowRastDesc.FillMode = D3D11_FILL_SOLID;
	shadowRastDesc.CullMode = D3D11_CULL_BACK;
	shadowRastDesc.DepthClipEnable = false; // Keep out-of-frustum objects!
	shadowRastDesc.DepthBias = 1000; // Min. precision units, now world units!
	shadowRastDesc.DepthBiasClamp = 0.0f;
	shadowRastDesc.SlopeScaledDepthBias = 1.0f; // Bias more based on slope
	Graphics::Device->CreateRasterizerState(&shadowRastDesc, &shadowRasterizer);

	// Create the light view matrix
	XMMATRIX lightView = XMMatrixLookToLH(
		-XMLoadFloat3(&lights[0].Direction) * 20,
		XMLoadFloat3(&lights[0].Direction),
		XMVectorSet(0, 1, 0, 0));
	XMStoreFloat4x4(&lightViewMatrix, lightView);

	// Create the light projection matrix
	XMMATRIX lightProjection = XMMatrixOrthographicLH(
		lightProjectionSize,
		lightProjectionSize,
		0.1f,
		100.0f);
	XMStoreFloat4x4(&lightProjectionMatrix, lightProjection);
}

void Game::UpdatePostProcessResources()
{
	// Reset the old resources
	ppRTV.Reset();
	ppSRV.Reset();

	// Describe the texture we're creating
	D3D11_TEXTURE2D_DESC textureDesc = {};
	textureDesc.Width = Window::Width();
	textureDesc.Height = Window::Height();
	textureDesc.ArraySize = 1;
	textureDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
	textureDesc.CPUAccessFlags = 0;
	textureDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	textureDesc.MipLevels = 1;
	textureDesc.MiscFlags = 0;
	textureDesc.SampleDesc.Count = 1;
	textureDesc.SampleDesc.Quality = 0;
	textureDesc.Usage = D3D11_USAGE_DEFAULT;

	// Create the resource (no need to track it after the views are created below)
	Microsoft::WRL::ComPtr<ID3D11Texture2D> ppTexture;
	Graphics::Device->CreateTexture2D(&textureDesc, 0, ppTexture.GetAddressOf());

	// Create the Render Target View
	D3D11_RENDER_TARGET_VIEW_DESC rtvDesc = {};
	rtvDesc.Format = textureDesc.Format;
	rtvDesc.Texture2D.MipSlice = 0;
	rtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
	Graphics::Device->CreateRenderTargetView(ppTexture.Get(), &rtvDesc, ppRTV.GetAddressOf());

	// Create the Shader Resource View
	// By passing it a null description for the SRV, we
	// get a "default" SRV that has access to the entire resource
	Graphics::Device->CreateShaderResourceView(ppTexture.Get(), 0, ppSRV.ReleaseAndGetAddressOf());
}

// --------------------------------------------------------
// // Loads shaders from compiled shader object (.cso) files
// and also created the Input Layout that describes our 
// vertex data to the rendering pipeline. 
// - Input Layout creation is done here because it must 
//    be verified against vertex shader byte code
// - We'll have that byte code already loaded below
// 
// Creates the geometry we're going to draw
// --------------------------------------------------------
void Game::LoadShadersAndCreateGeometry()
{	
	// Load Shaders
	{
		// Load the Vertex Shaders via a helper method
		vertexShader = LoadVertexShader(FixPath(L"VertexShader.cso").c_str());
		skyVertexShader = LoadVertexShader(FixPath(L"SkyVertexShader.cso").c_str());
		shadowVS = LoadVertexShader(FixPath(L"ShadowVertexShader.cso").c_str());
		ppVS = LoadVertexShader(FixPath(L"FullscreenVertexShader.cso").c_str());

		// Load the Pixel Shaders via a helper method to make it easier
		pixelShader = LoadPixelShader(FixPath(L"PixelShader.cso").c_str());
		pixelShaderUV = LoadPixelShader(FixPath(L"DebugUVsPS.cso").c_str());
		pixelShaderNormal = LoadPixelShader(FixPath(L"DebugNormalsPS.cso").c_str());
		pixelShaderCustom = LoadPixelShader(FixPath(L"CustomPS.cso").c_str());
		pixelShaderCombinedTexture = LoadPixelShader(FixPath(L"CombinedTexturePS.cso").c_str());
		skyPixelShader = LoadPixelShader(FixPath(L"SkyPixelShader.cso").c_str());
		pixelShaderPBR = LoadPixelShader(FixPath(L"PBRPixelShader.cso").c_str());
		defaultPPPS = LoadPixelShader(FixPath(L"PPDefaultPixelShader.cso").c_str());
		blurPS = LoadPixelShader(FixPath(L"PPBlurPixelShader.cso").c_str());
		pixelizePS = LoadPixelShader(FixPath(L"PPPixelizePixelShader.cso").c_str());
	}

	// Create Geometry
	{
		// Create a sampler state
		Microsoft::WRL::ComPtr<ID3D11SamplerState> samplerState;
		D3D11_SAMPLER_DESC ssDesc{};
		ssDesc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
		ssDesc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
		ssDesc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
		ssDesc.Filter = D3D11_FILTER_ANISOTROPIC;
		ssDesc.MaxAnisotropy = 16;
		ssDesc.MaxLOD = D3D11_FLOAT32_MAX;
		//ssDesc.MipLODBias = 15;

		Graphics::Device->CreateSamplerState(&ssDesc, samplerState.GetAddressOf());

		// Try to load in a texture
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> bronzeA, bronzeN, bronzeR, bronzeM;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> cobbleA, cobbleN, cobbleR, cobbleM;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> floorA, floorN, floorR, floorM;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> paintA, paintN, paintR, paintM;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> roughA, roughN, roughR, roughM;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> scratchA, scratchN, scratchR, scratchM;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> woodA, woodN, woodR, woodM;

		// Create the textures
		{
			// Bronze
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/bronze_albedo.png").c_str(), 0, bronzeA.GetAddressOf());
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/bronze_normals.png").c_str(), 0, bronzeN.GetAddressOf());
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/bronze_roughness.png").c_str(), 0, bronzeR.GetAddressOf());
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/bronze_metal.png").c_str(), 0, bronzeM.GetAddressOf());

			// Cobblestone
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/cobblestone_albedo.png").c_str(), 0, cobbleA.GetAddressOf());
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/cobblestone_normals.png").c_str(), 0, cobbleN.GetAddressOf());
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/cobblestone_roughness.png").c_str(), 0, cobbleR.GetAddressOf());
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/cobblestone_metal.png").c_str(), 0, cobbleM.GetAddressOf());

			// Floor
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/floor_albedo.png").c_str(), 0, floorA.GetAddressOf());
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/floor_normals.png").c_str(), 0, floorN.GetAddressOf());
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/floor_roughness.png").c_str(), 0, floorR.GetAddressOf());
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/floor_metal.png").c_str(), 0, floorM.GetAddressOf());

			// Paint
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/paint_albedo.png").c_str(), 0, paintA.GetAddressOf());
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/paint_normals.png").c_str(), 0, paintN.GetAddressOf());
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/paint_roughness.png").c_str(), 0, paintR.GetAddressOf());
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/paint_metal.png").c_str(), 0, paintM.GetAddressOf());

			// Rough
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/rough_albedo.png").c_str(), 0, roughA.GetAddressOf());
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/rough_normals.png").c_str(), 0, roughN.GetAddressOf());
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/rough_roughness.png").c_str(), 0, roughR.GetAddressOf());
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/rough_metal.png").c_str(), 0, roughM.GetAddressOf());

			// Scratched
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/scratched_albedo.png").c_str(), 0, scratchA.GetAddressOf());
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/scratched_normals.png").c_str(), 0, scratchN.GetAddressOf());
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/scratched_roughness.png").c_str(), 0, scratchR.GetAddressOf());
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/scratched_metal.png").c_str(), 0, scratchM.GetAddressOf());

			// Wood
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/wood_albedo.png").c_str(), 0, woodA.GetAddressOf());
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/wood_normals.png").c_str(), 0, woodN.GetAddressOf());
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/wood_roughness.png").c_str(), 0, woodR.GetAddressOf());
			CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Images/wood_metal.png").c_str(), 0, woodM.GetAddressOf());
		}

		// Create the materials that we will be using
		std::shared_ptr<Material> bronze = std::make_shared<Material>("Bronze", colorTints[0], vertexShader, pixelShaderPBR, XMFLOAT2(2,2), XMFLOAT2(0.75,0.));
		std::shared_ptr<Material> cobblestone = std::make_shared<Material>("Cobblestone", colorTints[0], vertexShader, pixelShaderPBR, XMFLOAT2(2, 2), XMFLOAT2(0.75, 0.));
		std::shared_ptr<Material> floor = std::make_shared<Material>("Floor", colorTints[0], vertexShader, pixelShaderPBR, XMFLOAT2(2, 2), XMFLOAT2(0.75, 0.));
		std::shared_ptr<Material> paint = std::make_shared<Material>("Paint", colorTints[0], vertexShader, pixelShaderPBR, XMFLOAT2(2, 2), XMFLOAT2(0.75, 0.));
		std::shared_ptr<Material> rough = std::make_shared<Material>("Rough", colorTints[0], vertexShader, pixelShaderPBR, XMFLOAT2(2, 2), XMFLOAT2(0.75, 0.));
		std::shared_ptr<Material> scratched = std::make_shared<Material>("Scratched", colorTints[0], vertexShader, pixelShaderPBR, XMFLOAT2(2, 2), XMFLOAT2(0.75, 0.));
		std::shared_ptr<Material> wood = std::make_shared<Material>("Wood", colorTints[0], vertexShader, pixelShaderPBR, XMFLOAT2(2, 2), XMFLOAT2(0.75, 0.));

		// Add sampler states and texture files
		{
			// Bronze
			bronze->AddTextureSRV(0, bronzeA);
			bronze->AddTextureSRV(1, bronzeN);
			bronze->AddTextureSRV(2, bronzeR);
			bronze->AddTextureSRV(3, bronzeM);
			bronze->AddSampler(0, samplerState);

			// Cobblestone
			cobblestone->AddTextureSRV(0, cobbleA);
			cobblestone->AddTextureSRV(1, cobbleN);
			cobblestone->AddTextureSRV(2, cobbleR);
			cobblestone->AddTextureSRV(3, cobbleM);
			cobblestone->AddSampler(0, samplerState);

			// Floor
			floor->AddTextureSRV(0, floorA);
			floor->AddTextureSRV(1, floorN);
			floor->AddTextureSRV(2, floorR);
			floor->AddTextureSRV(3, floorM);
			floor->AddSampler(0, samplerState);

			// Paint
			paint->AddTextureSRV(0, paintA);
			paint->AddTextureSRV(1, paintN);
			paint->AddTextureSRV(2, paintR);
			paint->AddTextureSRV(3, paintM);
			paint->AddSampler(0, samplerState);

			// Rough
			rough->AddTextureSRV(0, roughA);
			rough->AddTextureSRV(1, roughN);
			rough->AddTextureSRV(2, roughR);
			rough->AddTextureSRV(3, roughM);
			rough->AddSampler(0, samplerState);

			// Scratched
			scratched->AddTextureSRV(0, scratchA);
			scratched->AddTextureSRV(1, scratchN);
			scratched->AddTextureSRV(2, scratchR);
			scratched->AddTextureSRV(3, scratchM);
			scratched->AddSampler(0, samplerState);

			// Wood
			wood->AddTextureSRV(0, woodA);
			wood->AddTextureSRV(1, woodN);
			wood->AddTextureSRV(2, woodR);
			wood->AddTextureSRV(3, woodM);
			wood->AddSampler(0, samplerState);
		}

		materials.insert(materials.end(), { bronze, cobblestone, floor, paint, rough, scratched, wood });

		// Create the various meshes that we need
		std::shared_ptr<Mesh> cube = std::make_shared<Mesh>(FixPath("../../Assets/Meshes/cube.obj").c_str());
		std::shared_ptr<Mesh> sphere = std::make_shared<Mesh>(FixPath("../../Assets/Meshes/sphere.obj").c_str());
		//std::shared_ptr<Mesh> cylinder = std::make_shared<Mesh>(FixPath("../../Assets/Meshes/cylinder.obj").c_str());
		std::shared_ptr<Mesh> helix = std::make_shared<Mesh>(FixPath("../../Assets/Meshes/helix.obj").c_str());
		//std::shared_ptr<Mesh> torus = std::make_shared<Mesh>(FixPath("../../Assets/Meshes/torus.obj").c_str());
		//std::shared_ptr<Mesh> quad = std::make_shared<Mesh>(FixPath("../../Assets/Meshes/quad.obj").c_str());
		//std::shared_ptr<Mesh> quadDoubleSided = std::make_shared<Mesh>(FixPath("../../Assets/Meshes/quad_double_sided.obj").c_str());

		//meshes.insert(meshes.end(), { cube, sphere, cylinder, helix, torus, quad, quadDoubleSided });
		meshes.insert(meshes.end(), { cube, sphere, helix });

		// Create the skybox from the made data
		skybox = std::make_shared<Sky>(samplerState, cube, skyPixelShader, skyVertexShader,
			FixPath(L"../../Assets/Images/right.png").c_str(), FixPath(L"../../Assets/Images/left.png").c_str(),
			FixPath(L"../../Assets/Images/up.png").c_str(), FixPath(L"../../Assets/Images/down.png").c_str(),
			FixPath(L"../../Assets/Images/front.png").c_str(), FixPath(L"../../Assets/Images/back.png").c_str());

		// Create the gameObjects
		// push back all of the premade and adjusted gameEntities
		gameObjects.push_back(std::make_shared<GameEntities>("Scratched Sphere", sphere, scratched));
		gameObjects.push_back(std::make_shared<GameEntities>("Paint Helix", helix, paint));
		gameObjects.push_back(std::make_shared<GameEntities>("Cobblestone Cube", cube, cobblestone));
		gameObjects.push_back(std::make_shared<GameEntities>("Wood Cube", cube, wood));

		// Adjust positions
		gameObjects[0]->GetTransform()->MoveAbsolute(-3.0f, 0.0f, 0.0f);
		gameObjects[2]->GetTransform()->MoveAbsolute(+3.0f, 0.0f, 0.0f);
		gameObjects[3]->GetTransform()->MoveAbsolute(0.0f, -3.5f, 0.0f);
		gameObjects[3]->GetTransform()->SetScale(20.0f, 1.0f, 20.0f);

		// Lighting variable initialization
		ambientColor = XMFLOAT3(0.1f, 0.15f, 0.18f);

		// Create the 5 lights that we want to have
		Light directionalLight1 = {};
		directionalLight1.Type = 0;
		directionalLight1.Direction = XMFLOAT3(0.0f, -1.0f, 1.0f);
		directionalLight1.Color = XMFLOAT3(1.0f, 1.0f, 1.0f);
		directionalLight1.Intensity = 1.0f;

		lights.push_back(directionalLight1);
	}
}

// Get the ImGui library all the information that it needs to be created
void Game::ImGuiCreate(float deltaTime)
{
	// Feed fresh data to ImGui
	ImGuiIO& io = ImGui::GetIO();
	io.DeltaTime = deltaTime;
	io.DisplaySize.x = (float)Window::Width();
	io.DisplaySize.y = (float)Window::Height();

	// Reset the frame
	ImGui_ImplDX11_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();

	// Determine new input capture 
	Input::SetKeyboardCapture(io.WantCaptureKeyboard);
	Input::SetMouseCapture(io.WantCaptureMouse);

	// Create a custom ImGui Debug menu
	ImGui::Begin("Inspector Menu");
	{
		// Create a header for the Debuggin options
		if (ImGui::CollapsingHeader("Debuging")) {
			// Framerate Tracking
			// Replace the %f with the next parameter, and format as a float
			ImGui::Text("Framerate: %f fps", ImGui::GetIO().Framerate);

			// Window Size
			// Replace each %d with the next parameter, and format as decimal integers
			// The "x" will be printed as-is between the numbers, like so: 800x600
			ImGui::Text("Window Resolution: %dx%d", Window::Width(), Window::Height());

			// Color Picker for selecting different colors for the background
			ImGui::ColorEdit4("Background Color", &backgroundColor.x);

			// Button for displaying the demo menu when true
			if (ImGui::Button("Show Demo Window"))
				demoVisible = !demoVisible;

			if (demoVisible)
				ImGui::ShowDemoWindow();

			// Unique Element 1: A Button that when pressed changes the menu style
			if (ImGui::Button("Change Style"))
			{
				if (menuStyle == 3) {
					menuStyle = 1;
				}
				else {
					menuStyle++;
				}
			}

			switch (menuStyle) {
			case 1:
				ImGui::StyleColorsDark();
				break;
			case 2:
				ImGui::StyleColorsLight();
				break;
			case 3:
				ImGui::StyleColorsClassic();
				break;
			default:
				ImGui::StyleColorsDark();
			}
		}

		// Create a collapsing header for the purpose of viewing Mesh information
		if (ImGui::CollapsingHeader("3D Mesh Details")) {
			// Display the information for each individual mesh
			unsigned int index = 0;
			for (std::shared_ptr<GameEntities> entity : gameObjects) {
				ImGui::PushID(index);
				std::shared_ptr<Mesh> entityMesh = entity->GetMesh();
				if (ImGui::TreeNode(entity->GetName())) {
					ImGui::Text("Triangles: %i", (entityMesh->GetIndexCount() / 3));
					ImGui::Text("Vertices: %i", entityMesh->GetVertexCount());
					ImGui::Text("Indices: %i", entityMesh->GetIndexCount());
					ImGui::TreePop();
				}
				ImGui::PopID();
			}
		}

		// Create a collapsing header for the purpose of viewing Mesh information
		if (ImGui::CollapsingHeader("Entity Transforms")) {
			// Display the information for each individual mesh
			unsigned int index = 1;
			for (std::shared_ptr<GameEntities> entity : gameObjects) {
				ImGui::PushID(index);
				if (ImGui::TreeNode(entity->GetName())) {
					// Get access to the required information
					XMFLOAT3 tempPosition = entity->GetTransform()->GetPosition();
					XMFLOAT3 tempRotation = entity->GetTransform()->GetPitchYawRoll();
					XMFLOAT3 tempScale = entity->GetTransform()->GetScale();
					// Create the proper dials for those values
					ImGui::DragFloat3("Position", &tempPosition.x, 0.01f);
					ImGui::DragFloat3("Rotation(Radians)", &tempRotation.x, 0.01f);
					ImGui::DragFloat3("Scale", &tempScale.x, 0.01f);
					// Set the new values
					entity->GetTransform()->SetPosition(tempPosition);
					entity->GetTransform()->SetRotation(tempRotation);
					entity->GetTransform()->SetScale(tempScale);
					ImGui::TreePop();
				}
				ImGui::PopID();
			}
		}

		// Create a collapsing header for the purpose of viewing Camera Information
		if (ImGui::CollapsingHeader("Cameras")) {
			// Radio Buttons for camera selection
			ImGui::RadioButton("Camera 1", &activeCamera, 0); ImGui::SameLine();
			ImGui::RadioButton("Camera 2", &activeCamera, 1);
			// Add some basic information that can be changed in the debug menu
			XMFLOAT3 tempPosition = cameras[activeCamera]->GetTransform()->GetPosition();
			XMFLOAT3 tempRotation = cameras[activeCamera]->GetTransform()->GetPitchYawRoll();
			ImGui::DragFloat3("Position", &tempPosition.x, 0.01f);
			ImGui::DragFloat3("Rotation(Radians)", &tempRotation.x, 0.01f);
			cameras[activeCamera]->GetTransform()->SetPosition(tempPosition);
			cameras[activeCamera]->GetTransform()->SetRotation(tempRotation);
			// Add some non-changing information to the menu
			ImGui::Text("FOV: %f radians", cameras[activeCamera]->GetFov());
			ImGui::Text("Near Clip Plane: %f", cameras[activeCamera]->GetNearClipPlane());
			ImGui::Text("Far Clip Plane: %f", cameras[activeCamera]->GetFarClipPlane());
		}

		// Create a new menu for Materials and Textures
		if (ImGui::CollapsingHeader("Materials & Textures")) {
			// Display the information for each individual material
			unsigned int index = 0;
			for (auto& material : materials) {
				ImGui::PushID(index);
				if (ImGui::TreeNode(material->GetName())) {
					// Add some basic information that can be changed in the debug menu
					XMFLOAT4 tempColorTint = material->GetColorTint();
					XMFLOAT2 tempUVScale = material->GetUVScale();
					XMFLOAT2 tempUVOffset = material->GetUVOffset();
					ImGui::ColorEdit4("Color Tint", &tempColorTint.x);
					ImGui::DragFloat2("UV Scale", &tempUVScale.x, 0.01f);
					ImGui::DragFloat2("UV Offset", &tempUVOffset.x, 0.01f);
					material->SetColorTint(tempColorTint);
					material->SetUVScale(tempUVScale);
					material->SetUVOffset(tempUVOffset);
					//std::unordered_map<unsigned int, Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>> materialTexture = material->GetTextureSRVs()->Get();
					//ImGui::Image((void*)material->GetTextureSRVs()->Get(), ImVec2(512.0f, 512.0f));
					ImGui::TreePop();
				}
				ImGui::PopID();
			}
		}

		// Create a new menu for Materials and Textures
		if (ImGui::CollapsingHeader("Light Controls")) {
			ImGui::ColorEdit3("Ambient Color", &ambientColor.x);
			// Display the information for each individual light
			unsigned int index = 0;
			for (int i = 0; i < lights.size(); i++) {
				std::string name = "Light " + std::to_string(i + 1);
				const char* treeNodeName = name.c_str();
				ImGui::PushID(index);
				if (ImGui::TreeNode(treeNodeName)) {
					// Add some basic information that can be changed in the debug menu
					XMFLOAT3 tempColor = lights[i].Color;
					float tempIntensity = lights[i].Intensity;
					ImGui::ColorEdit3("Light Color", &tempColor.x);
					ImGui::DragFloat("Light Intensity", &tempIntensity, 0.01f);
					if (lights[i].Type == 0) {
						XMFLOAT3 tempDirection = lights[i].Direction;
						ImGui::DragFloat3("Light Direction", &tempDirection.x, 0.01f);
						lights[i].Direction = tempDirection;
					}
					lights[i].Color = tempColor;
					lights[i].Intensity = tempIntensity;
					ImGui::TreePop();
				}
				ImGui::PopID();
			}
		} 

		if (ImGui::CollapsingHeader("Skybox")) {
			ImGui::Checkbox("Toggle Skybox", &drawSkybox);
		}

		if (ImGui::CollapsingHeader("Shadow Mapping")) {
			ImGui::Image(shadowSRV.Get(), ImVec2(512, 512));
		}

		if (ImGui::CollapsingHeader("Post Processing Settings")) {
			ImGui::Checkbox("Post Processing", &postProcessing);
			ImGui::RadioButton("Blur", &postProcessEffect, 0); ImGui::SameLine();
			ImGui::RadioButton("Pixilization", &postProcessEffect, 1);
			ImGui::SliderInt("Blur Distance", &blurDistance, 0, 50);
			ImGui::SliderInt("Pixel Count Width", &pixelCountWidth, 1, Window::Width());
			ImGui::SliderInt("Pixel Count Height", &pixelCountHeight, 1, Window::Height());
			ImVec2 size;
			size.x = ImGui::GetWindowWidth() - 50;
			size.y = size.x / Window::AspectRatio();
			ImGui::Image(ppSRV.Get(), size);
		}
	}
	ImGui::End();
}

Microsoft::WRL::ComPtr<ID3D11PixelShader> Game::LoadPixelShader(const wchar_t* filePath)
{
	ID3DBlob* tempShaderBlob;
	D3DReadFileToBlob(filePath, &tempShaderBlob);
	Microsoft::WRL::ComPtr<ID3D11PixelShader> tempShader;
	Graphics::Device->CreatePixelShader(
		tempShaderBlob->GetBufferPointer(),	// Pointer to blob's contents
		tempShaderBlob->GetBufferSize(),	// How big is that data?
		0,									// No classes in this shader
		tempShader.GetAddressOf());			// Address of the ID3D11PixelShader pointer

	return tempShader;
}

Microsoft::WRL::ComPtr<ID3D11VertexShader> Game::LoadVertexShader(const wchar_t* filePath)
{
	ID3DBlob* tempShaderBlob;
	D3DReadFileToBlob(filePath, &tempShaderBlob);
	Microsoft::WRL::ComPtr<ID3D11VertexShader> tempShader;
	Graphics::Device->CreateVertexShader(
		tempShaderBlob->GetBufferPointer(),	// Pointer to blob's contents
		tempShaderBlob->GetBufferSize(),	// How big is that data?
		0,									// No classes in this shader
		tempShader.GetAddressOf());			// Address of the ID3D11PixelShader pointer

	return tempShader;
}

void Game::FillAndBindNextConstantBuffer(void* data, unsigned int dataSizeInBytes, D3D11_SHADER_TYPE shaderType, unsigned int registerSlot)
{
	// How much space will we actually need? Each chunk must be
	// a multiple of 256 bytes.
	unsigned int reservationSize = (dataSizeInBytes + 255) / 256 * 256;

	// Does this fit in the remaining space? If not, loop back to
	// the beginning of the ring buffer.
	if (cbHeapOffsetInBytes + reservationSize >= cbHeapSizeInBytes)
		cbHeapOffsetInBytes = 0;

	D3D11_MAPPED_SUBRESOURCE map{};
	Graphics::Context->Map(
		ConstantBufferHeap.Get(),
		0,
		D3D11_MAP_WRITE_NO_OVERWRITE,
		0,
		&map);

	// Write into the proper portion of the buffer
	void* uploadAddress = reinterpret_cast<void*>((UINT64)map.pData + cbHeapOffsetInBytes);
	memcpy(uploadAddress, data, dataSizeInBytes);

	Graphics::Context->Unmap(ConstantBufferHeap.Get(), 0);

	// Calculate the binding offset and size as measured in 16-byte constants
	unsigned int firstConstant = cbHeapOffsetInBytes / 16;
	unsigned int numConstants = reservationSize / 16;


	// Bind the buffer to the proper pipeline stage
	switch (shaderType)
	{
	case D3D11_VERTEX_SHADER:
		Context1->VSSetConstantBuffers1(
			registerSlot,
			1,
			ConstantBufferHeap.GetAddressOf(),
			&firstConstant,
			&numConstants);
		break;
	
	case D3D11_PIXEL_SHADER:
		Context1->PSSetConstantBuffers1(
			registerSlot,
			1,
			ConstantBufferHeap.GetAddressOf(),
			&firstConstant,
			&numConstants);
		break;
	}

	cbHeapOffsetInBytes += reservationSize;
}

// --------------------------------------------------------
// Handle resizing to match the new window size
//  - Eventually, we'll want to update our 3D camera
// --------------------------------------------------------
void Game::OnResize()
{
	// Resize the projection matrix
	for (std::shared_ptr<Camera> camera : cameras) 
	{
		if (camera != nullptr)
			camera->UpdateProjectionMatrix(Window::AspectRatio());
	}

	UpdatePostProcessResources();
}

// --------------------------------------------------------
// Update your game here - user input, move objects, AI, etc.
// --------------------------------------------------------
void Game::Update(float deltaTime, float totalTime)
{
	// Inform the ImGui of the relevant data
	Game::ImGuiCreate(deltaTime);

	// Example input checking: Quit if the escape key is pressed
	if (Input::KeyDown(VK_ESCAPE))
		Window::Quit();

	//for (std::shared_ptr<GameEntities> entity : gameObjects) {
	//	entity->GetTransform()->Rotate(0.0f, deltaTime, 0.0f);
	//}

	float ocsilate = ((float)sin(totalTime) / 150) / 6;

	gameObjects[0]->GetTransform()->MoveRelative(0.0f, ocsilate, 0.0f);
	gameObjects[0]->GetTransform()->Rotate(0.0f, deltaTime, 0.0f);
	gameObjects[1]->GetTransform()->MoveRelative(0.0f, ocsilate, 0.0f);
	gameObjects[1]->GetTransform()->Rotate(0.0f, deltaTime, 0.0f);
	gameObjects[2]->GetTransform()->MoveRelative(0.0f, ocsilate, 0.0f);
	gameObjects[2]->GetTransform()->Rotate(0.0f, deltaTime, 0.0f);

	cameras[activeCamera]->Update(deltaTime);

	// Ensure the light view matrix stays updated the whole time
	XMMATRIX lightView = XMMatrixLookToLH(
		-XMLoadFloat3(&lights[0].Direction) * 20,
		XMLoadFloat3(&lights[0].Direction),
		XMVectorSet(0, 1, 0, 0));
	XMStoreFloat4x4(&lightViewMatrix, lightView);
}

// --------------------------------------------------------
// Clear the screen, redraw everything, present to the user
// --------------------------------------------------------
void Game::Draw(float deltaTime, float totalTime)
{
	// Frame START
	// - These things should happen ONCE PER FRAME
	// - At the beginning of Game::Draw() before drawing *anything*
	// Clear the back buffer (erase what's on screen) and depth buffer

	Graphics::Context->ClearRenderTargetView(Graphics::BackBufferRTV.Get(),	&backgroundColor.x);
	Graphics::Context->ClearDepthStencilView(Graphics::DepthBufferDSV.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
	if (postProcessing)
	{
		Graphics::Context->ClearRenderTargetView(ppRTV.Get(), &backgroundColor.x);

		Graphics::Context->OMSetRenderTargets(1, ppRTV.GetAddressOf(), Graphics::DepthBufferDSV.Get());
	}

	//RenderShadowMap();

	for(std::shared_ptr<GameEntities> gameEntity : gameObjects) {
		// Bind the required samplers and textures for the gameObject
		gameEntity->GetMaterial()->BindTexturesAndSamplers();

		//Graphics::Context->PSSetShaderResources(4, 1, shadowSRV.GetAddressOf());
		//Graphics::Context->PSSetSamplers(1, 1, shadowSampler.GetAddressOf());

		// Set the vertex shader and pixel shader
		Graphics::Context->VSSetShader(gameEntity->GetMaterial()->GetVertexShader().Get(), 0, 0);
		Graphics::Context->PSSetShader(gameEntity->GetMaterial()->GetPixelShader().Get(), 0, 0);

		// Set the data for the Vertex Shader constant buffer
		VSExternalData vsData{};
		vsData.World = gameEntity->GetTransform()->GetWorldMatrix();
		vsData.ViewMatrix = cameras[activeCamera]->GetViewMatrix();
		vsData.ProjectionMatrix = cameras[activeCamera]->GetProjectionMatrix();
		vsData.WorldInvTranspose = gameEntity->GetTransform()->GetWorldInverseTransposeMatrix();
		vsData.LightViewMatrix = lightViewMatrix;
		vsData.LightProjectionMatrix = lightProjectionMatrix;

		FillAndBindNextConstantBuffer(
			&vsData,
			sizeof(VSExternalData),
			D3D11_VERTEX_SHADER,
			0);

		// Set the data for the Pixel Shader constant buffer
		PSExternalData psData{};
		memcpy(&psData.Lights, &lights[0], sizeof(Light) * lights.size());
		psData.LightsCount = (float)lights.size();
		psData.AmbientColor = ambientColor;
		psData.CameraPosition = cameras[activeCamera]->GetTransform()->GetPosition();
		psData.UVScale = gameEntity->GetMaterial()->GetUVScale();
		psData.UVOffset = gameEntity->GetMaterial()->GetUVOffset();
		psData.ColorTint = XMFLOAT3(1.0f, 1.0f, 1.0f);

		FillAndBindNextConstantBuffer(
			&psData,
			sizeof(PSExternalData),
			D3D11_PIXEL_SHADER,
			0);
		
		// Finally draw the item
		gameEntity->Draw();
	}

	// For turning on and off the skybox
	if (drawSkybox) {
		// Prepare to Draw the Skybox
		// Set the data for the Vertex Shader constant buffer
		SkyVSData skyVSData{};
		skyVSData.ViewMatrix = cameras[activeCamera]->GetViewMatrix();
		skyVSData.ProjectionMatrix = cameras[activeCamera]->GetProjectionMatrix();

		FillAndBindNextConstantBuffer(
			&skyVSData,
			sizeof(SkyVSData),
			D3D11_VERTEX_SHADER,
			0);

		skybox->Draw();
	}

	// Frame END
	// - These should happen exactly ONCE PER FRAME
	// - At the very end of the frame (after drawing *everything*)
	if (postProcessing)
	{
		Graphics::Context->OMSetRenderTargets(1, Graphics::BackBufferRTV.GetAddressOf(), 0);

		// Activate shaders and bind resources
		Graphics::Context->VSSetShader(ppVS.Get(), 0, 0);
		Graphics::Context->PSSetShader(defaultPPPS.Get(), 0, 0);
		Graphics::Context->PSSetShaderResources(0, 1, ppSRV.GetAddressOf());
		Graphics::Context->PSSetSamplers(0, 1, ppSampler.GetAddressOf());

		if (postProcessEffect == 0) 
		{
			Graphics::Context->PSSetShader(blurPS.Get(), 0, 0);

			// Also set any required cbuffer data here! (not shown)
			// Set the data for the Pixel Shader constant buffer
			BlurPSExternalData bppData{};
			bppData.blueRadius = blurDistance;
			bppData.pixelWidth = 2.0f / Window::Width();
			bppData.pixelHeight = 2.0f / Window::Height();

			FillAndBindNextConstantBuffer(
				&bppData,
				sizeof(BlurPSExternalData),
				D3D11_PIXEL_SHADER,
				0);
		}

		if (postProcessEffect == 1)
		{
			Graphics::Context->PSSetShader(pixelizePS.Get(), 0, 0);

			PixelizePSExternalData pData{};
			pData.pixelCountWidth = pixelCountWidth;
			pData.pixelCountHeight = pixelCountHeight;

			FillAndBindNextConstantBuffer(
				&pData,
				sizeof(BlurPSExternalData),
				D3D11_PIXEL_SHADER,
				0);
		}

		Graphics::Context->Draw(3, 0); // Draw exactly 3 vertices (one triangle)
	}

	ID3D11ShaderResourceView* nullSRV[16] = {};
	Graphics::Context->PSSetShaderResources(0, 16, nullSRV);

	ImGui::Render(); // Truns this frame's UI into rednerable triangles
	ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData()); // Draws it to the screen

	// Present at the end of the frame
	bool vsync = Graphics::VsyncState();
	Graphics::SwapChain->Present(
		vsync ? 1 : 0,
		vsync ? 0 : DXGI_PRESENT_ALLOW_TEARING);

	// Re-bind back buffer and depth buffer after presenting
	Graphics::Context->OMSetRenderTargets(
		1,
		Graphics::BackBufferRTV.GetAddressOf(),
		Graphics::DepthBufferDSV.Get());
}

void Game::RenderShadowMap() 
{
	// Clear the Shadow Map Resources
	Graphics::Context->OMSetRenderTargets(0, 0, shadowDSV.Get());
	Graphics::Context->ClearDepthStencilView(shadowDSV.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
	Graphics::Context->RSSetState(shadowRasterizer.Get());

	// Change the viewport
	D3D11_VIEWPORT viewport = {};
	viewport.TopLeftX = 0.0f;
	viewport.TopLeftY = 0.0f;
	viewport.Width = (float)shadowMapResolution;
	viewport.Height = (float)shadowMapResolution;
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;
	Graphics::Context->RSSetViewports(1, &viewport);

	// Entity render loop
	Graphics::Context->VSSetShader(shadowVS.Get(), 0, 0);
	Graphics::Context->PSSetShader(0, 0, 0);

	struct ShadowVSData
	{
		XMFLOAT4X4 world;
		XMFLOAT4X4 view;
		XMFLOAT4X4 proj;
	};

	ShadowVSData vsData = {};
	vsData.view = lightViewMatrix;
	vsData.proj = lightProjectionMatrix;
	
	// Loop and draw all entities
	for (auto& e : gameObjects)
	{
		vsData.world = e->GetTransform()->GetWorldMatrix();
		FillAndBindNextConstantBuffer(&vsData, sizeof(ShadowVSData), D3D11_VERTEX_SHADER, 0);

		e->Draw();
	}

	// Reset the Pipeline
	Graphics::Context->OMSetRenderTargets(
		1,
		Graphics::BackBufferRTV.GetAddressOf(),
		Graphics::DepthBufferDSV.Get());
	viewport.Width = (float)Window::Width();
	viewport.Height = (float)Window::Height();
	Graphics::Context->RSSetViewports(1, &viewport);
	Graphics::Context->RSSetState(0);
}