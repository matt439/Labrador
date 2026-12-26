#include "engine/ui/navigation.h"

#include "engine/ui/widget.h"
#include "engine/math/vector2f.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace labrador
{
	namespace
	{
		// Screen space: x grows right, y grows *down*. "up" is therefore
		// decreasing y, which is the one thing about this file worth reading
		// twice.
		Direction opposite(Direction direction)
		{
			switch (direction)
			{
			case Direction::up:    return Direction::down;
			case Direction::down:  return Direction::up;
			case Direction::left:  return Direction::right;
			case Direction::right: return Direction::left;
			case Direction::none:
			default:               return Direction::none;
			}
		}

		// Clear space between the two boxes in `direction`: how far you would
		// have to travel from `from`'s leading edge to reach `to`'s trailing
		// one. Negative when `to` is not ahead at all.
		//
		// Edges, not centres: rule 1 in navigation.h says why.
		float gap(const RectangleF& from, const RectangleF& to,
			Direction direction)
		{
			switch (direction)
			{
			case Direction::up:    return from.top() - to.bottom();
			case Direction::down:  return to.top() - from.bottom();
			case Direction::left:  return from.left() - to.right();
			case Direction::right: return to.left() - from.right();
			case Direction::none:
			default:               return -1.0f;
			}
		}

		// Distance between centres on the axis *across* the direction of
		// travel. Ranks candidates that are equally far ahead: in a grid it is
		// what makes "down" find the cell below rather than the one below and
		// across.
		float cross_distance(const RectangleF& from, const RectangleF& to,
			Direction direction)
		{
			const Vector2F a = from.center();
			const Vector2F b = to.center();
			switch (direction)
			{
			case Direction::up:
			case Direction::down:  return std::abs(b.x - a.x);
			case Direction::left:
			case Direction::right: return std::abs(b.y - a.y);
			case Direction::none:
			default:               return 0.0f;
			}
		}

		// The box's size along the axis of travel.
		float extent(const RectangleF& box, Direction direction)
		{
			switch (direction)
			{
			case Direction::up:
			case Direction::down:  return box.height;
			case Direction::left:
			case Direction::right: return box.width;
			case Direction::none:
			default:               return 0.0f;
			}
		}

		// How much overlap on the axis of travel still counts as "ahead".
		//
		// Requiring a candidate to clear `from` completely is too strict for
		// real menus: a menu that spaces its rows 85px apart in a
		// 48pt font, and a font whose line spacing came out slightly larger
		// than the gap would leave every row fractionally overlapping its
		// neighbour - and navigation would stop entirely rather than
		// degrading. Half of the smaller box is a wide margin against that
		// and still nowhere near enough to let a ragged-right column, whose
		// rows overlap almost completely on the horizontal axis, answer a
		// press to the left or right.
		float overlap_tolerance(const RectangleF& from, const RectangleF& to,
			Direction direction)
		{
			return 0.5f * std::min(extent(from, direction),
				extent(to, direction));
		}

		bool is_invalid_box(const RectangleF& box)
		{
			return !std::isfinite(box.x) || !std::isfinite(box.y) ||
				!std::isfinite(box.width) || !std::isfinite(box.height) ||
				!std::isfinite(box.right()) || !std::isfinite(box.bottom()) ||
				!(box.width > 0.0f && box.height > 0.0f);
		}

		template <typename BoxAt>
		int find_nearest_index(const RectangleF& from,
			Direction direction,
			int count,
			BoxAt box_at,
			bool wrap,
			bool skip_equal_box)
		{
			if (direction == Direction::none || is_invalid_box(from))
			{
				return -1;
			}
			const Direction back = opposite(direction);
			constexpr float gap_tie_tolerance = 2.0f;

			// Pass 1: anchor tolerance bands to the global min_ahead and
			// max_behind so candidate registration order cannot drift the band.
			bool have_forward = false;
			float min_ahead = 0.0f;
			bool have_wrapped = false;
			float max_behind = 0.0f;
			for (int i = 0; i < count; ++i)
			{
				const RectangleF candidate = box_at(i);
				if (is_invalid_box(candidate) || (skip_equal_box && candidate == from))
				{
					continue;
				}
				const float tolerance = -overlap_tolerance(from, candidate, direction);
				const float ahead = gap(from, candidate, direction);
				if (ahead >= tolerance)
				{
					if (!have_forward || ahead < min_ahead)
					{
						have_forward = true;
						min_ahead = ahead;
					}
					continue;
				}
				if (!wrap)
				{
					continue;
				}
				const float behind = gap(from, candidate, back);
				if (behind >= tolerance)
				{
					if (!have_wrapped || behind > max_behind)
					{
						have_wrapped = true;
						max_behind = behind;
					}
				}
			}

			if (!have_forward && (!wrap || !have_wrapped))
			{
				return -1;
			}

			// Pass 2: rank candidates inside the fixed tolerance band
			// lexicographically by (cross, gap, index).
			int best = -1;
			float best_cross = 0.0f;
			float best_gap = 0.0f;
			for (int i = 0; i < count; ++i)
			{
				const RectangleF candidate = box_at(i);
				if (is_invalid_box(candidate) || (skip_equal_box && candidate == from))
				{
					continue;
				}
				const float tolerance = -overlap_tolerance(from, candidate, direction);
				if (have_forward)
				{
					const float ahead = gap(from, candidate, direction);
					if (ahead < tolerance || ahead > min_ahead + gap_tie_tolerance)
					{
						continue;
					}
					const float cross = cross_distance(from, candidate, direction);
					if (best < 0 || cross < best_cross ||
						(cross == best_cross && ahead < best_gap))
					{
						best = i;
						best_cross = cross;
						best_gap = ahead;
					}
				}
				else
				{
					const float ahead = gap(from, candidate, direction);
					if (ahead >= tolerance)
					{
						continue;
					}
					const float behind = gap(from, candidate, back);
					if (behind < tolerance || behind < max_behind - gap_tie_tolerance)
					{
						continue;
					}
					const float cross = cross_distance(from, candidate, direction);
					if (best < 0 || cross < best_cross ||
						(cross == best_cross && behind > best_gap))
					{
						best = i;
						best_cross = cross;
						best_gap = behind;
					}
				}
			}
			return best;
		}
	}

	int nearest_in_direction(const RectangleF& from,
		Direction direction,
		const std::vector<RectangleF>& candidates,
		bool wrap)
	{
		return find_nearest_index(from, direction,
			static_cast<int>(candidates.size()),
			[&candidates](int index) -> RectangleF
			{
				return candidates[static_cast<size_t>(index)];
			},
			wrap, true);
	}

	UiWidget* nearest_in_direction(const UiWidget& from,
		Direction direction,
		const std::vector<UiWidget*>& candidates,
		bool wrap)
	{
		// Exclude `from` by pointer before delegating with skip_equal_box =
		// false (distinct widgets sharing `from.bounds()` are already
		// non-navigable under the edge-gap rule).
		const int index = find_nearest_index(from.bounds(), direction,
			static_cast<int>(candidates.size()),
			[&from, &candidates](int i) -> RectangleF
			{
				const UiWidget* candidate = candidates[static_cast<size_t>(i)];
				return (candidate == nullptr || candidate == &from)
					? RectangleF::zero : candidate->bounds();
			},
			wrap, false);
		return index < 0 ? nullptr : candidates[static_cast<size_t>(index)];
	}
}
