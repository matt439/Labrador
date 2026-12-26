#include "engine/render/d3d11/backend.h"

#include "engine/core/diagnostic.h"
#include "engine/render/dxgi_device_kind.h"
#include "engine/render/renderer_checks.h"
#include "engine/render/sprite_vertex.h"
#include "engine/render/text_encoding.h"
#include "engine/render/d3d11/throw_if_failed.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace labrador
{
	static_assert(dxgi_adapter_flag_software ==
		static_cast<std::uint32_t>(DXGI_ADAPTER_FLAG_SOFTWARE),
		"dxgi_device_kind.h's flag value is DXGI's.");

	std::optional<std::uint32_t> texture_limit_for_feature_level(
		D3D_FEATURE_LEVEL feature_level)
	{
		switch (feature_level)
		{
		case D3D_FEATURE_LEVEL_10_0:
		case D3D_FEATURE_LEVEL_10_1:
			return 8192u;
		case D3D_FEATURE_LEVEL_11_0:
		case D3D_FEATURE_LEVEL_11_1:
		case D3D_FEATURE_LEVEL_12_0:
		case D3D_FEATURE_LEVEL_12_1:
			return static_cast<std::uint32_t>(D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION);
		default:
			return std::nullopt;
		}
	}

	namespace
	{
		RenderDeviceInfo selected_device(ID3D11Device* device, bool vsync)
		{
			Microsoft::WRL::ComPtr<IDXGIDevice> dxgi_device;
			ThrowIfFailed(device->QueryInterface(
				IID_PPV_ARGS(dxgi_device.GetAddressOf())),
				"The device's DXGI interface could not be read");

			Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
			ThrowIfFailed(dxgi_device->GetAdapter(adapter.GetAddressOf()),
				"The device's adapter could not be read");

			Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter1;
			ThrowIfFailed(adapter.As(&adapter1),
				"The adapter's DXGI 1.1 interface could not be read");

			DXGI_ADAPTER_DESC1 description = {};
			ThrowIfFailed(adapter1->GetDesc1(&description),
				"The adapter's description could not be read");

			RenderDeviceInfo info;
			info.backend = "d3d11";
			info.present_mode = "dxgi_sync_interval";
			info.requested_swap_interval = vsync ? 1 : 0;
			info.api = "Direct3D 11";
			info.device_name = narrow(description.Description);
			info.vendor_id = description.VendorId;
			info.device_id = description.DeviceId;
			info.kind = dxgi_device_kind(description.Flags,
				description.VendorId, description.DeviceId, info.device_name);
#if defined(LABRADOR_D3D_SOFTWARE_TEST)
			report_diagnostic("Direct3D 11 software-test device: " + info.device_name +
				(info.kind == RenderDeviceKind::software ? " (software)" : " (hardware)"));
#endif
			return info;
		}
	}

	// --- Renderer::Impl ------------------------------------------------------

	Renderer::Impl::Impl()
	{
		this->device_resources.RegisterDeviceNotify(this);
	}

	void Renderer::Impl::clear_frame_targets()
	{
		ID3D11DeviceContext1* context =
			this->device_resources.GetD3DDeviceContext();
		const float rgba[4] = {
			this->clear_colour.r,
			this->clear_colour.g,
			this->clear_colour.b,
			this->clear_colour.a
		};
		context->ClearRenderTargetView(
			this->device_resources.GetRenderTargetView(), rgba);
		if (this->post_stage.has_scene_target())
		{
			context->ClearRenderTargetView(
				this->post_stage.scene_target_view(), rgba);
		}
	}

	void Renderer::Impl::create_device_dependent_resources()
	{
		ID3D11Device1* device = this->device_resources.GetD3DDevice();

		this->sprite_pipeline.create(device, DrawList::View::max_batch_sprites);
		this->post_stage.create_device_resources(device, this->materials);

		// A context belongs to the device that made it, so both are remade
		// here together - and the View objects themselves are not, because a
		// DrawList a caller is holding must keep pointing at the same view.
		D3D11_BUFFER_DESC vertex_description = {};
		vertex_description.ByteWidth = static_cast<UINT>(
			static_cast<size_t>(DrawList::View::max_batch_sprites) *
			vertices_per_sprite * sizeof(SpriteVertex));
		vertex_description.Usage = D3D11_USAGE_DYNAMIC;
		vertex_description.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		vertex_description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

		D3D11_BUFFER_DESC transform_description = {};
		transform_description.ByteWidth = sizeof(PixelsToClip);
		transform_description.Usage = D3D11_USAGE_DYNAMIC;
		transform_description.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		transform_description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

		for (std::unique_ptr<DrawList::View>& view_entry : this->views)
		{
			DrawList::View& view = *view_entry;
			view.owner = this;
			ThrowIfFailed(device->CreateDeferredContext(0,
				view.context.ReleaseAndGetAddressOf()),
				"A view's deferred context could not be created");
			ThrowIfFailed(device->CreateBuffer(&vertex_description, nullptr,
				view.vertices.ReleaseAndGetAddressOf()),
				"A view's vertex buffer could not be created");
			ThrowIfFailed(device->CreateBuffer(&transform_description, nullptr,
				view.transform.ReleaseAndGetAddressOf()),
				"A view's transform buffer could not be created");
			view.reset();
		}
	}

	void Renderer::Impl::release_device_dependent_resources()
	{
		this->device_info = {};
		this->texture_limit.reset();
		this->cleared_targets.clear();
		this->frame_begun = false;
		this->frame_submitted = false;

		for (std::unique_ptr<DrawList::View>& view : this->views)
		{
			view->vertices.Reset();
			view->transform.Reset();
			view->context.Reset();
			view->reset();
		}

		this->sprite_pipeline.reset();
		this->post_stage.reset();
	}

	void Renderer::Impl::OnDeviceLost()
	{
		this->release_device_dependent_resources();
		if (this->notify != nullptr)
		{
			this->notify->on_device_lost();
		}
	}

	void Renderer::Impl::OnDeviceRestored()
	{
		try
		{
			this->texture_limit.reset();
			this->create_device_dependent_resources();
			this->create_scene_target();
			this->device_info = selected_device(
				this->device_resources.GetD3DDevice(), this->vsync);
			this->texture_limit = texture_limit_for_feature_level(
				this->device_resources.GetD3DDevice()->GetFeatureLevel());

			if (this->notify != nullptr)
			{
				this->notify->on_device_restored();
			}
		}
		catch (...)
		{
			this->release_device_dependent_resources();
			this->view_count = 0;
			this->overlay_start = -1;
			throw;
		}
	}

	void Renderer::Impl::create_scene_target()
	{
		this->post_stage.create_scene_target(
			this->device_resources.GetD3DDevice(),
			back_buffer_format,
			this->device_resources.GetScreenViewport(),
			!this->post_effects.empty() && this->has_device());
	}

	ID3D11RenderTargetView* Renderer::Impl::view_target(int index)
	{
		const bool overlay = this->overlay_start >= 0 &&
			index >= this->overlay_start;
		if (overlay || !this->post_stage.has_scene_target())
		{
			return this->device_resources.GetRenderTargetView();
		}
		return this->post_stage.scene_target_view();
	}

	void Renderer::Impl::draw_post(ID3D11DeviceContext1* immediate)
	{
		this->post_stage.draw(immediate,
			this->device_resources.GetRenderTargetView(),
			this->device_resources.GetScreenViewport(),
			this->sprite_pipeline,
			this->post_effects,
			this->post_values,
			this->materials);
	}

	// --- Renderer ------------------------------------------------------------

	Renderer::Renderer() : impl_(std::make_unique<Impl>())
	{
	}

	Renderer::~Renderer() = default;
	Renderer::Renderer(Renderer&&) noexcept = default;
	Renderer& Renderer::operator=(Renderer&&) noexcept = default;

	void Renderer::create_device(void* native_window, int width, int height,
		int view_capacity)
	{
		check_view_capacity(view_capacity);
		const HWND window = static_cast<HWND>(native_window);
		if (!IsWindow(window))
		{
			throw std::invalid_argument("create_device requires a valid Win32 window handle");
		}
		this->impl_->texture_limit.reset();

		if (this->impl_->has_device())
		{
			this->impl_->release_device_dependent_resources();
			this->impl_->views.clear();
			this->impl_->view_count = 0;
			this->impl_->overlay_start = -1;
			DeviceResources fresh(back_buffer_format);
			fresh.RegisterDeviceNotify(this->impl_.get());
			this->impl_->device_resources = std::move(fresh);
		}

		try
		{
			this->impl_->device_resources.SetWindow(window, width, height);
			this->impl_->device_resources.CreateDeviceResources(true);

			this->impl_->views.clear();
			this->impl_->views.reserve(static_cast<size_t>(view_capacity));
			for (int i = 0; i < view_capacity; i++)
			{
				this->impl_->views.push_back(std::make_unique<DrawList::View>());
			}

			this->impl_->create_device_dependent_resources();
			this->impl_->device_resources.CreateWindowSizeDependentResources();
			this->impl_->create_scene_target();
			this->impl_->device_info = selected_device(
				this->impl_->device_resources.GetD3DDevice(), this->impl_->vsync);
			this->impl_->texture_limit = texture_limit_for_feature_level(
				this->impl_->device_resources.GetD3DDevice()->GetFeatureLevel());
		}
		catch (...)
		{
			this->impl_->release_device_dependent_resources();
			this->impl_->views.clear();
			this->impl_->view_count = 0;
			this->impl_->overlay_start = -1;
			this->impl_->device_info = {};
			this->impl_->texture_limit.reset();
			DeviceResources fresh(back_buffer_format);
			fresh.RegisterDeviceNotify(this->impl_.get());
			this->impl_->device_resources = std::move(fresh);
			throw;
		}
	}

	const RenderDeviceInfo& Renderer::device_info() const
	{
		check_device_created(!this->impl_->device_info.backend.empty());
		return this->impl_->device_info;
	}

	std::optional<std::uint32_t> Renderer::texture_dimension_limit() const
	{
		return this->impl_->texture_limit;
	}

	void Renderer::set_vsync(bool vsync)
	{
		this->impl_->vsync = vsync;
	}

	bool Renderer::vsync() const
	{
		return this->impl_->vsync;
	}

	void Renderer::set_clear_colour(const Colour& colour)
	{
		this->impl_->clear_colour = colour;
	}

	const Colour& Renderer::clear_colour() const
	{
		return this->impl_->clear_colour;
	}

	RenderFrameStats Renderer::frame_stats() const
	{
		return this->impl_->frame_stats;
	}

	bool Renderer::window_size_changed(int width, int height)
	{
		Impl& impl = *this->impl_;
		if (!impl.has_device())
		{
			return false;
		}

		const RECT size = impl.device_resources.GetOutputSize();
		if (static_cast<long>(width) == size.right - size.left &&
			static_cast<long>(height) == size.bottom - size.top)
		{
			return false;
		}

		const bool restart = impl.frame_begun;
		impl.frame_begun = false;
		impl.frame_submitted = false;

		const int capacity = static_cast<int>(impl.views.size());
		for (int i = 0; i < capacity; i++)
		{
			DrawList::View& view = *impl.views[static_cast<size_t>(i)];
			view.discard();
			view.reset();
		}

		const bool rebuilt =
			impl.device_resources.WindowSizeChanged(width, height);

		if (rebuilt)
		{
			impl.create_scene_target();
		}

		if (rebuilt && restart)
		{
			impl.frame_begun = true;
			const D3D11_VIEWPORT viewport =
				impl.device_resources.GetScreenViewport();
			impl.clear_frame_targets();

			for (int i = 0; i < impl.view_count; i++)
			{
				impl.views[static_cast<size_t>(i)]->bind(impl.view_target(i),
					viewport);
			}
		}

		return rebuilt;
	}

	void Renderer::set_device_notify(DeviceNotify* device_notify)
	{
		this->impl_->notify = device_notify;
	}

	void Renderer::set_resources(const RenderResources* resources)
	{
		this->impl_->resources = resources;
	}

	void Renderer::begin_frame()
	{
		this->impl_->clear_frame_targets();
		this->impl_->overlay_start = -1;

		for (std::unique_ptr<DrawList::View>& view : this->impl_->views)
		{
			view->discard();
			view->reset();
		}

		this->impl_->view_count = 0;
		this->impl_->frame_begun = true;
		this->impl_->frame_submitted = false;
		this->impl_->frame_stats = {};
	}

	void Renderer::end_frame()
	{
		this->impl_->frame_begun = false;

		const UINT interval = this->impl_->vsync ? 1u : 0u;
		if (!this->impl_->device_info.backend.empty())
		{
			this->impl_->device_info.requested_swap_interval =
				static_cast<int>(interval);
		}
		this->impl_->device_resources.Present(interval);
	}

	void Renderer::set_view_count(int count)
	{
		check_view_count(count, this->impl_->view_count,
			this->impl_->views);

		this->impl_->view_count = count;

		DeviceResources& device = this->impl_->device_resources;
		const D3D11_VIEWPORT viewport = device.GetScreenViewport();

		for (int i = 0; i < count; i++)
		{
			this->impl_->views[static_cast<size_t>(i)]->bind(
				this->impl_->view_target(i), viewport);
		}
	}

	MaterialHandle Renderer::add_material(const MaterialSource& source)
	{
		Impl& impl = *this->impl_;
		const MaterialHandle handle = impl.materials.add(source,
			MaterialKind::d3d11, impl.has_device(), impl.frame_begun);
		try
		{
			impl.post_stage.add_material_shader(
				impl.device_resources.GetD3DDevice(), source);
		}
		catch (...)
		{
			impl.materials.remove_last();
			throw;
		}
		return handle;
	}

	void Renderer::set_post_material(MaterialHandle material)
	{
		// Ensure the handle and frame state are valid before allocating.
		this->impl_->materials.check_select(material,
			this->impl_->frame_begun);
		std::vector<PostEffect> chain{ PostEffect::identity };
		const bool had_scene = this->impl_->post_stage.has_scene_target();
		if (this->impl_->has_device() && !had_scene)
		{
			this->impl_->post_stage.create_scene_target(
				this->impl_->device_resources.GetD3DDevice(),
				back_buffer_format,
				this->impl_->device_resources.GetScreenViewport(),
				true);
		}
		this->impl_->materials.select(material, this->impl_->frame_begun);
		this->impl_->post_effects.swap(chain);
		if (!this->impl_->has_device())
		{
			this->impl_->create_scene_target();
		}
	}

	void Renderer::set_post_values(MaterialHandle material,
		const PostValues& values)
	{
		this->impl_->materials.set_values(material, values);
	}

	void Renderer::set_post_effects(std::span<const PostEffect> effects)
	{
		check_post_chain(effects, this->impl_->frame_begun);

		std::vector<PostEffect> next(effects.begin(), effects.end());
		if (this->impl_->has_device() && !next.empty())
		{
			this->impl_->post_stage.create_scene_target(
				this->impl_->device_resources.GetD3DDevice(),
				back_buffer_format,
				this->impl_->device_resources.GetScreenViewport(),
				true);
		}
		this->impl_->post_effects.swap(next);
		this->impl_->materials.clear_selection();
		if (this->impl_->post_effects.empty())
		{
			this->impl_->create_scene_target();
		}
	}

	void Renderer::set_post_values(PostEffect effect, const PostValues& values)
	{
		check_post_values_for_builtin(this->impl_->materials.has_selection());
		check_post_values(this->impl_->post_effects, effect, values);
		this->impl_->post_values[static_cast<size_t>(effect)] = values;
	}

	void Renderer::begin_overlay()
	{
		Impl& impl = *this->impl_;
		check_begin_overlay(impl.frame_begun, impl.frame_submitted,
			impl.overlay_start, impl.view_count,
			static_cast<int>(impl.views.size()));
		const int overlay = impl.view_count;

		const int capacity = static_cast<int>(impl.views.size());
		for (int i = overlay; i < capacity; i++)
		{
			DrawList::View& view = *impl.views[static_cast<size_t>(i)];
			view.discard();
			view.reset();
		}

		impl.overlay_start = overlay;
		this->set_view_count(overlay + 1);
	}

	int Renderer::view_count() const
	{
		return this->impl_->view_count;
	}

	DrawList Renderer::view(int index) const
	{
		check_view_index(index, this->impl_->view_count);
		return DrawList(this->impl_->views[static_cast<size_t>(index)].get());
	}

	void Renderer::set_view_target(int index, TextureHandle target)
	{
		Impl& impl = *this->impl_;
		check_view_target_call(impl.frame_begun, impl.frame_submitted, index,
			impl.view_count,
			index >= 0 && index < impl.view_count &&
				impl.views[static_cast<size_t>(index)]->touched);

		DrawList::View& view = *impl.views[static_cast<size_t>(index)];
		if (!target.valid())
		{
			view.discard();
			view.clip_rect.reset();
			view.target_handle = TextureHandle();
			view.target_view = nullptr;
			const D3D11_VIEWPORT screen_viewport =
				impl.device_resources.GetScreenViewport();
			view.bind(impl.view_target(index), screen_viewport);
			return;
		}
		if (impl.resources == nullptr)
		{
			throw std::logic_error(
				"Renderer::set_view_target - no RenderResources attached.");
		}
		const D3D11Texture* resolved = impl.resources->impl()->texture(target);
		if (!resolved->is_render_target())
		{
			throw std::invalid_argument(
				"Renderer::set_view_target - handle does not name a render target.");
		}

		view.discard();
		view.clip_rect.reset();
		view.target_handle = target;
		view.target_view = resolved->view();
		const Vector2I size = resolved->texel_size();
		const D3D11_VIEWPORT target_viewport = to_d3d_viewport(
			Viewport(0.0f, 0.0f, static_cast<float>(size.x),
				static_cast<float>(size.y)));
		view.bind(resolved->render_target(), target_viewport);
	}

	TextureHandle Renderer::view_target(int index) const
	{
		check_view_index(index, this->impl_->view_count,
			"Renderer::view_target");
		return this->impl_->views[static_cast<size_t>(index)]->target_handle;
	}

	void Renderer::submit()
	{
		if (this->impl_->frame_submitted)
		{
			return;
		}
		this->impl_->frame_submitted = true;

		ID3D11DeviceContext1* immediate =
			this->impl_->device_resources.GetD3DDeviceContext();

		Impl& impl = *this->impl_;
		const bool chain = impl.post_stage.has_scene_target();
		const int post_at = impl.overlay_start >= 0
			? impl.overlay_start
			: impl.view_count;
		bool post_drawn = false;

		const int capacity = static_cast<int>(impl.views.size());
		impl.cleared_targets.clear();
		impl.frame_stats = {};
		impl.frame_stats.views_submitted =
			static_cast<std::uint32_t>(impl.view_count);
		TextureHandle current_target;
		for (int i = 0; i < capacity; i++)
		{
			if (chain && !post_drawn && i == post_at)
			{
				impl.draw_post(immediate);
				post_drawn = true;
				++impl.frame_stats.target_switches;
				++impl.frame_stats.draw_calls;
			}

			DrawList::View& view = *impl.views[static_cast<size_t>(i)];
			if (!view.bound)
			{
				continue;
			}

			Microsoft::WRL::ComPtr<ID3D11CommandList> commands = view.finish();
			if (i < impl.view_count)
			{
				impl.frame_stats.draw_calls += view.stats.draw_calls;
				impl.frame_stats.sprite_quads += view.stats.sprite_quads;
				impl.frame_stats.primitive_triangles +=
					view.stats.primitive_triangles;
				impl.frame_stats.clip_changes += view.stats.clip_changes;
				impl.frame_stats.filter_changes += view.stats.filter_changes;
				if (view.target_handle != current_target)
				{
					++impl.frame_stats.target_switches;
					current_target = view.target_handle;
				}
				if (view.target_handle.valid() && impl.resources != nullptr)
				{
					const bool already_cleared = std::find(
						impl.cleared_targets.begin(), impl.cleared_targets.end(),
						view.target_handle) != impl.cleared_targets.end();
					if (!already_cleared)
					{
						const D3D11Texture* target =
							impl.resources->impl()->texture(view.target_handle);
						if (target != nullptr && target->is_render_target())
						{
							const float transparent[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
							immediate->ClearRenderTargetView(
								target->render_target(), transparent);
							impl.cleared_targets.push_back(view.target_handle);
						}
					}
				}
				immediate->ExecuteCommandList(commands.Get(), FALSE);
			}
		}

		if (chain && !post_drawn)
		{
			impl.draw_post(immediate);
			++impl.frame_stats.target_switches;
			++impl.frame_stats.draw_calls;
		}
	}

	Vector2F Renderer::back_buffer_size() const
	{
		if (!this->impl_->has_device())
		{
			return { 0.0f, 0.0f };
		}
		const D3D11_VIEWPORT viewport =
			this->impl_->device_resources.GetScreenViewport();
		return { viewport.Width, viewport.Height };
	}

	void Renderer::read_back_buffer(std::vector<unsigned char>& pixels)
	{
		DeviceResources& device = this->impl_->device_resources;
		if (!this->impl_->has_device() || device.GetRenderTargetView() == nullptr)
		{
			throw std::logic_error(
				"Renderer::read_back_buffer requires an initialized device and back buffer.");
		}

		Microsoft::WRL::ComPtr<ID3D11Resource> resource;
		device.GetRenderTargetView()->GetResource(resource.GetAddressOf());

		Microsoft::WRL::ComPtr<ID3D11Texture2D> back_buffer;
		ThrowIfFailed(resource.As(&back_buffer),
			"The back buffer is not a 2D texture");

		D3D11_TEXTURE2D_DESC description = {};
		back_buffer->GetDesc(&description);
		description.Usage = D3D11_USAGE_STAGING;
		description.BindFlags = 0;
		description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
		description.MiscFlags = 0;

		Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;
		ThrowIfFailed(device.GetD3DDevice()->CreateTexture2D(&description,
			nullptr, staging.ReleaseAndGetAddressOf()),
			"The read-back staging texture could not be created");

		const size_t width = static_cast<size_t>(description.Width);
		const size_t height = static_cast<size_t>(description.Height);
		pixels.resize(width * height * 4);

		ID3D11DeviceContext1* context = device.GetD3DDeviceContext();
		context->CopyResource(staging.Get(), back_buffer.Get());

		D3D11_MAPPED_SUBRESOURCE mapped = {};
		ThrowIfFailed(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0,
			&mapped),
			"The read-back staging texture could not be mapped");

		static_assert(back_buffer_format == DXGI_FORMAT_B8G8R8A8_UNORM,
			"read_back_buffer swaps B and R for a B8G8R8A8 back buffer");
		const unsigned char* source =
			static_cast<const unsigned char*>(mapped.pData);
		for (size_t y = 0; y < height; y++)
		{
			const unsigned char* row = source + y * mapped.RowPitch;
			for (size_t x = 0; x < width; x++)
			{
				unsigned char* out = pixels.data() + (y * width + x) * 4;
				out[0] = row[x * 4 + 2];
				out[1] = row[x * 4 + 1];
				out[2] = row[x * 4 + 0];
				out[3] = row[x * 4 + 3];
			}
		}

		context->Unmap(staging.Get(), 0);
	}

	void Renderer::begin_marker(const wchar_t* name)
	{
		if (!this->impl_->has_device())
		{
			return;
		}
		this->impl_->device_resources.PIXBeginEvent(name);
	}

	void Renderer::end_marker()
	{
		if (!this->impl_->has_device())
		{
			return;
		}
		this->impl_->device_resources.PIXEndEvent();
	}

	void Renderer::set_marker(const wchar_t* name)
	{
		if (!this->impl_->has_device())
		{
			return;
		}
		this->impl_->device_resources.PIXSetMarker(name);
	}
}
