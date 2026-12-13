#pragma once

#include <cstdint>
#include "EngineMath.h"

namespace Engine::Math {
	// Linear-agnostic RGBA color with float channels, normally in 0..1. The
	// engine does not convert between sRGB and linear for you: pick one and keep
	// to it (pixel art usually just works in the values it was drawn with).
	struct Color {
		float r = 0.0f;
		float g = 0.0f;
		float b = 0.0f;
		float a = 1.0f;

		constexpr Color() = default;
		constexpr Color(float red, float green, float blue, float alpha = 1.0f)
			:r(red), g(green), b(blue), a(alpha) {}

		// Channels as 0..255 bytes.
		[[nodiscard]] static constexpr Color fromRGBA8(std::uint8_t red, std::uint8_t green, std::uint8_t blue,
			std::uint8_t alpha = 255) {
			return Color(red / 255.0f, green / 255.0f, blue / 255.0f, alpha / 255.0f);
		}

		// 0xRRGGBB, fully opaque.
		[[nodiscard]] static constexpr Color fromHex(std::uint32_t rgb) {
			return fromRGBA8(static_cast<std::uint8_t>((rgb >> 16) & 0xFF),
				static_cast<std::uint8_t>((rgb >> 8) & 0xFF),
				static_cast<std::uint8_t>(rgb & 0xFF));
		}

		// 0xRRGGBBAA.
		[[nodiscard]] static constexpr Color fromHexRGBA(std::uint32_t rgba) {
			return fromRGBA8(static_cast<std::uint8_t>((rgba >> 24) & 0xFF),
				static_cast<std::uint8_t>((rgba >> 16) & 0xFF),
				static_cast<std::uint8_t>((rgba >> 8) & 0xFF),
				static_cast<std::uint8_t>(rgba & 0xFF));
		}

		// Packed 0xRRGGBBAA. Channels are clamped to 0..1 and rounded; NaN counts as 0.
		[[nodiscard]] constexpr std::uint32_t toRGBA8() const {
			return (toByte(r) << 24) | (toByte(g) << 16) | (toByte(b) << 8) | toByte(a);
		}

		[[nodiscard]] constexpr Color withAlpha(float alpha) const {
			return Color(r, g, b, alpha);
		}

		// Color channels multiplied by alpha, for premultiplied blending.
		[[nodiscard]] constexpr Color premultiplied() const {
			return Color(r * a, g * a, b * a, a);
		}

		// Blends from `from` to `to`; `t` is clamped to 0..1.
		[[nodiscard]] static constexpr Color lerp(const Color& from, const Color& to, float t) {
			const float u = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
			return Color(from.r + (to.r - from.r) * u,
				from.g + (to.g - from.g) * u,
				from.b + (to.b - from.b) * u,
				from.a + (to.a - from.a) * u);
		}

		[[nodiscard]] Vec4 toVec4() const {
			return Vec4(r, g, b, a);
		}

		friend constexpr bool operator==(const Color&, const Color&) = default;

	private:
		// 0..255, rounded. Values outside 0..1 clamp and NaN becomes 0 (converting a NaN
		// to an integer would be undefined behaviour).
		[[nodiscard]] static constexpr std::uint32_t toByte(float channel) {
			if (!(channel > 0.0f)) {
				return 0;
			}
			if (channel >= 1.0f) {
				return 255;
			}
			return static_cast<std::uint32_t>(channel * 255.0f + 0.5f);
		}
	};

	namespace Colors {
		inline constexpr Color Transparent{ 0.0f, 0.0f, 0.0f, 0.0f };
		inline constexpr Color Black{ 0.0f, 0.0f, 0.0f, 1.0f };
		inline constexpr Color White{ 1.0f, 1.0f, 1.0f, 1.0f };
		inline constexpr Color Gray{ 0.5f, 0.5f, 0.5f, 1.0f };
		inline constexpr Color Red{ 1.0f, 0.0f, 0.0f, 1.0f };
		inline constexpr Color Green{ 0.0f, 1.0f, 0.0f, 1.0f };
		inline constexpr Color Blue{ 0.0f, 0.0f, 1.0f, 1.0f };
		inline constexpr Color Yellow{ 1.0f, 1.0f, 0.0f, 1.0f };
		inline constexpr Color Cyan{ 0.0f, 1.0f, 1.0f, 1.0f };
		inline constexpr Color Magenta{ 1.0f, 0.0f, 1.0f, 1.0f };
	}
}