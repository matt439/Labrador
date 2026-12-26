#include "engine/math/inflate.h"

#include "engine/math/scalar.h"
#include "engine/math/ericson_math.h"

#include <cmath>
#include <cstddef>
#include <span>

namespace labrador
{
	namespace detail
	{
		// Moves every edge of a convex polygon outward along its own normal by
		// `amount`, and puts each vertex back where its two offset edges meet.
		//
		// This is what Shape::inflate promises, and it is not what pushing the
		// vertices away from the centroid does. A vertex ray and the normal of
		// an edge meeting at that vertex differ by some angle, so displacing
		// the vertex by `amount` along the ray moves the edge outward by only
		// amount * cos(that angle) - less than asked, by a different factor at
		// every corner, and never enough. A collider that inflates by less
		// than it claims is the one direction Ericson singles out as
		// unacceptable (12.4, p.487): objects visibly interpenetrate while the
		// collision system correctly reports no touch.
		//
		// The true offset of a polygon by a disc has arcs at the corners.
		// Extending the edges to meet instead - a mitre - keeps the result a
		// polygon and always contains the true shape, so it errs outward,
		// which is the safe direction. T3: nobody will see the corner.
		void inflate_convex_polygon(Vector2F* points, int count, float amount)
		{
			constexpr int max_points = 4;
			if (count < 3 || count > max_points)
			{
				return;
			}

			// A polygon with no interior cannot be grown outward, because it
			// has no outward: the centroid lies on the line every vertex is
			// on, so the orientation test below scores exactly zero for every
			// edge and no normal is flipped. Left to run, a collinear triangle
			// would come out with two of its three original vertices OUTSIDE the
			// result - the one direction the contract on Shape::inflate says
			// this operation must never fail in.
			//
			// signed_area is ericson_math's answer to "does this enclose
			// anything", the same one point_in_convex_polygon and
			// test_segment_convex_polygon give. Leaving the shape alone matches the degenerate-edge
			// policy a few lines below: still contains the original, refuses
			// to invent geometry it cannot derive.
			if (!std::isfinite(amount) || !(amount > 0.0f))
			{
				return;
			}
			for (int i = 0; i < count; i++)
			{
				if (!std::isfinite(points[i].x) || !std::isfinite(points[i].y))
				{
					return;
				}
			}

			// Compute signed winding directly from a fan around points[0] in
			// double so sliver polygons at world coordinates cannot flip edge
			// normals via a rounded absolute centroid.
			double twice_area = 0.0;
			const Point2F& origin = points[0];
			for (int i = 1; i + 1 < count; i++)
			{
				twice_area += (static_cast<double>(points[i].x) - origin.x) *
					(static_cast<double>(points[i + 1].y) - origin.y) -
					(static_cast<double>(points[i].y) - origin.y) *
					(static_cast<double>(points[i + 1].x) - origin.x);
			}
			if (!std::isfinite(twice_area) || twice_area == 0.0)
			{
				return;
			}
			const double orientation = twice_area > 0.0 ? 1.0 : -1.0;

			struct Normal2D
			{
				double x = 0.0;
				double y = 0.0;
			};

			Normal2D normals[max_points];
			for (int i = 0; i < count; i++)
			{
				const Point2F& from = points[i];
				const Point2F& to = points[(i + 1) % count];
				const double edge_x = static_cast<double>(to.x) - from.x;
				const double edge_y = static_cast<double>(to.y) - from.y;
				const double length = std::hypot(edge_x, edge_y);
				if (!(length > 0.0) || !std::isfinite(length))
				{
					// A degenerate edge has no normal to offset along. Leave
					// the polygon alone rather than invent a direction.
					return;
				}

				normals[i] = Normal2D{
					(edge_y * orientation) / length,
					(-edge_x * orientation) / length
				};
			}

			Vector2F moved[max_points];
			for (int i = 0; i < count; i++)
			{
				// Vertex i is shared by the edge that ends at it and the edge
				// that starts at it. Solve the mitre offset relative to
				// points[i] to eliminate world-coordinate cancellation.
				const int previous = (i + count - 1) % count;

				const Normal2D& n0 = normals[previous];
				const Normal2D& n1 = normals[i];
				const double determinant = n0.x * n1.y - n0.y * n1.x;
				const double dot_normals = n0.x * n1.x + n0.y * n1.y;
				const double offset_amount = static_cast<double>(amount);

				double delta_x = 0.0;
				double delta_y = 0.0;
				if (determinant == 0.0 ||
					(std::abs(determinant) < default_epsilon && dot_normals > 0.0))
				{
					delta_x = n1.x * offset_amount;
					delta_y = n1.y * offset_amount;
				}
				else
				{
					delta_x = offset_amount * (n1.y - n0.y) / determinant;
					delta_y = offset_amount * (n0.x - n1.x) / determinant;
				}

				moved[i] = Vector2F(
					static_cast<float>(static_cast<double>(points[i].x) + delta_x),
					static_cast<float>(static_cast<double>(points[i].y) + delta_y));
				if (!std::isfinite(moved[i].x) || !std::isfinite(moved[i].y))
				{
					return;
				}
			}

			for (int i = 0; i < count; i++)
			{
				points[i] = moved[i];
			}
		}
	}
}
