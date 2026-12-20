#pragma once

#include "engine/render/d3d11/device_resources.h"
#include "engine/render/renderer.h"

#include <wrl/client.h>

namespace labrador
{
	// Backend-private owner for the shared D3D11 sprite shaders, input layout,
	// pipeline state objects, samplers and immutable quad index buffer.
	class D3D11SpritePipeline
	{
	public:
		Microsoft::WRL::ComPtr<ID3D11Buffer> indices;
		Microsoft::WRL::ComPtr<ID3D11VertexShader> vertex_shader;
		Microsoft::WRL::ComPtr<ID3D11PixelShader> pixel_shader;
		Microsoft::WRL::ComPtr<ID3D11InputLayout> input_layout;

		// The five state objects a sprite pass needs: premultiplied alpha, no
		// depth, no culling, and one sampler per filter.
		Microsoft::WRL::ComPtr<ID3D11BlendState> blend;
		Microsoft::WRL::ComPtr<ID3D11DepthStencilState> depth;
		Microsoft::WRL::ComPtr<ID3D11RasterizerState> rasterizer;
		Microsoft::WRL::ComPtr<ID3D11SamplerState> point_sampler;
		Microsoft::WRL::ComPtr<ID3D11SamplerState> linear_sampler;

		void create(ID3D11Device1* device, int max_batch_sprites);
		void reset();
		ID3D11SamplerState* sampler(TextureFilter filter) const;
	};
}
