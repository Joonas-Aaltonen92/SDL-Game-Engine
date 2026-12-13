#pragma once

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

#include <glm.hpp>
#include <gtc/quaternion.hpp>

// A thin layer over GLM: the engine's vector and matrix names, a few constants
// and the small helpers games reach for constantly. Anything GLM already does
// (dot, cross, normalize, mix, clamp, matrix functions) is used from GLM directly.
//
// Conventions
//   - 2D space (screen, world, tiles) is y-down with the origin at the top-left,
//     the natural layout for pixel art and for SDL. "Up" is negative y.
//   - Angles are in radians. Positive angles turn from +x toward +y, which is
//     clockwise on screen.
//   - Rectangles are half-open: they include their left and top edges and
//     exclude their right and bottom edges (see Rect.h).
//   - Vulkan clip space has depth 0..1: GLM_FORCE_DEPTH_ZERO_TO_ONE is defined in
//     the shared property sheet.
namespace Engine::Math {
	using Vec2 = glm::vec2;
	using Vec3 = glm::vec3;
	using Vec4 = glm::vec4;
	using IVec2 = glm::ivec2;
	using IVec3 = glm::ivec3;
	using IVec4 = glm::ivec4;
	using UVec2 = glm::uvec2;
	using Mat3 = glm::mat3;
	using Mat4 = glm::mat4;
	using Quat = glm::quat;

	inline constexpr float Pi = std::numbers::pi_v<float>;
	inline constexpr float Tau = 2.0f * Pi;
	inline constexpr float HalfPi = 0.5f * Pi;
	inline constexpr float Epsilon = 1e-5f;

	// ---- Scalars --------------------------------------------------------

	[[nodiscard]] constexpr float toRadians(float degrees) {
		return degrees * (Pi / 180.0f);
	}

	[[nodiscard]] constexpr float toDegrees(float radians) {
		return radians * (180.0f / Pi);
	}

	// True when the values differ by at most `epsilon` absolutely, or by at most
	// `epsilon` relative to the larger of the two (so large values compare sensibly).
	[[nodiscard]] inline bool nearlyEqual(float a, float b, float epsilon = Epsilon) {
		if (a == b) {
			return true;                      // also equal infinities, whose difference is NaN
		}
		if (!std::isfinite(a) || !std::isfinite(b)) {
			return false;                     // different infinities, an infinity and a number, or NaN
		}
		const float difference = std::fabs(a - b);
		if (difference <= epsilon) {
			return true;
		}
		return difference <= epsilon * std::max(std::fabs(a), std::fabs(b));
	}

	// -1, 0 or +1.
	[[nodiscard]] constexpr float sign(float value) {
		return static_cast<float>((value > 0.0f) - (value < 0.0f));
	}

	// Moves `current` toward `target` by at most `maxDelta` without overshooting.
	// A negative `maxDelta` is treated as its absolute value.
	[[nodiscard]] constexpr float approach(float current, float target, float maxDelta) {
		const float step = maxDelta < 0.0f ? -maxDelta : maxDelta;
		if (current < target) {
			return std::min(current + step, target);
		}
		return std::max(current - step, target);
	}

	// Maps `value` from [inMin, inMax] to [outMin, outMax] without clamping.
	// A zero-width input range returns outMin.
	[[nodiscard]] constexpr float remap(float value, float inMin, float inMax, float outMin, float outMax) {
		const float inputRange = inMax - inMin;
		if (inputRange == 0.0f) {
			return outMin;
		}
		return outMin + (value - inMin) * (outMax - outMin) / inputRange;
	}

	// Like remap, but the result never leaves [outMin, outMax].
	[[nodiscard]] constexpr float remapClamped(float value, float inMin, float inMax, float outMin, float outMax) {
		const float result = remap(value, inMin, inMax, outMin, outMax);
		const float low = std::min(outMin, outMax);
		const float high = std::max(outMin, outMax);
		return std::clamp(result, low, high);
	}

	// Wraps `value` into [min, max), for example a looping coordinate or angle.
	// An empty range returns `min`.
	[[nodiscard]] inline float wrap(float value, float min, float max) {
		const float range = max - min;
		if (range <= 0.0f) {
			return min;
		}
		float result = std::fmod(value - min, range);
		if (result < 0.0f) {
			result += range;
		}
		result += min;
		return result >= max ? min : result;      // guards a rounding case at the upper edge
	}

	// Wraps an angle into [-Pi, Pi).
	[[nodiscard]] inline float wrapAngle(float radians) {
		return wrap(radians, -Pi, Pi);
	}

	// ---- 2D vectors -----------------------------------------------------

	[[nodiscard]] inline float lengthSquared(Vec2 v) {
		return v.x * v.x + v.y * v.y;
	}

	// The unit vector in the direction of `v`, or `fallback` when `v` is (almost)
	// zero, infinite or NaN. Never produces NaN, and works for very large vectors
	// whose squared length would overflow a float.
	[[nodiscard]] inline Vec2 safeNormalize(Vec2 v, Vec2 fallback = Vec2{ 0.0f, 0.0f }) {
		const float squared = lengthSquared(v);
		if (squared > 1e-12f && std::isfinite(squared)) {
			return v / std::sqrt(squared);
		}

		// Too small to trust, too large to square, or not a number: scale by the largest
		// component first, which keeps the squares in range.
		const float largest = std::max(std::fabs(v.x), std::fabs(v.y));
		if (!(largest > 1e-6f) || !std::isfinite(largest)) {
			return fallback;
		}
		const Vec2 scaled = v / largest;
		return scaled / std::sqrt(lengthSquared(scaled));
	}

	// `v` turned 90 degrees in the positive angle direction (+x becomes +y).
	[[nodiscard]] inline Vec2 perpendicular(Vec2 v) {
		return Vec2{ -v.y, v.x };
	}

	[[nodiscard]] inline Vec2 rotated(Vec2 v, float radians) {
		const float c = std::cos(radians);
		const float s = std::sin(radians);
		return Vec2{ c * v.x - s * v.y, s * v.x + c * v.y };
	}

	// The unit vector pointing at `radians` (0 is +x).
	[[nodiscard]] inline Vec2 fromAngle(float radians) {
		return Vec2{ std::cos(radians), std::sin(radians) };
	}

	// The angle of `v`, in (-Pi, Pi]. 0 for the zero vector.
	[[nodiscard]] inline float angleOf(Vec2 v) {
		return std::atan2(v.y, v.x);
	}

	// Moves `current` toward `target` by at most `maxDistance`, without overshooting.
	// A negative `maxDistance` counts as positive, like approach().
	[[nodiscard]] inline Vec2 moveTowards(Vec2 current, Vec2 target, float maxDistance) {
		const float step = maxDistance < 0.0f ? -maxDistance : maxDistance;
		const Vec2 delta = target - current;
		const float squared = lengthSquared(delta);
		if (squared <= step * step || squared <= 1e-12f) {
			return target;
		}
		return current + delta / std::sqrt(squared) * step;
	}

	[[nodiscard]] inline bool nearlyEqual(Vec2 a, Vec2 b, float epsilon = Epsilon) {
		return nearlyEqual(a.x, b.x, epsilon) && nearlyEqual(a.y, b.y, epsilon);
	}

	namespace detail {
		// float -> int without undefined behaviour: NaN becomes 0 and values outside
		// the range of int saturate.
		[[nodiscard]] inline int toIntSaturated(float value) {
			if (value != value) {
				return 0;
			}
			if (value <= -2147483648.0f) {
				return std::numeric_limits<int>::min();
			}
			if (value >= 2147483648.0f) {
				return std::numeric_limits<int>::max();
			}
			return static_cast<int>(value);
		}
	}

	// Rounds each component down / up to an integer. Useful to turn a world
	// position into a tile coordinate, since negative positions round the right way.
	// NaN becomes 0 and values beyond the range of int saturate.
	[[nodiscard]] inline IVec2 floorToInt(Vec2 v) {
		return IVec2{ detail::toIntSaturated(std::floor(v.x)), detail::toIntSaturated(std::floor(v.y)) };
	}

	[[nodiscard]] inline IVec2 ceilToInt(Vec2 v) {
		return IVec2{ detail::toIntSaturated(std::ceil(v.x)), detail::toIntSaturated(std::ceil(v.y)) };
	}
}