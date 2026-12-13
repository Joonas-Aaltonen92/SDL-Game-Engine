#pragma once

#include <algorithm>
#include <concepts>
#include <type_traits>
#include "EngineMath.h"

namespace Engine::Math {
	// An axis-aligned rectangle given by its top-left corner and its size, in the
	// y-down space described in EngineMath.h. It is half-open: the left and top edges are
	// inside, the right and bottom edges are not, so rectangles that only touch do
	// not overlap and tiles of width 1 at integer positions tile perfectly.
	//
	//   Rect  - float, for positions in the world
	//   IRect - int, for pixel regions, atlas cells and tile ranges
	//
	// A rectangle with a non-positive width or height is empty: it contains
	// nothing and intersects nothing.
	template<typename T>
	struct RectT {
		static_assert(std::is_arithmetic_v<T>, "RectT needs an arithmetic type");

		using Vec = glm::vec<2, T>;

		Vec position{};   // top-left corner
		Vec size{};

		RectT() = default;
		RectT(Vec positionToUse, Vec sizeToUse) :position(positionToUse), size(sizeToUse) {}
		RectT(T x, T y, T width, T height) :position(x, y), size(width, height) {}

		[[nodiscard]] static RectT fromMinMax(Vec min, Vec max) {
			return RectT(min, max - min);
		}

		[[nodiscard]] static RectT fromCenter(Vec center, Vec sizeToUse) requires std::floating_point<T> {
			return RectT(center - sizeToUse / T(2), sizeToUse);
		}

		[[nodiscard]] T left() const { return position.x; }
		[[nodiscard]] T top() const { return position.y; }
		[[nodiscard]] T right() const { return position.x + size.x; }
		[[nodiscard]] T bottom() const { return position.y + size.y; }
		[[nodiscard]] T width() const { return size.x; }
		[[nodiscard]] T height() const { return size.y; }
		[[nodiscard]] T area() const { return size.x * size.y; }

		[[nodiscard]] Vec min() const { return position; }
		[[nodiscard]] Vec max() const { return position + size; }
		// For integer rectangles the center is rounded toward zero.
		[[nodiscard]] Vec center() const { return position + size / T(2); }

		[[nodiscard]] bool isEmpty() const {
			return size.x <= T(0) || size.y <= T(0);
		}

		[[nodiscard]] bool contains(Vec point) const {
			return point.x >= left() && point.x < right() && point.y >= top() && point.y < bottom();
		}

		// True when `other` lies completely inside this rectangle. An empty
		// rectangle is never contained.
		[[nodiscard]] bool contains(const RectT& other) const {
			return !other.isEmpty()
				&& other.left() >= left() && other.right() <= right()
				&& other.top() >= top() && other.bottom() <= bottom();
		}

		[[nodiscard]] bool intersects(const RectT& other) const {
			return !isEmpty() && !other.isEmpty()
				&& left() < other.right() && other.left() < right()
				&& top() < other.bottom() && other.top() < bottom();
		}

		// The overlapping part, or an empty rectangle when they do not overlap.
		[[nodiscard]] RectT intersection(const RectT& other) const {
			const T l = std::max(left(), other.left());
			const T t = std::max(top(), other.top());
			const T r = std::min(right(), other.right());
			const T b = std::min(bottom(), other.bottom());
			if (r <= l || b <= t) {
				return RectT(Vec(l, t), Vec(T(0), T(0)));
			}
			return RectT(l, t, r - l, b - t);
		}

		// The smallest rectangle containing both. An empty rectangle is ignored.
		[[nodiscard]] RectT unionWith(const RectT& other) const {
			if (isEmpty()) {
				return other;
			}
			if (other.isEmpty()) {
				return *this;
			}
			return fromMinMax(
				Vec(std::min(left(), other.left()), std::min(top(), other.top())),
				Vec(std::max(right(), other.right()), std::max(bottom(), other.bottom())));
		}

		// Grows on every side by `amount` (negative shrinks, possibly to empty).
		[[nodiscard]] RectT expanded(T amount) const {
			return RectT(position - Vec(amount), size + Vec(amount * T(2)));
		}

		[[nodiscard]] RectT expanded(Vec amount) const {
			return RectT(position - amount, size + amount * T(2));
		}

		[[nodiscard]] RectT translated(Vec offset) const {
			return RectT(position + offset, size);
		}

		friend bool operator==(const RectT&, const RectT&) = default;
	};

	using Rect = RectT<float>;
	using IRect = RectT<int>;

	[[nodiscard]] inline Rect toRect(const IRect& rect) {
		return Rect(Vec2(rect.position), Vec2(rect.size));
	}

	// The smallest integer rectangle that contains `rect`: floors the top-left
	// corner and ceils the bottom-right. For the tiles a float rectangle touches.
	[[nodiscard]] inline IRect enclosingIRect(const Rect& rect) {
		const IVec2 low = floorToInt(rect.min());
		const IVec2 high = ceilToInt(rect.max());
		return IRect::fromMinMax(low, high);
	}
}