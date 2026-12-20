#include "engine/app/web/canvas_cursor.h"

#include <emscripten/emscripten.h>

#include <stdexcept>

EM_JS_DEPS(labrador_canvas_cursor, "$specialHTMLTargets,$UTF8ToString");

// A temporary lease of only the canvas's cursor property. Unselected visible
// windows leave page CSS alone; teardown restores only a still-owned value.
EM_JS(void, labrador_release_canvas_cursor, (void* owner), {
	const state = Module.labradorWindowCursor;
	if (!state || (owner && state.owner !== owner)) return;
	const style = state.canvas.style;
	if (state.applied && style.getPropertyValue('cursor') === state.applied.value &&
		style.getPropertyPriority('cursor') === state.applied.priority) {
		if (state.previous) style.setProperty('cursor', state.previous, state.priority);
		else style.removeProperty('cursor');
	}
	Module.labradorWindowCursor = null;
});

EM_JS(void, labrador_track_canvas_cursor, (void* owner), {
	const canvas = specialHTMLTargets["!canvas"];
	Module.labradorWindowCursor = { owner, canvas,
		previous: canvas.style.getPropertyValue('cursor'),
		priority: canvas.style.getPropertyPriority('cursor'), applied: null };
});

EM_JS(void, labrador_apply_canvas_cursor, (void* owner, const char* shape, int visible), {
	const state = Module.labradorWindowCursor;
	if (!state || state.owner !== owner) return;
	const style = state.canvas.style;
	const changed = state.applied && (style.getPropertyValue('cursor') !== state.applied.value ||
		style.getPropertyPriority('cursor') !== state.applied.priority);
	if (!state.applied || changed) {
		state.previous = style.getPropertyValue('cursor');
		state.priority = style.getPropertyPriority('cursor');
	}
	if (visible && !shape) {
		if (state.applied && !changed) {
			if (state.previous) style.setProperty('cursor', state.previous, state.priority);
			else style.removeProperty('cursor');
		}
		state.applied = null;
		return;
	}
	style.setProperty('cursor', visible ? UTF8ToString(shape) : 'none', 'important');
	state.applied = { value: style.getPropertyValue('cursor'),
		priority: style.getPropertyPriority('cursor') };
});

namespace labrador
{
	namespace
	{
		const char* canvas_cursor_css(std::optional<CursorShape> shape)
		{
			if (!shape.has_value()) { return nullptr; }
			switch (*shape)
			{
			case CursorShape::arrow: return "default";
			case CursorShape::hand: return "pointer";
			case CursorShape::text: return "text";
			case CursorShape::crosshair: return "crosshair";
			case CursorShape::move: return "move";
			case CursorShape::not_allowed: return "not-allowed";
			}
			throw std::invalid_argument("Window cursor shape is invalid.");
		}
	}

	void WebCanvasCursor::track(void* owner, bool visible,
		std::optional<CursorShape> shape)
	{
		this->visible_ = visible;
		this->shape_ = shape;
		labrador_release_canvas_cursor(nullptr);
		labrador_track_canvas_cursor(owner);
		labrador_apply_canvas_cursor(owner, canvas_cursor_css(this->shape_),
			this->visible_ ? 1 : 0);
	}

	void WebCanvasCursor::release(void* owner)
	{
		labrador_release_canvas_cursor(owner);
	}

	void WebCanvasCursor::set_visible(void* owner, bool visible)
	{
		this->visible_ = visible;
		labrador_apply_canvas_cursor(owner, canvas_cursor_css(this->shape_),
			visible ? 1 : 0);
	}

	void WebCanvasCursor::set_shape(void* owner,
		std::optional<CursorShape> shape)
	{
		this->shape_ = shape;
		labrador_apply_canvas_cursor(owner, canvas_cursor_css(shape),
			this->visible_ ? 1 : 0);
	}
}
