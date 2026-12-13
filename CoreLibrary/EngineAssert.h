#pragma once

#include <cstdint>
#include <format>
#include <functional>
#include <string>
#include <string_view>
#include <utility>

#if defined(_MSC_VER)
#include <intrin.h>
#define ENGINE_DEBUG_BREAK() __debugbreak()
#elif defined(__GNUC__) || defined(__clang__)
#define ENGINE_DEBUG_BREAK() __builtin_trap()
#else
#include <cstdlib>
#define ENGINE_DEBUG_BREAK() std::abort()
#endif

namespace Engine::Core {
	struct AssertInfo {
		std::string_view expression;         // the text of the failed condition
		std::string_view message;            // the formatted message, may be empty
		const char* file = nullptr;
		std::uint32_t line = 0;
		const char* function = nullptr;
	};

	enum class AssertAction {
		Break,       // stop in the debugger (the default)
		Continue     // carry on, for tests and for tools that report and recover
	};

	using AssertHandler = std::function<AssertAction(const AssertInfo&)>;

	// Replaces what happens when an assertion fails. An empty handler restores the
	// default, which logs the failure as Fatal (category "Assert") to the default
	// logger, flushes it and returns Break. Thread-safe.
	void setAssertHandler(AssertHandler handler);

	// Called by the macros. Returns what the handler decided.
	AssertAction reportAssertFailure(const AssertInfo& info);

	namespace detail {
		inline std::string assertMessage() {
			return {};
		}

		template<typename... Args>
		std::string assertMessage(std::format_string<Args...> format, Args&&... args) {
			return std::format(format, std::forward<Args>(args)...);
		}
	}
}

// Assertions are on unless NDEBUG is defined. Define ENGINE_ENABLE_ASSERTS to
// 0 or 1 (for example in the shared property sheet) to override.
#ifndef ENGINE_ENABLE_ASSERTS
#ifdef NDEBUG
#define ENGINE_ENABLE_ASSERTS 0
#else
#define ENGINE_ENABLE_ASSERTS 1
#endif
#endif

#if ENGINE_ENABLE_ASSERTS

	// ENGINE_ASSERT(index < size);
	// ENGINE_ASSERT(index < size, "index {} out of range (size {})", index, size);
	// The condition is not evaluated when assertions are off.
	//
	// Limitations of macros: a condition with a comma that is not inside parentheses,
	// such as template arguments, is split into several macro arguments and fails to
	// compile. Wrap it in an extra pair of parentheses:
	//     ENGINE_ASSERT((std::is_same_v<A, B>));
	// And because the macro formats a std::string, it cannot be used inside a
	// constexpr function.
#define ENGINE_ASSERT(condition, ...)                                                          \
		do{                                                                                        \
			if (!(condition)){                                                                     \
				const std::string engineAssertMessage_ = ::Engine::Core::detail::assertMessage(__VA_ARGS__); \
				if (::Engine::Core::reportAssertFailure(::Engine::Core::AssertInfo{                \
						#condition, engineAssertMessage_, __FILE__, static_cast<std::uint32_t>(__LINE__), __func__ }) \
					== ::Engine::Core::AssertAction::Break){                                       \
					ENGINE_DEBUG_BREAK();                                                          \
				}                                                                                  \
			}                                                                                      \
		} while (0)

	// Like ENGINE_ASSERT, but the condition is evaluated in every build. Use it
	// when the condition has a side effect you need.
#define ENGINE_VERIFY(condition, ...) ENGINE_ASSERT(condition, __VA_ARGS__)

// Marks code that must never run.
#define ENGINE_UNREACHABLE(...) ENGINE_ASSERT(false, __VA_ARGS__)

#else

#define ENGINE_ASSERT(condition, ...) ((void)sizeof(!(condition)))
#define ENGINE_VERIFY(condition, ...) ((void)(condition))

#if defined(_MSC_VER)
#define ENGINE_UNREACHABLE(...) __assume(0)
#elif defined(__GNUC__) || defined(__clang__)
#define ENGINE_UNREACHABLE(...) __builtin_unreachable()
#else
#define ENGINE_UNREACHABLE(...) ((void)0)
#endif

#endif