#include "engine/render/d3d11/sprite_pipeline.h"

#include "engine/render/sprite_geometry.h"
#include "engine/render/sprite_vertex.h"
#include "engine/render/d3d11/throw_if_failed.h"

// The shaders, as bytes this build compiled (cmake/compile_shaders.cmake).
#include "engine/render/d3d11/sprite_pixel_shader.h"
#include "engine/render/d3d11/sprite_vertex_shader.h"

#include <cstddef>
#include <iterator>
#include <vector>

namespace labrador
{
	void D3D11SpritePipeline::create(ID3D11Device1* device,
		int max_batch_sprites)
	{
		ThrowIfFailed(device->CreateVertexShader(sprite_vertex_shader,
			sizeof(sprite_vertex_shader), nullptr,
			this->vertex_shader.ReleaseAndGetAddressOf()),
			"The sprite vertex shader could not be created");
		ThrowIfFailed(device->CreatePixelShader(sprite_pixel_shader,
			sizeof(sprite_pixel_shader), nullptr,
			this->pixel_shader.ReleaseAndGetAddressOf()),
			"The sprite pixel shader could not be created");

		// The three fields of SpriteVertex, located by offsetof rather than by
		// position, which is why sprite_vertex.h is free to declare them in any
		// order it likes.
		const D3D11_INPUT_ELEMENT_DESC elements[] =
		{
			{ "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0,
				offsetof(SpriteVertex, position),
				D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0,
				offsetof(SpriteVertex, colour),
				D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0,
				offsetof(SpriteVertex, texcoord),
				D3D11_INPUT_PER_VERTEX_DATA, 0 },
		};
		ThrowIfFailed(device->CreateInputLayout(elements,
			static_cast<UINT>(std::size(elements)), sprite_vertex_shader,
			sizeof(sprite_vertex_shader),
			this->input_layout.ReleaseAndGetAddressOf()),
			"The sprite input layout could not be created");

		// PREMULTIPLIED ALPHA: the source factor is ONE and not SRC_ALPHA.
		D3D11_BLEND_DESC blend_description = {};
		blend_description.RenderTarget[0].BlendEnable = TRUE;
		blend_description.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
		blend_description.RenderTarget[0].DestBlend =
			D3D11_BLEND_INV_SRC_ALPHA;
		blend_description.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
		blend_description.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
		blend_description.RenderTarget[0].DestBlendAlpha =
			D3D11_BLEND_INV_SRC_ALPHA;
		blend_description.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
		blend_description.RenderTarget[0].RenderTargetWriteMask =
			D3D11_COLOR_WRITE_ENABLE_ALL;
		ThrowIfFailed(device->CreateBlendState(&blend_description,
			this->blend.ReleaseAndGetAddressOf()),
			"The sprite blend state could not be created");

		// No depth, because there is no depth buffer to test against.
		D3D11_DEPTH_STENCIL_DESC depth_description = {};
		depth_description.DepthEnable = FALSE;
		depth_description.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
		depth_description.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
		depth_description.StencilEnable = FALSE;
		ThrowIfFailed(device->CreateDepthStencilState(&depth_description,
			this->depth.ReleaseAndGetAddressOf()),
			"The sprite depth state could not be created");

		// NO CULLING. A sprite is a quad whose winding never changes.
		D3D11_RASTERIZER_DESC rasterizer_description = {};
		rasterizer_description.FillMode = D3D11_FILL_SOLID;
		rasterizer_description.CullMode = D3D11_CULL_NONE;
		rasterizer_description.DepthClipEnable = TRUE;
		rasterizer_description.ScissorEnable = TRUE;
		rasterizer_description.MultisampleEnable = TRUE;
		ThrowIfFailed(device->CreateRasterizerState(&rasterizer_description,
			this->rasterizer.ReleaseAndGetAddressOf()),
			"The sprite rasterizer state could not be created");

		// Clamped, level zero always.
		D3D11_SAMPLER_DESC sampler_description = {};
		sampler_description.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
		sampler_description.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
		sampler_description.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
		sampler_description.MaxAnisotropy = 1;
		sampler_description.ComparisonFunc = D3D11_COMPARISON_NEVER;
		sampler_description.MinLOD = 0.0f;
		sampler_description.MaxLOD = 0.0f;

		sampler_description.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
		ThrowIfFailed(device->CreateSamplerState(&sampler_description,
			this->point_sampler.ReleaseAndGetAddressOf()),
			"The point sampler could not be created");

		sampler_description.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
		ThrowIfFailed(device->CreateSamplerState(&sampler_description,
			this->linear_sampler.ReleaseAndGetAddressOf()),
			"The linear sampler could not be created");

		// The index buffer, immutable, filled once.
		const std::vector<unsigned short> index_data =
			quad_indices(max_batch_sprites);

		D3D11_BUFFER_DESC index_description = {};
		index_description.ByteWidth = static_cast<UINT>(index_data.size() *
			sizeof(unsigned short));
		index_description.Usage = D3D11_USAGE_IMMUTABLE;
		index_description.BindFlags = D3D11_BIND_INDEX_BUFFER;

		D3D11_SUBRESOURCE_DATA index_initial = {};
		index_initial.pSysMem = index_data.data();
		ThrowIfFailed(device->CreateBuffer(&index_description, &index_initial,
			this->indices.ReleaseAndGetAddressOf()),
			"The sprite index buffer could not be created");
	}

	void D3D11SpritePipeline::reset()
	{
		this->indices.Reset();
		this->vertex_shader.Reset();
		this->pixel_shader.Reset();
		this->input_layout.Reset();
		this->blend.Reset();
		this->depth.Reset();
		this->rasterizer.Reset();
		this->point_sampler.Reset();
		this->linear_sampler.Reset();
	}

	ID3D11SamplerState* D3D11SpritePipeline::sampler(TextureFilter filter) const
	{
		return filter == TextureFilter::linear
			? this->linear_sampler.Get()
			: this->point_sampler.Get();
	}
}
