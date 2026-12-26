#include "engine/math/ericson_math.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace labrador
{
	namespace
	{
	}


	// Whether boxes a and b overlap, boundaries included.
	bool test_AABB_AABB(const RectangleF& a,
		const RectangleF& b)
	{
		if (a.width < 0.0f || a.height < 0.0f ||
			b.width < 0.0f || b.height < 0.0f)
		{
			return false;
		}

		// Promote bounds to double so large finite boxes do not overflow
		// x + width to +inf while preserving +inf extents produced by valid
		// finite circles whose doubled radius overflows float32.
		const double a_min_x = static_cast<double>(a.x);
		const double a_max_x = a_min_x + static_cast<double>(a.width);
		const double a_min_y = static_cast<double>(a.y);
		const double a_max_y = a_min_y + static_cast<double>(a.height);
		const double b_min_x = static_cast<double>(b.x);
		const double b_max_x = b_min_x + static_cast<double>(b.width);
		const double b_min_y = static_cast<double>(b.y);
		const double b_max_y = b_min_y + static_cast<double>(b.height);

		// Stated as "overlapping on both axes", not as "not separated on
		// either". The two are the same for real numbers and are not the same
		// for NaN: every comparison against NaN is false, so the rejecting
		// form would fall through to `return true` and one NaN coordinate would
		// produce a box that intersected everything. This form makes the accept branch
		// something a comparison has to actually reach, so a NaN reports no
		// intersection - which is the failure a caller can survive
		// (11.2.2, pp.436-437).
		//
		// The bounds stay closed: boxes that share only an edge intersect, and
		// contacts.cpp relies on that filter being closed while narrow_phase
		// is open.
		const bool overlap_x = a_min_x <= b_max_x && b_min_x <= a_max_x;
		const bool overlap_y = a_min_y <= b_max_y && b_min_y <= a_max_y;

		return overlap_x && overlap_y;
	}

	bool test_circle_circle(const Circle& a, const Circle& b)
	{
		// Before squaring: a negative radius squares to a positive one, so
		// two circles of radius -3 five apart would otherwise overlap.
		if (!a.is_valid() || !b.is_valid())
		{
			return false;
		}

		// Calculate squared distance between centers in double to avoid float
		// squaring overflow for valid large finite radii (matches test_circle_AABB).
		const double dx = static_cast<double>(a.center().x) - b.center().x;
		const double dy = static_cast<double>(a.center().y) - b.center().y;
		const double radius_sum = static_cast<double>(a.radius()) + b.radius();
		return dx * dx + dy * dy <= radius_sum * radius_sum;
	}

	namespace
	{
		void closest_pt_point_segment_double(const Point2F& p, const Point2F& a,
			const Point2F& b, double& out_x, double& out_y)
		{
			const double ax = static_cast<double>(a.x);
			const double ay = static_cast<double>(a.y);
			const double ab_x = static_cast<double>(b.x) - ax;
			const double ab_y = static_cast<double>(b.y) - ay;
			const double projection = (static_cast<double>(p.x) - ax) * ab_x +
				(static_cast<double>(p.y) - ay) * ab_y;
			if (projection <= 0.0)
			{
				out_x = ax;
				out_y = ay;
				return;
			}
			const double length_squared = ab_x * ab_x + ab_y * ab_y;
			if (projection >= length_squared)
			{
				out_x = static_cast<double>(b.x);
				out_y = static_cast<double>(b.y);
				return;
			}
			const double t = projection / length_squared;
			out_x = ax + t * ab_x;
			out_y = ay + t * ab_y;
		}

		void closest_pt_point_triangle_double(const Point2F& p,
			const Point2F& a, const Point2F& b, const Point2F& c,
			double& out_x, double& out_y)
		{
			if (!std::isfinite(p.x) || !std::isfinite(p.y) ||
				!std::isfinite(a.x) || !std::isfinite(a.y) ||
				!std::isfinite(b.x) || !std::isfinite(b.y) ||
				!std::isfinite(c.x) || !std::isfinite(c.y))
			{
				const double nan = std::numeric_limits<double>::quiet_NaN();
				out_x = nan;
				out_y = nan;
				return;
			}

			// Evaluate intermediate dot products and barycentric terms in double so
			// large finite triangles do not overflow to NaN and nearly collinear
			// triangles do not suffer O(L^4) float cancellation.
			const double ab_x = static_cast<double>(b.x) - a.x;
			const double ab_y = static_cast<double>(b.y) - a.y;
			const double ac_x = static_cast<double>(c.x) - a.x;
			const double ac_y = static_cast<double>(c.y) - a.y;
			const double ap_x = static_cast<double>(p.x) - a.x;
			const double ap_y = static_cast<double>(p.y) - a.y;
			const double d1 = ab_x * ap_x + ab_y * ap_y;
			const double d2 = ac_x * ap_x + ac_y * ap_y;
			if (d1 <= 0.0 && d2 <= 0.0)
			{
				out_x = a.x;
				out_y = a.y;
				return;
			}

			const double bp_x = static_cast<double>(p.x) - b.x;
			const double bp_y = static_cast<double>(p.y) - b.y;
			const double d3 = ab_x * bp_x + ab_y * bp_y;
			const double d4 = ac_x * bp_x + ac_y * bp_y;
			if (d3 >= 0.0 && d4 <= d3)
			{
				out_x = b.x;
				out_y = b.y;
				return;
			}

			const double vc = d1 * d4 - d3 * d2;
			if (vc <= 0.0 && d1 >= 0.0 && d3 <= 0.0)
			{
				// d1 - d3 is dot(ab, ab); fall through when a and b coincide so the
				// AC edge region still finds the closest point on segment a-c.
				const double ab_length_squared = d1 - d3;
				if (ab_length_squared > 0.0 && std::isfinite(ab_length_squared))
				{
					const double v = d1 / ab_length_squared;
					out_x = a.x + v * ab_x;
					out_y = a.y + v * ab_y;
					return;
				}
			}

			const double cp_x = static_cast<double>(p.x) - c.x;
			const double cp_y = static_cast<double>(p.y) - c.y;
			const double d5 = ab_x * cp_x + ab_y * cp_y;
			const double d6 = ac_x * cp_x + ac_y * cp_y;
			if (d6 >= 0.0 && d5 <= d6)
			{
				out_x = c.x;
				out_y = c.y;
				return;
			}

			const double vb = d5 * d2 - d1 * d6;
			if (vb <= 0.0 && d2 >= 0.0 && d6 <= 0.0)
			{
				const double ac_length_squared = d2 - d6;
				if (ac_length_squared > 0.0 && std::isfinite(ac_length_squared))
				{
					const double w = d2 / ac_length_squared;
					out_x = a.x + w * ac_x;
					out_y = a.y + w * ac_y;
					return;
				}
			}

			const double va = d3 * d6 - d5 * d4;
			if (va <= 0.0 && (d4 - d3) >= 0.0 && (d5 - d6) >= 0.0)
			{
				const double bc_length_squared = (d4 - d3) + (d5 - d6);
				if (bc_length_squared > 0.0 && std::isfinite(bc_length_squared))
				{
					const double w = (d4 - d3) / bc_length_squared;
					const double bc_x = static_cast<double>(c.x) - b.x;
					const double bc_y = static_cast<double>(c.y) - b.y;
					out_x = b.x + w * bc_x;
					out_y = b.y + w * bc_y;
					return;
				}
			}

			const double sum = va + vb + vc;
			const double twice_area = ab_x * ac_y - ab_y * ac_x;
			if (twice_area == 0.0 || !std::isfinite(twice_area) ||
				!(sum > 0.0) || !std::isfinite(sum))
			{
				// Collinear or degenerate triangle: take the nearest point across its edges.
				out_x = a.x;
				out_y = a.y;
				double best_distance_squared = std::numeric_limits<double>::infinity();
				const std::pair<Point2F, Point2F> edges[3] = {
					{ a, b }, { b, c }, { c, a }
				};
				for (const std::pair<Point2F, Point2F>& edge : edges)
				{
					double candidate_x = 0.0;
					double candidate_y = 0.0;
					closest_pt_point_segment_double(p, edge.first, edge.second,
						candidate_x, candidate_y);
					const double dx = candidate_x - p.x;
					const double dy = candidate_y - p.y;
					const double distance_squared = dx * dx + dy * dy;
					if (distance_squared < best_distance_squared)
					{
						best_distance_squared = distance_squared;
						out_x = candidate_x;
						out_y = candidate_y;
					}
				}
				return;
			}

			if (va > 0.0 && vb > 0.0 && vc > 0.0)
			{
				// Strictly inside the non-degenerate triangle: avoid 1 / sum
				// reconstruction drift so zero-radius circle queries hit exactly.
				out_x = p.x;
				out_y = p.y;
				return;
			}

			const double denom = 1.0 / sum;
			const double v = vb * denom;
			const double w = vc * denom;
			out_x = a.x + ab_x * v + ac_x * w;
			out_y = a.y + ab_y * v + ac_y * w;
		}
	}

	Point2F closest_pt_point_triangle(const Point2F& p,
		const Point2F& a, const Point2F& b, const Point2F& c)
	{
		double out_x = 0.0;
		double out_y = 0.0;
		closest_pt_point_triangle_double(p, a, b, c, out_x, out_y);
		return Point2F(static_cast<float>(out_x), static_cast<float>(out_y));
	}

	// Returns true if sphere s intersects AABB b, false otherwise
	bool test_circle_AABB(const Circle& s, const RectangleF& b)
	{
		Point2F closest;
		return test_circle_AABB(s, b, closest);
	}

	// Returns true if sphere s intersects AABB b, false otherwise.
	// The point p on the AABB closest to the sphere center is also returned
	bool test_circle_AABB(const Circle& s,
		const RectangleF& b, Point2F& p)
	{
		// Validate before clamping: failed comparisons against a NaN can
		// otherwise turn an invalid center or box into zero distance.
		const Point2F center = s.center();
		if (!s.is_valid()
			|| !std::isfinite(b.x) || !std::isfinite(b.y)
			|| !std::isfinite(b.width) || !std::isfinite(b.height)
			|| !std::isfinite(b.right()) || !std::isfinite(b.bottom())
			|| b.width < 0.0f || b.height < 0.0f)
		{
			return false;
		}

		// Find point p on AABB closest to sphere center
		closest_pt_point_AABB(s.center(), b, p);
		// Sphere and AABB intersect if the (squared) distance from sphere
		// center to point p is less than the (squared) sphere radius
		const double x = static_cast<double>(p.x) - center.x;
		const double y = static_cast<double>(p.y) - center.y;
		const double radius = s.radius();
		return x * x + y * y <= radius * radius;
	}

	// Given point p, return the point q on or in AABB b that is closest to p
	void closest_pt_point_AABB(const Point2F& p,
		const RectangleF& b, Point2F& q)
	{
		// For each coordinate axis, if the point coordinate value is
		// outside box, clamp it to the box, else keep it as is
		Vector2F b_min = b.top_left();
		Vector2F b_max = b.bottom_right();
		float v = p.x;
		if (v < b_min.x)
		{
			v = b_min.x;
		}
		if (v > b_max.x)
		{
			v = b_max.x;
		}
		q.x = v;

		v = p.y;
		if (v < b_min.y)
		{
			v = b_min.y;
		}
		if (v > b_max.y)
		{
			v = b_max.y;
		}
		q.y = v;
	}

	// Returns true if sphere s intersects triangle ABC, false otherwise.
	// The point p on abc closest to the sphere center is also returned
	bool test_circle_triangle(const Circle& s, const Point2F& a,
		const Point2F& b, const Point2F& c, Point2F& p)
	{
		// Before p is written, so a rejected circle or non-finite triangle
		// leaves it unchanged, as test_circle_AABB does.
		if (!s.is_valid() ||
			!std::isfinite(a.x) || !std::isfinite(a.y) ||
			!std::isfinite(b.x) || !std::isfinite(b.y) ||
			!std::isfinite(c.x) || !std::isfinite(c.y))
		{
			return false;
		}

		// Find the closest point in double so large coordinates do not drift
		// past the grazing boundary through float32 rounding before testing.
		double closest_x = 0.0;
		double closest_y = 0.0;
		closest_pt_point_triangle_double(s.center(), a, b, c, closest_x, closest_y);
		p = Point2F(static_cast<float>(closest_x), static_cast<float>(closest_y));
		const double dx = closest_x - static_cast<double>(s.center().x);
		const double dy = closest_y - static_cast<double>(s.center().y);
		const double radius = s.radius();
		return dx * dx + dy * dy <= radius * radius;
	}





	// Test if segment specified by points p0 and p1 intersects AABB b
	bool test_segment_AABB(const Point2F& p0,
		const Point2F& p1, const AABB& b)
	{
		if (!std::isfinite(p0.x) || !std::isfinite(p0.y) ||
			!std::isfinite(p1.x) || !std::isfinite(p1.y) ||
			!std::isfinite(b.x) || !std::isfinite(b.y) ||
			!std::isfinite(b.width) || !std::isfinite(b.height) ||
			!std::isfinite(b.right()) || !std::isfinite(b.bottom()) ||
			b.width < 0.0f || b.height < 0.0f)
		{
			return false;
		}

		// Evaluate midpoints, half-extents and cross terms in double so
		// large finite coordinates (> FLT_MAX / 2) and long segments do not
		// overflow float32 into false negatives.
		const double e_x = static_cast<double>(b.width) * 0.5;
		const double e_y = static_cast<double>(b.height) * 0.5;
		const double c_x = static_cast<double>(b.x) + e_x;
		const double c_y = static_cast<double>(b.y) + e_y;
		const double p0_x = static_cast<double>(p0.x);
		const double p0_y = static_cast<double>(p0.y);
		const double d_x = (static_cast<double>(p1.x) - p0_x) * 0.5;
		const double d_y = (static_cast<double>(p1.y) - p0_y) * 0.5;
		const double m_x = (p0_x + d_x) - c_x;
		const double m_y = (p0_y + d_y) - c_y;

		// Stated as "overlapping on every axis", not as "not separated on
		// some axis" - the same form, for the same reason, as
		// test_AABB_AABB at the top of this file. The rejecting form is three
		// comparisons that are all false against NaN, so it would fall through
		// to `return 1` and a segment with one poisoned endpoint coordinate
		// would hit every box in the world (11.2.2, pp.436-437).
		const double adx = std::abs(d_x);
		const bool overlap_x = std::abs(m_x) <= e_x + adx;

		const double ady = std::abs(d_y);
		const bool overlap_y = std::abs(m_y) <= e_y + ady;

		// Scale the slab cross-test tolerance to product magnitude in double so
		// large boxes do not turn a fixed float epsilon into a wide corner halo.
		const double cross_lhs = std::abs(m_x * d_y - m_y * d_x);
		const double cross_rhs = e_x * ady + e_y * adx;
		const double cross_tolerance =
			16.0 * std::numeric_limits<double>::epsilon() *
			(std::abs(m_x * d_y) + std::abs(m_y * d_x) + cross_rhs);
		const bool overlap_cross = std::isfinite(cross_lhs) &&
			std::isfinite(cross_rhs) && std::isfinite(cross_tolerance) &&
			cross_lhs <= cross_rhs + cross_tolerance;

		// No separating axis found; segment must be overlapping AABB
		return overlap_x && overlap_y && overlap_cross;
	}

	// Returns 2 times the signed triangle area. The result is positive if
	// abc is ccw, negative if abc is cw, zero if abc is degenerate.
	float signed_2D_tri_area(const Point2F& a,
		const Point2F& b, const Point2F& c)
	{
		const double ac_x = static_cast<double>(a.x) - c.x;
		const double ac_y = static_cast<double>(a.y) - c.y;
		const double bc_x = static_cast<double>(b.x) - c.x;
		const double bc_y = static_cast<double>(b.y) - c.y;
		return static_cast<float>(ac_x * bc_y - ac_y * bc_x);
	}

	bool strictly_opposite_sides(float lhs, float rhs)
	{
		return (lhs > 0.0f && rhs < 0.0f) || (lhs < 0.0f && rhs > 0.0f);
	}


	float signed_area(std::span<const Point2F> polygon)
	{
		if (polygon.size() < 3)
		{
			return 0.0f;
		}

		// Relative to the first vertex, so the products are the size of the
		// polygon and not the size of the world. The terms for the first and
		// last edges are identically zero this way, which is why the loop can
		// skip them.
		const Point2F& origin = polygon[0];

		double twice_area = 0.0;
		for (size_t i = 1; i + 1 < polygon.size(); i++)
		{
			const double ax = static_cast<double>(polygon[i].x) - origin.x;
			const double ay = static_cast<double>(polygon[i].y) - origin.y;
			const double bx = static_cast<double>(polygon[i + 1].x) - origin.x;
			const double by = static_cast<double>(polygon[i + 1].y) - origin.y;
			twice_area += ax * by - ay * bx;
		}

		return static_cast<float>(twice_area * 0.5);
	}

	bool point_in_convex_polygon(std::span<const Point2F> polygon,
		const Point2F& p)
	{
		if (polygon.size() < 3 || !std::isfinite(p.x) || !std::isfinite(p.y))
		{
			return false;
		}
		for (const Point2F& vertex : polygon)
		{
			if (!std::isfinite(vertex.x) || !std::isfinite(vertex.y))
			{
				return false;
			}
		}

		const Point2F& origin = polygon[0];
		double twice_area = 0.0;
		for (size_t i = 1; i + 1 < polygon.size(); i++)
		{
			twice_area += (static_cast<double>(polygon[i].x) - origin.x) *
				(static_cast<double>(polygon[i + 1].y) - origin.y) -
				(static_cast<double>(polygon[i].y) - origin.y) *
				(static_cast<double>(polygon[i + 1].x) - origin.x);
		}
		if (!std::isfinite(twice_area) || twice_area == 0.0)
		{
			return false;
		}

		bool any_left = false;
		bool any_right = false;
		bool any_signed = false;

		for (size_t i = 0; i < polygon.size(); i++)
		{
			const Point2F& from = polygon[i];
			const Point2F& to = polygon[(i + 1) % polygon.size()];

			// Signed area of the edge and the point in double so large finite
			// polygons do not overflow float32 products to NaN.
			const double edge_x = static_cast<double>(to.x) - from.x;
			const double edge_y = static_cast<double>(to.y) - from.y;
			const double rel_x = static_cast<double>(p.x) - from.x;
			const double rel_y = static_cast<double>(p.y) - from.y;
			const double side = edge_x * rel_y - edge_y * rel_x;

			if (!std::isfinite(side))
			{
				return false;
			}

			if (side > 0.0)
			{
				any_left = true;
				any_signed = true;
			}
			else if (side < 0.0)
			{
				any_right = true;
				any_signed = true;
			}

			// Sides disagree, so the point is outside this edge no matter
			// which way the caller wound the polygon.
			if (any_left && any_right)
			{
				return false;
			}
		}

		// Every edge returned exactly zero, so the polygon has no interior:
		// its vertices are coincident, or all of them are collinear. That is
		// the case signed_area already calls "encloses nothing", and this
		// function agrees with it.
		//
		// A default-constructed Triangle is three copies of Vector2F::zero, so
		// every edge vector is (0, 0) and every cross product is zero. Answering
		// "inside" here would make triangles_intersect(anything, Triangle())
		// true unconditionally, through its containment pass.
		return any_signed;
	}

	bool test_segment_convex_polygon(std::span<const Point2F> polygon,
		const Point2F& a, const Point2F& b)
	{
		if (polygon.size() < 3 ||
			!std::isfinite(a.x) || !std::isfinite(a.y) ||
			!std::isfinite(b.x) || !std::isfinite(b.y))
		{
			return false;
		}
		float poly_min_x = polygon[0].x;
		float poly_max_x = polygon[0].x;
		float poly_min_y = polygon[0].y;
		float poly_max_y = polygon[0].y;
		for (const Point2F& vertex : polygon)
		{
			if (!std::isfinite(vertex.x) || !std::isfinite(vertex.y))
			{
				return false;
			}
			poly_min_x = std::min(poly_min_x, vertex.x);
			poly_max_x = std::max(poly_max_x, vertex.x);
			poly_min_y = std::min(poly_min_y, vertex.y);
			poly_max_y = std::max(poly_max_y, vertex.y);
		}
		if (std::max(a.x, b.x) < poly_min_x || std::min(a.x, b.x) > poly_max_x ||
			std::max(a.y, b.y) < poly_min_y || std::min(a.y, b.y) > poly_max_y)
		{
			return false;
		}

		// Compute winding in double so large finite polygons do not overflow to
		// infinity and bypass the interior guard.
		const Point2F& origin = polygon[0];
		double twice_area = 0.0;
		for (size_t i = 1; i + 1 < polygon.size(); i++)
		{
			twice_area += (static_cast<double>(polygon[i].x) - origin.x) *
				(static_cast<double>(polygon[i + 1].y) - origin.y) -
				(static_cast<double>(polygon[i].y) - origin.y) *
				(static_cast<double>(polygon[i + 1].x) - origin.x);
		}
		if (!std::isfinite(twice_area) || twice_area == 0.0)
		{
			return false;
		}
		const double orientation = twice_area > 0.0 ? 1.0 : -1.0;

		double t_first = 0.0;
		double t_last = 1.0;

		for (size_t i = 0; i < polygon.size(); i++)
		{
			const Point2F& from = polygon[i];
			const Point2F& to = polygon[(i + 1) % polygon.size()];
			const double edge_x = static_cast<double>(to.x) - from.x;
			const double edge_y = static_cast<double>(to.y) - from.y;

			const double side_a = (edge_x * (static_cast<double>(a.y) - from.y) -
				edge_y * (static_cast<double>(a.x) - from.x)) * orientation;
			const double side_b = (edge_x * (static_cast<double>(b.y) - from.y) -
				edge_y * (static_cast<double>(b.x) - from.x)) * orientation;

			if (!std::isfinite(side_a) || !std::isfinite(side_b))
			{
				return false;
			}

			if (side_a < 0.0 && side_b < 0.0)
			{
				return false;
			}

			if (side_a >= 0.0 && side_b >= 0.0)
			{
				continue;
			}

			const double t = side_a / (side_a - side_b);
			if (!std::isfinite(t))
			{
				return false;
			}
			if (side_a < 0.0)
			{
				t_first = t > t_first ? t : t_first;
			}
			else
			{
				t_last = t < t_last ? t : t_last;
			}

			if (t_first > t_last)
			{
				return false;
			}
		}

		// Equal is a segment that touches at one parameter - a vertex grazed
		// from outside - and the boundary is inside.
		return true;
	}

	// Test if segments ab and cd overlap. If they do, compute and return
	// intersection t value along ab and intersection position p
	bool test_2D_segment_segment(const Point2F& a,
		const Point2F& b, const Point2F& c,
		const Point2F& d, float& t, Point2F& p)
	{
		// Evaluate direct edge cross products in double to avoid both the
		// nearly-parallel cross cancellation of (c - a) x (d - a) and the
		// subtraction cancellation in a3 + a2 - a1.
		const double ab_x = static_cast<double>(b.x) - a.x;
		const double ab_y = static_cast<double>(b.y) - a.y;
		const double cd_x = static_cast<double>(d.x) - c.x;
		const double cd_y = static_cast<double>(d.y) - c.y;

		const double a1 = ab_x * (static_cast<double>(d.y) - a.y) -
			ab_y * (static_cast<double>(d.x) - a.x);
		const double a2 = ab_x * (static_cast<double>(c.y) - a.y) -
			ab_y * (static_cast<double>(c.x) - a.x);
		if (!std::isfinite(a1) || !std::isfinite(a2))
		{
			return false;
		}
		if ((a1 > 0.0 && a2 < 0.0) || (a1 < 0.0 && a2 > 0.0))
		{
			const double a3 = cd_x * (static_cast<double>(a.y) - c.y) -
				cd_y * (static_cast<double>(a.x) - c.x);
			const double a4 = cd_x * (static_cast<double>(b.y) - c.y) -
				cd_y * (static_cast<double>(b.x) - c.x);
			if (!std::isfinite(a3) || !std::isfinite(a4))
			{
				return false;
			}
			if ((a3 > 0.0 && a4 < 0.0) || (a3 < 0.0 && a4 > 0.0))
			{
				const double param = a3 / (a3 - a4);
				if (!std::isfinite(param))
				{
					return false;
				}
				t = static_cast<float>(param);
				p = Point2F(static_cast<float>(a.x + param * ab_x),
					static_cast<float>(a.y + param * ab_y));
				return true;
			}
		}
		// Segments not intersecting (or collinear)
		return false;
	}

	bool test_point_triangle(const Point2F& p,
		const Point2F& a, const Point2F& b, const Point2F& c)
	{
		const Point2F vertices[3] = { a, b, c };
		return point_in_convex_polygon(vertices, p);
	}

	void closest_pt_point_segment(const Point2F& c, const Point2F& a,
		const Point2F& b, float& t, Point2F& d)
	{
		const double ax = static_cast<double>(a.x);
		const double ay = static_cast<double>(a.y);
		const double ab_x = static_cast<double>(b.x) - ax;
		const double ab_y = static_cast<double>(b.y) - ay;

		// The projection in double, with the divide by dot(ab, ab) deferred.
		// Evaluating in double prevents float32 squaring overflow on long
		// finite segments (5.1.2, p.129).
		const double projection = (static_cast<double>(c.x) - ax) * ab_x +
			(static_cast<double>(c.y) - ay) * ab_y;
		if (projection <= 0.0)
		{
			t = 0.0f;
			d = a;
			return;
		}

		// Never negative: it is the squared length of ab. Zero exactly when
		// the segment is a point, and that case has already returned above,
		// because dot(c - a, (0, 0)) is zero and zero is not greater than
		// zero.
		const double length_squared = ab_x * ab_x + ab_y * ab_y;
		if (projection >= length_squared)
		{
			t = 1.0f;
			d = b;
			return;
		}

		const double param = projection / length_squared;
		t = static_cast<float>(param);
		d = Point2F(static_cast<float>(ax + param * ab_x),
			static_cast<float>(ay + param * ab_y));
	}

	void closest_pt_point_OBB(const Point2F& p, const OBB& b, Point2F& q)
	{
		const double dx = static_cast<double>(p.x) - b.center().x;
		const double dy = static_cast<double>(p.y) - b.center().y;
		// Start result at center of box in double so large separations do not
		// overflow intermediate projections to NaN.
		double qx = static_cast<double>(b.center().x);
		double qy = static_cast<double>(b.center().y);
		// For each OBB axis... (2 in 2D - the textbook version this came from is 3D,
		// and OBB::axis throws for any index above 1)
		for (int i = 0; i < 2; i++)
		{
			const Vector2F axis = b.axis(i);
			const double ax = static_cast<double>(axis.x);
			const double ay = static_cast<double>(axis.y);
			const double half_width = static_cast<double>(b.half_width(i));
			double dist = dx * ax + dy * ay;
			if (dist > half_width) dist = half_width;
			if (dist < -half_width) dist = -half_width;
			qx += dist * ax;
			qy += dist * ay;
		}
		q = Point2F(static_cast<float>(qx), static_cast<float>(qy));
	}

}
