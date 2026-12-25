#pragma once

#include "engine/core/handle.h"
#include "engine/core/name_index.h"

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace labrador
{
	// Named elements stored by value, resolved to handles once and then read by
	// index. The same names-in, handles-out bargain as Registry, for the case
	// where the elements are part of a larger asset rather than assets in their
	// own right: a sprite sheet's frames and animation strips.
	//
	// Registry is the one to reach for when the entries have independent
	// lifetimes - when something can be released and reloaded underneath a live
	// handle. A NameTable is filled once by a loader and is const thereafter, so
	// it stores elements directly: one allocation for the lot, contiguous, and no
	// indirection on the read.
	//
	// Because it never grows after loading, references into it are stable, which
	// is what lets a caller hold a `const Element&` across a frame.
	template <typename Element>
	class NameTable
	{
	public:
		// `kind` names the element type in error messages: "sprite frame",
		// "animation strip". Stored, not copied - pass a literal.
		explicit NameTable(const char* kind) : kind_(kind) {}

		// Load-time only. A repeated name replaces the earlier element and keeps
		// its index, so no handle resolved from this table is ever left dangling.
		// If storing a new element throws, its name is not retained.
		void add(const std::string& name, Element element)
		{
			const std::optional<int> found = this->names_.find(name);
			if (found)
			{
				this->elements_[static_cast<size_t>(*found)] =
					std::move(element);
				return;
			}

			this->names_.claim(name, static_cast<int>(this->elements_.size()),
				[this, &element]()
				{
					this->elements_.push_back(std::move(element));
				});
		}

		// Throws std::out_of_range naming the element and the kind if the table
		// has no such name - a sheet asked for a frame it does not contain is a
		// content bug, and it should say so at load rather than draw nothing.
		Handle<Element> resolve(std::string_view name) const
		{
			const std::optional<int> found = this->names_.find(name);
			if (!found)
			{
				throw std::out_of_range(std::string("no ") + this->kind_ +
					" named '" + std::string(name) + "'");
			}
			return Handle<Element>(*found);
		}

		// The per-frame read: a bounds check and an index. Throws rather than
		// return a reference to nothing.
		const Element& get(Handle<Element> element_handle) const
		{
			const size_t index = static_cast<size_t>(element_handle.index());
			if (!element_handle.valid() || index >= this->elements_.size())
			{
				throw std::out_of_range(std::string("unresolved ") + this->kind_ +
					" handle");
			}
			return this->elements_[index];
		}

		bool contains(std::string_view name) const
		{
			return this->names_.find(name).has_value();
		}

		size_t size() const noexcept
		{
			return this->elements_.size();
		}

		bool empty() const noexcept
		{
			return this->elements_.empty();
		}

	private:
		const char* kind_ = nullptr;
		detail::NameIndex names_;
		std::vector<Element> elements_;
	};
}
