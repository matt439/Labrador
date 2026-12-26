#include "engine/math/scalar.h"

#include "engine/math/vector2f.h"

#include <cmath>

namespace labrador
{

	float clamp(float value, float min, float max)
	{
		if (value < min)
		{
			return min;
		}
		else if (value > max)
		{
			return max;
		}
		else
		{
			return value;
		}
	}
	bool are_equal(float a, float b, float epsilon)
	{
		return std::fabs(a - b) < epsilon;
	}
	bool are_equal(const Vector2F& a, const Vector2F& b, float epsilon)
	{
		return are_equal(a.x, b.x, epsilon) && are_equal(a.y, b.y, epsilon);
	}

	float lerp(float a, float b, float t)
	{
		return std::lerp(a, b, t);
	}

}
