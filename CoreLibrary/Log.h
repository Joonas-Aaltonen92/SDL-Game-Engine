#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <format>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Compile-time floor: macros for levels below this compile to nothing.
// 0 = Trace ... 5 = Fatal. Defaults to everything in Debug and Info and above
// in Release. Define it in the shared property sheet to change it.
#ifndef ENGINE_LOG_MIN_LEVEL
#ifdef NDEBUG
#define ENGINE_LOG_MIN_LEVEL 2
#else
#define ENGINE_LOG_MIN_LEVEL 0
#endif
#endif

namespace Engine::Core {
	enum class LogLevel : std::uint8_t {
		Trace,
		Debug,
		Info,
		Warn,
		Error,
		Fatal,
		Off      // as a threshold: log nothing
	};

	// "TRACE", "DEBUG", "INFO", "WARN", "ERROR", "FATAL", "OFF"
	[[nodiscard]] std::string_view toString(LogLevel level);

	// What a sink receives. The views are only valid during write(): copy what
	// you need to keep.
	struct LogRecord {
		LogLevel level = LogLevel::Info;
		std::string_view category;
		std::string_view message;
		const char* file = nullptr;          // null when the caller gave no location
		std::uint32_t line = 0;
		std::chrono::system_clock::time_point time;
	};

	struct LogFormatOptions {
		bool timestamp = true;
		bool utc = false;                    // false: local time
		bool location = true;                // " (File.cpp:42)" for Warn and above
		bool color = false;                  // ANSI escape codes around the line
	};

	// "[12:34:56.789] [INFO ] [Renderer] Created 3 textures"
	// "[12:34:56.789] [WARN ] [Renderer] Slow frame (Renderer.cpp:42)"
	[[nodiscard]] std::string formatRecord(const LogRecord& record, const LogFormatOptions& options = {});

	// A destination for log records. write() is called with the logger's lock
	// held, so a sink must not log from inside write() or flush().
	class ILogSink {
	public:
		virtual ~ILogSink() = default;
		virtual void write(const LogRecord& record) = 0;
		virtual void flush() {}
	};

	// Thread-safe logger. Records go to every sink, in order, one record at a
	// time, so lines from different threads never interleave. A sink that
	// throws is ignored: logging never throws into game code.
	//
	//   logger.info("Renderer", "Created {} textures in {} ms", count, ms);
	//
	// Format strings are checked at compile time (std::format_string).
	class Logger {
	private:
		std::atomic<std::uint8_t> level{ static_cast<std::uint8_t>(LogLevel::Info) };
		std::mutex mutex;
		std::vector<std::shared_ptr<ILogSink>> sinks;
		LogLevel flushLevel = LogLevel::Error;

	public:
		Logger() = default;
		Logger(const Logger&) = delete;
		Logger& operator=(const Logger&) = delete;

		// Records below this level are dropped before they are formatted.
		void setLevel(LogLevel newLevel) {
			level.store(static_cast<std::uint8_t>(newLevel), std::memory_order_relaxed);
		}
		[[nodiscard]] LogLevel getLevel() const {
			return static_cast<LogLevel>(level.load(std::memory_order_relaxed));
		}
		[[nodiscard]] bool shouldLog(LogLevel recordLevel) const {
			return recordLevel < LogLevel::Off
				&& static_cast<std::uint8_t>(recordLevel) >= level.load(std::memory_order_relaxed);
		}

		void addSink(std::shared_ptr<ILogSink> sink);
		bool removeSink(const std::shared_ptr<ILogSink>& sink);
		void clearSinks();
		[[nodiscard]] std::size_t sinkCount();

		// Sinks are flushed after every record at this level or above
		// (default: Error), and whenever flush() is called.
		void setFlushLevel(LogLevel newFlushLevel);
		void flush();

		void write(LogLevel recordLevel, std::string_view category, std::string_view message,
			const char* file = nullptr, std::uint32_t line = 0);

		template<typename... Args>
		void log(LogLevel recordLevel, std::string_view category, std::format_string<Args...> format, Args&&... args) {
			if (shouldLog(recordLevel)) {
				write(recordLevel, category, std::format(format, std::forward<Args>(args)...));
			}
		}

		// The same with a source location, which the macros below supply.
		template<typename... Args>
		void logAt(const char* file, std::uint32_t line, LogLevel recordLevel, std::string_view category,
			std::format_string<Args...> format, Args&&... args) {
			if (shouldLog(recordLevel)) {
				write(recordLevel, category, std::format(format, std::forward<Args>(args)...), file, line);
			}
		}

		template<typename... Args>
		void trace(std::string_view category, std::format_string<Args...> format, Args&&... args) {
			log(LogLevel::Trace, category, format, std::forward<Args>(args)...);
		}
		template<typename... Args>
		void debug(std::string_view category, std::format_string<Args...> format, Args&&... args) {
			log(LogLevel::Debug, category, format, std::forward<Args>(args)...);
		}
		template<typename... Args>
		void info(std::string_view category, std::format_string<Args...> format, Args&&... args) {
			log(LogLevel::Info, category, format, std::forward<Args>(args)...);
		}
		template<typename... Args>
		void warn(std::string_view category, std::format_string<Args...> format, Args&&... args) {
			log(LogLevel::Warn, category, format, std::forward<Args>(args)...);
		}
		template<typename... Args>
		void error(std::string_view category, std::format_string<Args...> format, Args&&... args) {
			log(LogLevel::Error, category, format, std::forward<Args>(args)...);
		}
		template<typename... Args>
		void fatal(std::string_view category, std::format_string<Args...> format, Args&&... args) {
			log(LogLevel::Fatal, category, format, std::forward<Args>(args)...);
		}
	};

	// The process-wide logger used by the macros and by the engine libraries.
	// Created on first use with a console sink and a debugger sink; replace them
	// with clearSinks() / addSink(). Do not log from the destructors of other
	// static objects: this one is destroyed at exit.
	[[nodiscard]] Logger& defaultLogger();
}

// ENGINE_LOG_INFO("Category", "Loaded {} in {} ms", name, ms);
// The format string must be a literal. File and line are recorded and shown for
// Warn and above. ENGINE_LOG itself needs a level that is a compile-time
// constant (use the ENGINE_LOG_<LEVEL> forms, or Logger::log for a runtime level).
#define ENGINE_LOG(level, category, ...)                                                           \
	do{                                                                                            \
		constexpr int engineMinLevel_ = ENGINE_LOG_MIN_LEVEL;                                      \
		if constexpr (static_cast<int>(level) >= engineMinLevel_){                                 \
			::Engine::Core::Logger& engineLogger_ = ::Engine::Core::defaultLogger();               \
			if (engineLogger_.shouldLog(level)){                                                   \
				engineLogger_.logAt(__FILE__, static_cast<std::uint32_t>(__LINE__), level, category, __VA_ARGS__); \
			}                                                                                      \
		}                                                                                          \
	} while (0)

#define ENGINE_LOG_TRACE(category, ...) ENGINE_LOG(::Engine::Core::LogLevel::Trace, category, __VA_ARGS__)
#define ENGINE_LOG_DEBUG(category, ...) ENGINE_LOG(::Engine::Core::LogLevel::Debug, category, __VA_ARGS__)
#define ENGINE_LOG_INFO(category, ...)  ENGINE_LOG(::Engine::Core::LogLevel::Info,  category, __VA_ARGS__)
#define ENGINE_LOG_WARN(category, ...)  ENGINE_LOG(::Engine::Core::LogLevel::Warn,  category, __VA_ARGS__)
#define ENGINE_LOG_ERROR(category, ...) ENGINE_LOG(::Engine::Core::LogLevel::Error, category, __VA_ARGS__)
#define ENGINE_LOG_FATAL(category, ...) ENGINE_LOG(::Engine::Core::LogLevel::Fatal, category, __VA_ARGS__)