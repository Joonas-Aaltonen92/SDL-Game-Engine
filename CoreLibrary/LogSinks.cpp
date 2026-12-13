#include "pch.h"   // must stay the first include (/Yu)
#include "LogSinks.h"

#include <algorithm>
#include <cstdio>

#if defined(_WIN32)
#include <Windows.h>
#else
#include <unistd.h>
#endif

namespace Engine::Core {
	namespace {
#if defined(_WIN32)
		// True if the stream is a console that now understands ANSI escapes.
		bool enableAnsiColor(DWORD standardHandle) {
			const HANDLE handle = GetStdHandle(standardHandle);
			if (handle == INVALID_HANDLE_VALUE || handle == nullptr) {
				return false;
			}
			DWORD mode = 0;
			if (!GetConsoleMode(handle, &mode)) {
				return false;                    // redirected to a file or pipe
			}
			if ((mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0) {
				return true;
			}
			return SetConsoleMode(handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
		}
#endif

#if defined(_WIN32)
		// OutputDebugStringA would show UTF-8 text as mojibake in Visual Studio's Output
		// window, so convert to UTF-16 first.
		void writeToDebugger(const std::string& utf8) {
			const int length = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), nullptr, 0);
			if (length <= 0) {
				OutputDebugStringA(utf8.c_str());
				return;
			}
			std::wstring wide(static_cast<std::size_t>(length), L'\0');
			MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), wide.data(), length);
			OutputDebugStringW(wide.c_str());
		}
#endif
	}

	// ---- ConsoleSink ------------------------------------------------------

	ConsoleSink::ConsoleSink(LogFormatOptions formatOptions, bool allowColor)
		:options(formatOptions) {
		bool useColor = false;
		if (allowColor) {
#if defined(_WIN32)
			useColor = enableAnsiColor(STD_OUTPUT_HANDLE);
#else
			useColor = isatty(fileno(stdout)) != 0;
#endif
		}
		options.color = useColor;           // only when the stream really is a color-capable terminal
	}

	void ConsoleSink::write(const LogRecord& record) {
		// One write call per line, so lines from different threads never split even if
		// this sink is used without a Logger in front of it.
		std::string line = formatRecord(record, options);
		line += '\n';
		std::FILE* stream = record.level >= LogLevel::Error ? stderr : stdout;
		std::fwrite(line.data(), 1, line.size(), stream);
	}

	void ConsoleSink::flush() {
		std::fflush(stdout);
		std::fflush(stderr);
	}

	// ---- DebuggerSink -----------------------------------------------------

	DebuggerSink::DebuggerSink(LogFormatOptions formatOptions)
		:options(formatOptions) {
		options.color = false;
	}

	void DebuggerSink::write(const LogRecord& record) {
#if defined(_WIN32)
		std::string line = formatRecord(record, options);
		line += '\n';
		writeToDebugger(line);
#else
		(void)record;
#endif
	}

	// ---- FileSink ---------------------------------------------------------

	FileSink::FileSink(const std::filesystem::path& path, bool append, LogFormatOptions formatOptions)
		:stream(path, std::ios::out | (append ? std::ios::app : std::ios::trunc))
		, options(formatOptions) {
		options.color = false;
	}

	void FileSink::write(const LogRecord& record) {
		if (!stream.is_open()) {
			return;
		}
		stream << formatRecord(record, options) << '\n';
	}

	void FileSink::flush() {
		if (stream.is_open()) {
			stream.flush();
		}
	}

	// ---- MemorySink -------------------------------------------------------

	MemorySink::MemorySink(std::size_t capacity)
		:capacityValue(capacity > 0 ? capacity : 1) {
		ring.reserve(std::min<std::size_t>(capacityValue, 4096));   // grows on demand beyond that
	}

	void MemorySink::write(const LogRecord& record) {
		Entry entry;
		entry.level = record.level;
		entry.category = std::string(record.category);
		entry.message = std::string(record.message);
		entry.file = record.file != nullptr ? std::string(record.file) : std::string();
		entry.line = record.line;
		entry.time = record.time;

		std::lock_guard<std::mutex> lock(mutex);
		if (ring.size() < capacityValue) {
			ring.push_back(std::move(entry));
		}
		else {
			ring[head] = std::move(entry);
			head = (head + 1) % capacityValue;
		}
		++written;
	}

	std::vector<MemorySink::Entry> MemorySink::snapshot() const {
		std::lock_guard<std::mutex> lock(mutex);
		std::vector<Entry> result;
		result.reserve(ring.size());
		for (std::size_t i = 0; i < ring.size(); ++i) {
			result.push_back(ring[(head + i) % ring.size()]);
		}
		return result;
	}

	std::size_t MemorySink::size() const {
		std::lock_guard<std::mutex> lock(mutex);
		return ring.size();
	}

	std::uint64_t MemorySink::totalWritten() const {
		std::lock_guard<std::mutex> lock(mutex);
		return written;
	}

	void MemorySink::clear() {
		std::lock_guard<std::mutex> lock(mutex);
		ring.clear();
		head = 0;
	}

	// ---- Defaults ---------------------------------------------------------

	void installDefaultSinks(Logger& logger) {
		logger.addSink(std::make_shared<ConsoleSink>());
		logger.addSink(std::make_shared<DebuggerSink>());
	}
}