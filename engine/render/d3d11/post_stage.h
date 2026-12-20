#pragma once

#include "engine/render/d3d11/device_resources.h"
#include "engine/render/d3d11/sprite_pipeline.h"
#include "engine/render/material_table.h"
#include "engine/render/post_effect.h"

#include <wrl/client.h>

#include <array>
#include <span>
#include <vector>

namespace labrador
{
	// Backend-private owner for the D3D11 post-stage scene target, shaders,
	// custom material pixel shaders and constant buffer.
	class D3D11PostStage
	{
	public:
		void create_device_resources(ID3D11Device1* device,
			const MaterialTable& materials);
		void add_material_shader(ID3D11Device1* device,
			const MaterialSource& source);
		void create_scene_target(ID3D11Device1* device,
			DXGI_FORMAT format, const D3D11_VIEWPORT& viewport, bool active);
		void reset();

		bool has_scene_target() const
		{
			return this->scene_target_ != nullptr;
		}
		ID3D11RenderTargetView* scene_target_view() const
		{
			return this->scene_target_.Get();
		}

		void draw(ID3D11DeviceContext1* immediate,
			ID3D11RenderTargetView* back_buffer,
			const D3D11_VIEWPORT& viewport,
			const D3D11SpritePipeline& sprite_pipeline,
			std::span<const PostEffect> post_effects,
			const std::array<PostValues, post_effect_count>& post_values,
			const MaterialTable& materials) const;

	private:
		Microsoft::WRL::ComPtr<ID3D11Texture2D> scene_texture_;
		Microsoft::WRL::ComPtr<ID3D11RenderTargetView> scene_target_;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> scene_view_;

		Microsoft::WRL::ComPtr<ID3D11VertexShader> post_vertex_shader_;
		Microsoft::WRL::ComPtr<ID3D11PixelShader> post_identity_shader_;
		Microsoft::WRL::ComPtr<ID3D11PixelShader> post_crt_shader_;
		std::vector<Microsoft::WRL::ComPtr<ID3D11PixelShader>> material_shaders_;
		Microsoft::WRL::ComPtr<ID3D11Buffer> post_constants_;
	};
}
