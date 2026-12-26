#include "engine/collision/resolve.h"

#include <cmath>
#include <stdexcept>
#include <string>

namespace labrador
{
	Vector2F separation(const Vector2F& normal, float penetration)
	{
		return normal * -penetration;
	}

	namespace
	{
		void require_unit(const Vector2F& vector, const char* caller,
			const char* name)
		{
			// Squared, so this costs no square root. 1e-3 on the squared length
			// is about 5e-4 on the length, which is still far wider than what
			// normalising leaves behind - deliberately, since the point is to
			// catch a vector that was never normalised, not to police the last
			// bit of one that was.
			const double length_squared =
				static_cast<double>(vector.x) * vector.x +
				static_cast<double>(vector.y) * vector.y;
			if (!(std::abs(length_squared - 1.0) <= 0.001))
			{
				throw std::invalid_argument(
					std::string(caller) + ": " + name +
					" must be unit length, and its length is " +
					std::to_string(std::sqrt(length_squared)));
			}
		}
	}

	Vector2F separation_along(const Vector2F& normal, float penetration,
		const Vector2F& axis)
	{
		require_unit(normal, "separation_along", "normal");
		require_unit(axis, "separation_along", "axis");

		if (!(penetration > 0.0f) || !std::isfinite(penetration))
		{
			// Written as "not greater than", so a NaN penetration is caught
			// here rather than multiplied into a position.
			throw std::invalid_argument(
				"separation_along: penetration must be finite and greater than zero, and "
				"it is " + std::to_string(penetration));
		}

		const double along =
			static_cast<double>(normal.x) * axis.x +
			static_cast<double>(normal.y) * axis.y;
		if (std::abs(along) < static_cast<double>(min_axis_alignment))
		{
			if (along == 0.0)
			{
				throw std::invalid_argument(
					"separation_along: axis is perpendicular to the normal and "
					"cannot separate an overlap of " +
					std::to_string(penetration) +
					". Use separation() to move along the normal itself.");
			}
			throw std::invalid_argument(
				"separation_along: axis is too far from the normal to separate "
				"this contact - dot is " + std::to_string(along) +
				", which would need a translation " +
				std::to_string(std::abs(static_cast<double>(penetration) / along)) +
				" long to close an overlap of " + std::to_string(penetration) +
				". Use separation() to move along the normal itself.");
		}

		const double scale = -static_cast<double>(penetration) / along;
		const Vector2F result(
			static_cast<float>(static_cast<double>(axis.x) * scale),
			static_cast<float>(static_cast<double>(axis.y) * scale));
		if (!std::isfinite(result.x) || !std::isfinite(result.y))
		{
			throw std::invalid_argument(
				"separation_along: separation vector overflowed finite float range");
		}
		return result;
	}

	Vector2F slide(const Vector2F& velocity, const Vector2F& normal)
	{
		if (!std::isfinite(velocity.x) || !std::isfinite(velocity.y))
		{
			throw std::invalid_argument("slide: velocity must be finite");
		}
		require_unit(normal, "slide", "normal");

		const double into_surface =
			static_cast<double>(velocity.x) * normal.x +
			static_cast<double>(velocity.y) * normal.y;
		if (into_surface <= 0.0)
		{
			return velocity;
		}

		return Vector2F(
			static_cast<float>(static_cast<double>(velocity.x) - normal.x * into_surface),
			static_cast<float>(static_cast<double>(velocity.y) - normal.y * into_surface));
	}
}
