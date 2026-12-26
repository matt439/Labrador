#pragma once

#include "engine/math/vector2i.h"
#include "engine/render/vulkan/vulkan_device.h"

#include <cstdint>
#include <memory>
#include <vector>

// The Vulkan instance, the device, the surface, the swapchain and the timeline.
//
// THE PART OF AN API THAT IS NOT ABOUT DRAWING, which is what
// engine/render/SEAM.md#4 says a backend's fourth translation unit is for.
// D3D11 has one of these, and the GL folder has one per context
// (wgl_context.cpp, sdl_context.cpp or web_context.cpp, one per build); this
// is the same kind of file, holding everything that exists before a frame does
// and outlives every frame after it. It is written the way CONVENTIONS says -
// snake_case, trailing underscore on privates, accessors named for the noun -
// because nothing here is vendored and nothing has another style to preserve.
//
// WHAT THIS BACKEND OWNS THAT NO OTHER ONE DOES, and it is one thing rather
// than a list: THE IMAGE THE FRAME IS DRAWN INTO IS NOT A SWAPCHAIN IMAGE. On
// the other three, "the back buffer" and "the thing the presentation engine
// hands out" are the same object - a DXGI buffer, or a GL context's default
// framebuffer. Here they are two, and every awkward property of this API's
// presentation model follows from insisting they are one:
//
//  - A Vulkan swapchain image must be ACQUIRED before it is drawn into and
//    PRESENTED to give it back. tests/render/pixel_tests.cpp presents almost
//    none of the frames it draws - only the cases about presenting do, the
//    one that walks the far end of read_back_buffer's interval ("a frame may
//    be read back and then presented") and the one that walks the order an
//    in-Application capture produces. Every other frame is deliberately never
//    presented, because presenting a flip-model swap chain discards what it
//    wants to read, so a backend that acquired per frame would block on the
//    third one for ever - a run of frames that never present is longer than
//    any swapchain has images. The seam permits a frame that is submitted and
//    never presented (renderer.h, begin_frame); a swapchain image does not.
//  - A Win32 surface reports minImageExtent == maxImageExtent == the window's
//    client area, so a swapchain CANNOT be a size other than the window's.
//    renderer.h's back_buffer_size says Direct3D 11 "answers the size it was
//    told and lets Present stretch", and that a drag-resize is exactly when
//    the two disagree. A swapchain cannot be in that state.
//  - VK_ERROR_OUT_OF_DATE_KHR comes back from acquire and from present with no
//    window message anywhere near it. docs/port/android.md calls this the term
//    this backend exists to stress.
//
// SO THE COLOUR TARGET IS THE ENGINE'S AND THE SWAPCHAIN IS THE PRESENTATION
// ENGINE'S, and the frame ends with a blit from the first into the second.
// Every one of the three above dissolves: a frame that is never presented never
// touches a swapchain image; the colour target is exactly the size the shell
// said, so the stretch happens in the blit exactly as DXGI_SCALING_STRETCH does
// it next door; and out-of-date news is answered inside present() by remaking a
// swapchain, because what it invalidates is not what the seam calls the back
// buffer. That last is the answer to the question docs/port/android.md left
// open - the seam's resize contract has the right shape, and this backend is
// what tested it - and the cost is one full-screen blit per present, which for
// an engine that draws textured quads is not what a frame spends its time on.
//
// TIMELINE SYNCHRONISATION, AND THAT IS WHY THE FLOOR IS 1.2. A VkSemaphore
// of type TIMELINE is a monotonic counter the queue signals and the CPU waits
// on a value of. So this file keeps one counter and a value per frame in
// flight: a slot is reused only after waiting for the value signalled by its
// previous submission. Timeline semaphores are core in Vulkan 1.2 (2020);
// binary semaphores and fences would express the same thing in three objects
// and two rules, and the presentation engine still needs binary ones - which
// is why both kinds are below.

namespace labrador
{
	class DeviceResources
	{
	public:
		// HOW MANY FRAMES THE CPU MAY RUN AHEAD. Three keeps a heavy GPU fed;
		// two is the right size for a 2D sprite engine targeting the low tier,
		// where a third slot would add a command pool, vertex buffer and
		// transform ring nobody asked for.
		//
		// IT IS NOT THE SWAPCHAIN IMAGE COUNT HERE. The presentation engine
		// says how many images it has and this backend takes what it is given,
		// because the frame is not drawn into one of them - see the top of
		// this file.
		//
		// The samples and LineSweeperFrameBench repeatedly wrap this ring.
		// Native presentation_lifecycle_tests.cpp also presents several frames
		// without per-frame read-back, exercising renderer-owned reuse, resize
		// and destruction waits. Run it with synchronization validation using
		// docs/review/vulkan/'s settings. Even without read-back drains, a run
		// does not prove the GPU remains busy at each boundary. Reusing a slot
		// waits for its earlier submission; that does not establish how many
		// swapchain images exist or whether both frames execute concurrently.
		static const int frame_count = 2;

		// Everything one frame in flight owns.
		struct Frame
		{
			// One pool, reset whole at the top of the frame rather than one
			// buffer freed at a time. That is what a pool is for, and it is
			// safe exactly because wait_for_frame has already run.
			VkCommandPool command_pool = VK_NULL_HANDLE;
			VkCommandBuffer commands = VK_NULL_HANDLE;

			// Signalled by the presentation engine when the image it handed out
			// is ready to be written. Per frame in flight, because a wait on it
			// is outstanding until the submit that consumes it finishes.
			VkSemaphore acquired = VK_NULL_HANDLE;

			// The vertices of every view of this frame, copied in at submit()
			// and grown rather than wrapped, so recorded draws never overwrite
			// memory in use.
			VulkanBuffer vertices;

			// One padded float4 per run, which is what the sprite shader reads
			// at b0, then - with a post chain - the post frame's cbuffer after
			// the last run's slot (renderer.cpp, submit).
			VulkanBuffer transforms;

			// Descriptor sets are allocated per run and thrown away with the
			// frame, so the pools are reset rather than freed. They grow: a
			// frame with more runs than the last takes another pool and keeps
			// it, which is cheaper than a cap nobody can pick correctly.
			std::vector<VkDescriptorPool> descriptor_pools;
			size_t descriptor_pool_in_use = 0;

			// How many sets have come out of the pool in use. Counted rather
			// than discovered from VK_ERROR_OUT_OF_POOL_MEMORY, because a loop
			// that reacts to a failure has to be sure the next attempt can
			// succeed - and a loop that takes a fresh pool every time one
			// refuses would spin for ever against a driver that refused for any
			// other reason. A pool holds a known number; this is how many of
			// them are gone (T3: take the simpler model).
			uint32_t descriptor_sets_taken = 0;

			// The timeline value that, once reached, means everything ever
			// submitted while this index was current has finished.
			uint64_t timeline_value = 0;
		};

		DeviceResources();
		~DeviceResources();

		DeviceResources(const DeviceResources&) = delete;
		DeviceResources& operator=(const DeviceResources&) = delete;
		DeviceResources(DeviceResources&&) = delete;
		DeviceResources& operator=(DeviceResources&&) = delete;

		// Called when the shell hands its window over, before anything else.
		void set_window(void* window, int width, int height);
		void teardown_device();

		// Startup classifies unmet device requirements separately. Recovery
		// leaves those failures under the existing runtime-error contract.
		void create_device_resources(bool startup = false);
		void create_window_size_dependent_resources();

		// Whether anything was rebuilt, which is what the seam asks for.
		bool window_size_changed(int width, int height);

		void handle_device_lost();

		// Borrowed; Renderer::Impl owns this object and outlives it.
		void register_device_notify(VulkanDeviceNotify* notify)
		{
			this->notify_ = notify;
		}

		// --- The frame's command buffer --------------------------------------

		// The frame's command buffer, begun if it is not already recording.
		// Returns the same buffer either way, which is what makes it idempotent
		// WITHIN one operation: the barrier and the clear of a begin_frame are
		// two calls to this and one buffer, as are the transition, the copy and
		// the transition back of a read-back.
		//
		// AND IT IS EXACTLY HOW ONE ENTRY POINT ADDS TO WHAT AN EARLIER ONE
		// RECORDED, WHICH IS THIS BACKEND'S FRAME SHAPE. Here begin_frame and
		// every submit return with recording_ still true, and execute() is
		// called from present() and read_back_buffer alone: one buffer holds
		// the whole frame and goes to the queue once. That is cheaper, and it
		// is why abandon_commands has a layout to think about and why the
		// barrier that opens a frame has to order itself against the previous
		// frame's submit.
		VkCommandBuffer commands();

		// Like commands(), but returns false if wait_for_frame() hit
		// VK_ERROR_DEVICE_LOST and rebuilt a replacement device instead of
		// opening a fresh command buffer on that replacement device.
		bool try_commands(VkCommandBuffer& out);

		bool is_recording() const noexcept { return this->recording_; }

		void begin_debug_marker(const char* name);
		void end_debug_marker();
		void set_debug_marker(const char* name);

		// Marks initial Renderer::create_device() startup so
		// create_window_size_dependent_resources() throws instead of entering
		// handle_device_lost() before the renderer and shell finish init.
		void set_creating_device(bool creating) noexcept
		{
			this->creating_device_ = creating;
		}

		// Ends and submits it, and moves the timeline on. Does nothing if
		// nothing opened it.
		//
		// `wait` and `signal` are the presentation engine's binary semaphores
		// and are null for every submit but the one that ends in a present -
		// which is the only submit that touches a swapchain image.
		//
		// ANSWERS FALSE WHEN THE DEVICE WAS LOST, having rebuilt everything on
		// the way out. That is not a courtesy: the caller that passes semaphores
		// is present(), and the semaphores it is about to hand vkQueuePresentKHR
		// belong to a swapchain the rebuild has destroyed. A present waiting on
		// a semaphore nothing will ever signal is a hang rather than an error.
		bool execute(VkSemaphore wait = VK_NULL_HANDLE,
			VkPipelineStageFlags wait_stage = 0,
			VkSemaphore signal = VK_NULL_HANDLE);

		// Throws away whatever the frame's command buffer holds without
		// executing any of it, by resetting the pool it was allocated from.
		// Two callers, and they want it for the same reason: a frame nobody
		// will submit (begin_frame) and a frame whose colour target is about to
		// be destroyed (window_size_changed).
		//
		// AND IT FORGETS THE TRACKED LAYOUT ONLY WHEN SOMETHING WAS ACTUALLY
		// RECORDED. The begin_frame caller runs every frame and usually
		// discards nothing, where the member is still true and throwing it away
		// makes the next frame's opening barrier order nothing at all. The
		// function says the whole of it.
		void abandon_commands();

		// Acquires a swapchain image, blits the colour target into it, presents
		// it, and moves to the next frame in flight. The whole of what this
		// backend does with a swapchain is in here.
		//
		// FIFO supplies back-pressure, not a bound of one refresh period on
		// this call. Acquire uses an infinite timeout and may wait for an image;
		// it may also return before the acquired semaphore signals. execute()
		// waits on that semaphore on the GPU before transferring into the image,
		// so a delayed presentation engine can instead delay the submission's
		// timeline signal and surface at wait_for_frame() when its slot is reused.
		// A short present() does not establish that the GPU finished the frame.
		void present();

		// Renderer::set_vsync's answer. A change is a different present mode,
		// and a present mode belongs to the swapchain, so the next present()
		// remakes it before it acquires - the same rebuild an out-of-date
		// swapchain gets, with the frame it was presenting kept.
		void set_vsync(bool vsync) noexcept;
		bool vsync() const noexcept { return this->vsync_; }

		// The mode the current swapchain was made with: "fifo", "mailbox" or
		// "immediate". FIFO until there has been a swapchain to make.
		const char* present_mode_name() const noexcept;

		// --- The timeline, and the whole of what this backend owes it ---------

		// Blocks until everything submitted against THIS frame index has
		// finished. Called once at the top of a frame, before anything resets a
		// command pool or overwrites a vertex buffer.
		// This waits on the submission's timeline, not on vkAcquireNextImageKHR;
		// its duration includes any GPU work and semaphore waits delaying that
		// submission. CPU timing alone cannot distinguish those causes.
		// Returns false if VK_ERROR_DEVICE_LOST triggered recovery (resetting
		// frame_index_ to 0), and true otherwise.
		bool wait_for_frame();

		// Blocks until the queue has finished everything. NOT A FRAME-PATH
		// CALL: it is what a load, a read-back and a resize use, each of which
		// is already a stall by construction.
		void wait_for_gpu();

		// THE SAME WAIT, FOR THE PLACES WHERE THROWING DOES MORE DAMAGE THAN
		// THE FAILURE IT REPORTS - two destructors, which are implicitly
		// noexcept, and the resize path, which is reached from a window
		// procedure with nowhere above it to catch. Answers false instead;
		// T6 is not a licence for throwing on the way out.
		bool try_wait_for_gpu() noexcept;

		// --- What the renderer needs to know ----------------------------------

		const std::shared_ptr<VulkanDevice>& shared_device() const
		{
			return this->owner_;
		}

		VkDevice device() const
		{
			return this->owner_ ? this->owner_->device : VK_NULL_HANDLE;
		}

		const VulkanDevice& owner() const { return *this->owner_; }

		// The pass every view draws in: one colour attachment that it loads.
		VkRenderPass render_pass() const { return this->render_pass_; }

		// The post stage's pass on the colour target, which differs from the
		// one above only in discarding what it finds, so it takes the same
		// framebuffer and the same pipelines.
		VkRenderPass output_render_pass() const
		{
			return this->output_render_pass_;
		}

		VkFramebuffer framebuffer() const { return this->colour_.target.framebuffer; }
		VkImage colour_target() const { return this->colour_.target.image; }
		VkExtent2D colour_extent() const { return this->colour_extent_; }

		// THE POST STAGE'S SCENE TARGET (docs/effects.md#4.5): the colour
		// target's size and format, made while a chain wants it and remade
		// with the colour target on a resize and a device loss. With it, the
		// processed views draw here and the post pass samples it into the
		// colour target, which stays what present copies and read-back reads.
		// Called outside a frame; releasing it waits for the GPU.
		void set_scene_target(bool wanted);
		bool has_scene_target() const
		{
			return this->scene_.target.image != VK_NULL_HANDLE;
		}
		VkImage scene_target() const { return this->scene_.target.image; }
		VkImageView scene_view() const { return this->scene_.target.view; }
		VkFramebuffer scene_framebuffer() const
		{
			return this->scene_.target.framebuffer;
		}

		Frame& frame()
		{
			return this->frames_[static_cast<size_t>(this->frame_index_)];
		}

		Vector2I output_size() const { return this->output_size_; }

		// WHAT LAYOUT THE COLOUR TARGET IS IN, TRACKED RATHER THAN ASSUMED:
		// it is the one resource whose state depends on what the client did
		// rather than on where in the frame we are. A frame that is read back leaves it having
		// been a transfer source, a frame that is presented leaves it having
		// been one too, and a frame that is neither leaves it a colour
		// attachment. A barrier from the wrong assumed layout is a validation
		// error on a good day and a corrupt frame on a bad one.
		// The stage and the access on BOTH sides come from the layouts, which
		// is why this takes one argument where a hand-written barrier takes
		// six. A barrier whose masks disagree with the layouts it names is the
		// class of mistake that produces a frame that is right on one driver
		// and torn on another, and there is one place here to get it right.
		void transition_colour(VkImageLayout layout);

		VkImageLayout colour_layout() const { return this->colour_.layout; }

		// The colour target has just been left in `layout` by a render pass
		// whose finalLayout says so, without a barrier this class recorded.
		void set_colour_layout(VkImageLayout layout)
		{
			this->colour_.layout = layout;
		}

		// The same two, for the scene target.
		void transition_scene(VkImageLayout layout);
		void set_scene_layout(VkImageLayout layout)
		{
			this->scene_.layout = layout;
		}

		// Room for `bytes` in this frame's vertex or transform buffer, taking a
		// bigger one if there is not. Called from submit(), which is single-
		// threaded and past wait_for_frame - the two facts that make destroying
		// the old one safe.
		void reserve_vertices(VkDeviceSize bytes);
		void reserve_transforms(VkDeviceSize bytes);

		// One descriptor set for one run, from this frame's pools. Takes
		// another pool when the current one is full.
		VkDescriptorSet allocate_descriptor_set(VkDescriptorSetLayout layout);

		// A command buffer for work that is not a frame's - a texture upload, a
		// buffer fill at device creation. Ended, submitted and waited for by
		// end_upload, because both callers are load paths and are stalls by
		// construction (engine/render/resource_factory.h).
		VkCommandBuffer begin_upload();
		void end_upload(VkCommandBuffer commands);

	private:
		// An engine-owned image the frame draws into, and where its layout
		// stands. `layout` is where the recorded commands will have left it;
		// `layout_submitted` is where the executed ones have left it already.
		// They differ for exactly as long as a command buffer is open, and
		// abandon_commands is the function that has to tell them apart - a
		// frame thrown away takes its transitions with it and leaves the
		// second, whatever else it recorded first. execute() and
		// abandon_commands commit or reset EVERY tracked image.
		struct TrackedImage
		{
			VulkanImageTarget target;
			VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
			VkImageLayout layout_submitted = VK_IMAGE_LAYOUT_UNDEFINED;
		};

		// Blocks until the timeline reaches `value`, answering the wait's
		// VkResult. wait_for_frame, wait_for_gpu and try_wait_for_gpu each
		// decide what to wait for and what a failure means.
		VkResult wait_for_value(uint64_t value) noexcept;

		void create_frames();
		VkRenderPass create_render_pass(VkAttachmentLoadOp load) const;

		// The colour target, and the scene target with it when a chain wants
		// one.
		void create_colour_target();
		void create_scene_image();

		// An image of colour_extent_ and colour_format_, its memory, its view
		// and a framebuffer against render_pass_. `what` names it in a throw.
		// create_vulkan_image_target destroys any partial handles before
		// rethrowing, leaving `target` untouched on failure.
		void create_tracked_image(TrackedImage& target,
			const VkExtent2D& extent, VkImageUsageFlags usage,
			const char* what);
		void destroy_tracked_image(TrackedImage& target);

		// The one barrier transition_colour and transition_scene record.
		void transition(TrackedImage& target, VkImageLayout layout);

		// ANSWERS FALSE WHEN THE DEVICE OR SURFACE WAS LOST during runtime
		// (outside initial device creation and active recovery). A minimised
		// window is not a failure: it answers true, having RELEASED the
		// swapchain rather than kept one it cannot use - which is what makes
		// present()'s null-swapchain branch reachable at all.
		bool create_swapchain();
		bool choose_swapchain_format(VkSurfaceFormatKHR& out,
			bool allow_recovery) const;
		VkCompositeAlphaFlagBitsKHR choose_composite_alpha(
			const VkSurfaceCapabilitiesKHR& capabilities) const;
		void create_present_semaphores(size_t count);

		void present_without_swapchain();
		bool acquire_swapchain_image(uint32_t& image, bool& suboptimal);
		void record_present_transfer(VkCommandBuffer commands, uint32_t image);

		// FIFO when vsync is on; otherwise the first of MAILBOX and IMMEDIATE
		// this surface offers, and FIFO when it offers neither.
		bool choose_present_mode(VkPresentModeKHR& out,
			bool allow_recovery) const;

		// Whether the surface has any area to present into, asked of the
		// surface rather than of the shell. Restore may arrive without a size
		// change (e.g., same pre-minimize size or during in_sizemove).
		// On surface or device loss, returns false and triggers recovery (when
		// callers handle loss) rather than silently swallowing the error.
		enum class SurfaceAreaState : uint8_t
		{
			zero,
			has_area,
			lost,
		};
		SurfaceAreaState query_surface_area() const;
		bool surface_has_area() const noexcept;

		// The swapchain alone, waited for and remade. What present() does about
		// VK_ERROR_OUT_OF_DATE_KHR, and deliberately NOT
		// create_window_size_dependent_resources: the colour target is the
		// frame that was just drawn, and a presentation engine declaring its
		// own images stale is no reason to throw it away.
		//
		// Answers false on a device loss, having rebuilt everything - which
		// includes the command buffer of the frame the caller was presenting.
		bool rebuild_swapchain();

		void destroy_swapchain();
		void destroy_colour_target();
		void destroy_frames();

		// Everything this object made against the device, and then its
		// reference to the device itself. The destructor and
		// handle_device_lost each wait for the GPU before calling it; it does
		// not wait.
		void destroy_device_objects();

		std::shared_ptr<VulkanDevice> owner_;

		void* window_ = nullptr;
		VkSurfaceKHR surface_ = VK_NULL_HANDLE;

		VkSwapchainKHR swapchain_ = VK_NULL_HANDLE;
		VkFormat swapchain_format_ = VK_FORMAT_UNDEFINED;

		// What set_vsync asked, the mode create_swapchain chose for it, and
		// whether the swapchain has yet to be remade to match. Off prefers
		// MAILBOX, then IMMEDIATE, and falls back to FIFO, the one mode every
		// surface offers (SEAM.md#6).
		bool vsync_ = true;
		bool present_mode_stale_ = false;
		VkPresentModeKHR present_mode_ = VK_PRESENT_MODE_FIFO_KHR;
		VkExtent2D swapchain_extent_ = { 0, 0 };
		std::vector<VkImage> swapchain_images_;

		// One per swapchain image rather than one per frame in flight, which is
		// the difference between a correct wait and a nearly correct one: a
		// present semaphore may not be reused until the present that waits on
		// it has finished with it, and the presentation engine decides which
		// image comes back when.
		std::vector<VkSemaphore> presentable_;

		// The image the frame is drawn into, which is not a swapchain image.
		// See the top of this file.
		TrackedImage colour_;
		VkExtent2D colour_extent_ = { 0, 0 };

		// The post stage's scene target, the same extent and format, and
		// whether a chain wants it. The flag outlives the image, so a resize
		// and a device loss remake it.
		TrackedImage scene_;
		bool scene_wanted_ = false;

		// B8G8R8A8_UNORM, which matches Direct3D 11's back buffer and what a
		// Win32 surface always offers. Matching it costs nothing and keeps
		// read_back_buffer's swizzle the same across both APIs.
		VkFormat colour_format_ = VK_FORMAT_B8G8R8A8_UNORM;

		VkRenderPass render_pass_ = VK_NULL_HANDLE;
		VkRenderPass output_render_pass_ = VK_NULL_HANDLE;

		VkCommandPool upload_pool_ = VK_NULL_HANDLE;

		VkSemaphore timeline_ = VK_NULL_HANDLE;
		uint64_t timeline_value_ = 0;

		Frame frames_[frame_count];
		int frame_index_ = 0;
		bool recording_ = false;
		int marker_depth_ = 0;

		// Whether this frame's command buffer has already been to the queue.
		//
		// ONE CALLER MAKES IT TRUE AND IT IS THE ONE THE SEAM NAMES.
		// read_back_buffer submits mid-frame and waits, because copying a GPU
		// image out is a stall by construction - and end_frame then wants the
		// same buffer again. A command buffer allocated from a pool without
		// VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT may only be begun
		// from the INITIAL state, so reopening it after a submit is not a
		// begin: it is a wait and a pool reset first. commands() does both, and
		// this is how it knows to.
		bool submitted_ = false;
		bool recovering_device_ = false;
		bool creating_device_ = false;

		Vector2I output_size_{ 1, 1 };

		VulkanDeviceNotify* notify_ = nullptr;
	};
}
