#include "engine/render/d3d11/post_stage.h"

#include "engine/render/renderer_checks.h"
#include "engine/render/d3d11/throw_if_failed.h"

// The post-stage shaders, as bytes this build compiled.
#include "engine/render/d3d11/post_crt_pixel_shader.h"
#include "engine/render/d3d11/post_identity_pixel_shader.h"
#include "engine/render/d3d11/post_vertex_shader.h"

#include <cstddef>
#include <cstring>
#include <string>
#include <utility>

namespace labrador
{
	void D3D11PostStage::create_device_resources(ID3D11Device1* device,
		const MaterialTable& materials)
	{
		ThrowIfFailed(device->CreateVertexShader(post_vertex_bytecode,
			sizeof(post_vertex_bytecode), nullptr,
			this->post_vertex_shader_.ReleaseAndGetAddressOf()),
			"The post vertex shader could not be created");
		ThrowIfFailed(device->CreatePixelShader(post_identity_bytecode,
			sizeof(post_identity_bytecode), nullptr,
			this->post_identity_shader_.ReleaseAndGetAddressOf()),
			"The identity post shader could not be created");
		ThrowIfFailed(device->CreatePixelShader(post_crt_bytecode,
			sizeof(post_crt_bytecode), nullptr,
			this->post_crt_shader_.ReleaseAndGetAddressOf()),
			"The CRT post shader could not be created");

		this->material_shaders_.clear();
		for (std::size_t i = 0; i < materials.size(); ++i)
		{
			const MaterialSource source = materials.source(i);
			Microsoft::WRL::ComPtr<ID3D11PixelShader> shader;
			const std::string what = "The post material '" +
				std::string(source.name) + "' could not be restored";
			ThrowIfFailed(device->CreatePixelShader(source.bytes.data(),
				source.bytes.size(), nullptr, shader.GetAddressOf()),
				what.c_str());
			this->material_shaders_.push_back(std::move(shader));
		}

		D3D11_BUFFER_DESC post_constants_description = {};
		post_constants_description.ByteWidth = sizeof(PostFrameConstants);
		post_constants_description.Usage = D3D11_USAGE_DYNAMIC;
		post_constants_description.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		post_constants_description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		ThrowIfFailed(device->CreateBuffer(&post_constants_description, nullptr,
			this->post_constants_.ReleaseAndGetAddressOf()),
			"The post constant buffer could not be created");
	}

	void D3D11PostStage::add_material_shader(ID3D11Device1* device,
		const MaterialSource& source)
	{
		Microsoft::WRL::ComPtr<ID3D11PixelShader> shader;
		const std::string what = "The post material '" +
			std::string(source.name) + "' could not be created";
		ThrowIfFailed(device->CreatePixelShader(source.bytes.data(),
			source.bytes.size(), nullptr, shader.GetAddressOf()),
			what.c_str());
		this->material_shaders_.push_back(std::move(shader));
	}

	void D3D11PostStage::create_scene_target(ID3D11Device1* device,
		DXGI_FORMAT format, const D3D11_VIEWPORT& viewport, bool active)
	{
		if (!active || device == nullptr ||
			viewport.Width <= 0.0f || viewport.Height <= 0.0f)
		{
			this->scene_view_.Reset();
			this->scene_target_.Reset();
			this->scene_texture_.Reset();
			return;
		}

		const UINT width = static_cast<UINT>(viewport.Width);
		const UINT height = static_cast<UINT>(viewport.Height);
		if (this->scene_texture_ != nullptr)
		{
			D3D11_TEXTURE2D_DESC existing = {};
			this->scene_texture_->GetDesc(&existing);
			if (existing.Width == width && existing.Height == height &&
				existing.Format == format)
			{
				return;
			}
		}

		// The back buffer's format, so the identity material writes back the
		// byte it read and every golden survives the redirect.
		D3D11_TEXTURE2D_DESC description = {};
		description.Width = width;
		description.Height = height;
		description.MipLevels = 1;
		description.ArraySize = 1;
		description.Format = format;
		description.SampleDesc.Count = 1;
		description.Usage = D3D11_USAGE_DEFAULT;
		description.BindFlags =
			D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

		Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
		Microsoft::WRL::ComPtr<ID3D11RenderTargetView> target;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;

		ThrowIfFailed(device->CreateTexture2D(&description, nullptr,
			texture.GetAddressOf()),
			"The post stage's scene target could not be created");
		ThrowIfFailed(device->CreateRenderTargetView(texture.Get(),
			nullptr, target.GetAddressOf()),
			"The post stage's scene target view could not be created");
		ThrowIfFailed(device->CreateShaderResourceView(texture.Get(), nullptr,
			view.GetAddressOf()),
			"The post stage's scene texture view could not be created");

		this->scene_texture_ = std::move(texture);
		this->scene_target_ = std::move(target);
		this->scene_view_ = std::move(view);
	}

	void D3D11PostStage::reset()
	{
		this->post_vertex_shader_.Reset();
		this->post_identity_shader_.Reset();
		this->post_crt_shader_.Reset();
		this->material_shaders_.clear();
		this->post_constants_.Reset();
		this->scene_view_.Reset();
		this->scene_target_.Reset();
		this->scene_texture_.Reset();
	}

	void D3D11PostStage::draw(ID3D11DeviceContext1* immediate,
		ID3D11RenderTargetView* back_buffer,
		const D3D11_VIEWPORT& viewport,
		const D3D11SpritePipeline& sprite_pipeline,
		std::span<const PostEffect> post_effects,
		const std::array<PostValues, post_effect_count>& post_values,
		const MaterialTable& materials) const
	{
		const PostEffect effect = post_effects.front();
		const PostValues& values = materials.has_selection()
			? materials.values()
			: post_values[static_cast<size_t>(effect)];
		// Direct3D stores every target top row first: no flip.
		const PostFrameConstants constants = pack_post_frame_constants(
			viewport.Width, viewport.Height,
			viewport.Width, viewport.Height,
			false, values);

		ID3D11PixelShader* material_shader = this->post_identity_shader_.Get();
		if (materials.has_selection())
		{
			material_shader = this->material_shaders_[static_cast<std::size_t>(
				materials.selected().index())].Get();
		}
		else if (effective_post_effect(effect, values) == PostEffect::crt)
		{
			material_shader = this->post_crt_shader_.Get();
		}

		D3D11_MAPPED_SUBRESOURCE mapped = {};
		ThrowIfFailed(immediate->Map(this->post_constants_.Get(), 0,
			D3D11_MAP_WRITE_DISCARD, 0, &mapped),
			"The post constant buffer could not be mapped");
		std::memcpy(mapped.pData, &constants, sizeof(constants));
		immediate->Unmap(this->post_constants_.Get(), 0);

		ID3D11Buffer* constant_buffer = this->post_constants_.Get();
		ID3D11ShaderResourceView* scene = this->scene_view_.Get();
		ID3D11SamplerState* samplers[2] = {
			sprite_pipeline.point_sampler.Get(),
			sprite_pipeline.linear_sampler.Get() };

		immediate->OMSetRenderTargets(1, &back_buffer, nullptr);
		immediate->RSSetViewports(1, &viewport);
		const D3D11_RECT post_scissor = { 0, 0,
			static_cast<LONG>(viewport.Width),
			static_cast<LONG>(viewport.Height) };
		immediate->RSSetScissorRects(1, &post_scissor);
		immediate->RSSetState(sprite_pipeline.rasterizer.Get());
		immediate->IASetInputLayout(nullptr);
		immediate->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		immediate->VSSetShader(this->post_vertex_shader_.Get(), nullptr, 0);
		immediate->VSSetConstantBuffers(0, 1, &constant_buffer);
		immediate->PSSetShader(material_shader, nullptr, 0);
		immediate->PSSetConstantBuffers(0, 1, &constant_buffer);
		immediate->PSSetShaderResources(0, 1, &scene);
		immediate->PSSetSamplers(0, 2, samplers);
		// A full-screen pass replaces; only draw lists blend.
		immediate->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFFu);
		immediate->OMSetDepthStencilState(sprite_pipeline.depth.Get(), 0);

		immediate->Draw(3, 0);

		// Unbound before the scene is a render target again next frame.
		ID3D11ShaderResourceView* none = nullptr;
		immediate->PSSetShaderResources(0, 1, &none);
	}
}
