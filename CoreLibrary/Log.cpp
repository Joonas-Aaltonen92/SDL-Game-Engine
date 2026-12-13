#include "pch.h"   // must stay the first include (/Yu)
#include "Log.h"
#include "LogSinks.h"

#include <ctime>

namespace Engine::Core {
	namespace {
		std::string_view paddedName(LogLevel level) {
			switch (level) {
			case LogLevel::Trace: return "TRACE";
			case LogLevel::Debug: return "DEBUG";
			case LogLevel::Info:  return "INFO ";
			case LogLevel::Warn:  return "WARN ";
			case LogLevel::Error: return "ERROR";
			case LogLevel::Fatal: return "FATAL";
			default:              return "OFF  ";
			}
		}

		const char* colorFor(LogLevel level) {
			switch (level) {
			case LogLevel::Trace: return "\x1b[90m";
			case LogLevel::Debug: return "\x1b[36m";
			case LogLevel::Info:  return "\x1b[32m";
			case LogLevel::Warn:  return "\x1b[33m";
			case LogLevel::Error: return "\x1b[31m";
			case LogLevel::Fatal: return "\x1b[1;97;41m";
			default:              return "";
			}
		}

		std::string_view fileName(const char* path) {
			const std::string_view full(path);
			const std::size_t slash = full.find_last_of("/\\");
			return slash == std::string_view::npos ? full : full.substr(slash + 1);
		}

		std::string formatTime(std::chrono::system_clock::time_point time, bool utc) {
			const std::time_t seconds = std::chrono::system_clock::to_time_t(time);

			std::tm parts{};
#if defined(_WIN32)
			if (utc) {
				gmtime_s(&parts, &seconds);
			}
			else {
				localtime_s(&parts, &seconds);
			}
#else
			if (utc) {
				gmtime_r(&seconds, &parts);
			}
			else {
				localtime_r(&seconds, &parts);
			}
#endif

			auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(
				time - std::chrono::system_clock::from_time_t(seconds)).count();
			if (millis < 0 || millis > 999) {
				millis = 0;
			}

			return std::format("{:02}:{:02}:{:02}.{:03}", parts.tm_hour, parts.tm_min, parts.tm_sec, millis);
		}
	}

	std::string_view toString(LogLevel level) {
		switch (level) {
		case LogLevel::Trace: return "TRACE";
		case LogLevel::Debug: return "DEBUG";
		case LogLevel::Info:  return "INFO";
		case LogLevel::Warn:  return "WARN";
		case LogLevel::Error: return "ERROR";
		case LogLevel::Fatal: return "FATAL";
		default:              return "OFF";
		}
	}

	std::string formatRecord(const LogRecord& record, const LogFormatOptions& options) {
		std::string line;
		line.reserve(64 + record.message.size());

		if (options.color) {
			line += colorFor(record.level);
		}
		if (options.timestamp) {
			line += '[';
			line += formatTime(record.time, options.utc);
			line += "] ";
		}

		line += '[';
		line += paddedName(record.level);
		line += ']';

		if (!record.category.empty()) {
			line += " [";
			line += record.category;
			line += ']';
		}

		line += ' ';
		line += record.message;

		if (options.location && record.file != nullptr && record.level >= LogLevel::Warn) {
			line += " (";
			line += fileName(record.file);
			line += ':';
			line += std::to_string(record.line);
			line += ')';
		}

		if (options.color) {
			line += "\x1b[0m";
		}
		return line;
	}

	void Logger::addSink(std::shared_ptr<ILogSink> sink) {
		if (!sink) {
			return;
		}
		std::lock_guard<std::mutex> lock(mutex);
		sinks.push_back(std::move(sink));
	}

	bool Logger::removeSink(const std::shared_ptr<ILogSink>& sink) {
		std::lock_guard<std::mutex> lock(mutex);
		for (auto it = sinks.begin(); it != sinks.end(); ++it) {
			if (*it == sink) {
				sinks.erase(it);
				return true;
			}
		}
		return false;
	}

	void Logger::clearSinks() {
		std::lock_guard<std::mutex> lock(mutex);
		sinks.clear();
	}

	std::size_t Logger::sinkCount() {
		std::lock_guard<std::mutex> lock(mutex);
		return sinks.size();
	}

	void Logger::setFlushLevel(LogLevel newFlushLevel) {
		std::lock_guard<std::mutex> lock(mutex);
		flushLevel = newFlushLevel;
	}

	void Logger::flush() {
		std::lock_guard<std::mutex> lock(mutex);
		for (const auto& sink : sinks) {
			try {
				sink->flush();
			}
			catch (...) {
			}
		}
	}

	void Logger::write(LogLevel recordLevel, std::string_view category, std::string_view message,
		const char* file, std::uint32_t line) {
		if (!shouldLog(recordLevel)) {
			return;
		}

		LogRecord record;
		record.level = recordLevel;
		record.category = category;
		record.message = message;
		record.file = file;
		record.line = line;
		record.time = std::chrono::system_clock::now();

		std::lock_guard<std::mutex> lock(mutex);
		for (const auto& sink : sinks) {
			try {
				sink->write(record);
			}
			catch (...) {
				// Logging must never throw into the caller.
			}
		}

		if (recordLevel >= flushLevel) {
			for (const auto& sink : sinks) {
				try {
					sink->flush();
				}
				catch (...) {
				}
			}
		}
	}

	Logger& defaultLogger() {
		struct Holder {
			Logger logger;
			Holder() {
				installDefaultSinks(logger);
			}
		};
		static Holder holder;
		return holder.logger;
	}
}