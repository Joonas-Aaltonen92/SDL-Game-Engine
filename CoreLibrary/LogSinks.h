#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>
#include "Log.h"

namespace Engine::Core {
	// Writes to stdout (stderr for Error and Fatal). Whether color is used is decided
	// by `allowColor` and by whether the terminal supports it (on Windows the console
	// is switched to ANSI mode when needed); `formatOptions.color` is ignored.
	// Without a console, writes go nowhere, harmlessly. Text is written as UTF-8: a
	// Windows console shows non-ASCII characters correctly only when its code page is
	// UTF-8 (SetConsoleOutputCP(CP_UTF8), which this sink does not change for you).
	class ConsoleSink final : public ILogSink {
	private:
		LogFormatOptions options;

	public:
		explicit ConsoleSink(LogFormatOptions formatOptions = {}, bool allowColor = true);

		void write(const LogRecord& record) override;
		void flush() override;
	};

	// Writes to the debugger's output window (Visual Studio's Output panel) with
	// OutputDebugString, converting the UTF-8 text to UTF-16 first. Does nothing on
	// other platforms.
	class DebuggerSink final : public ILogSink {
	private:
		LogFormatOptions options;

	public:
		explicit DebuggerSink(LogFormatOptions formatOptions = {});

		void write(const LogRecord& record) override;
	};

	// Appends to (or truncates) a text file. Output is buffered and reaches the disk
	// when the logger flushes (by default after every Error or Fatal record, and when
	// the file is closed). If the process crashes hard, the most recent buffered lines
	// can be lost: lower the logger's flush level (Logger::setFlushLevel) to keep more
	// of them, at the cost of more disk writes.
	class FileSink final : public ILogSink {
	private:
		std::ofstream stream;
		LogFormatOptions options;

	public:
		explicit FileSink(const std::filesystem::path& path, bool append = true, LogFormatOptions formatOptions = {});

		// False if the file could not be opened; records are then dropped.
		[[nodiscard]] bool isOpen() const { return stream.is_open(); }

		void write(const LogRecord& record) override;
		void flush() override;
	};

	// Keeps the most recent records in memory, for tests and for an in-game or
	// editor log window. Reading is safe from other threads.
	class MemorySink final : public ILogSink {
	public:
		struct Entry {
			LogLevel level = LogLevel::Info;
			std::string category;
			std::string message;
			std::string file;
			std::uint32_t line = 0;
			std::chrono::system_clock::time_point time;
		};

	private:
		mutable std::mutex mutex;
		std::vector<Entry> ring;
		std::size_t capacityValue;
		std::size_t head = 0;                // index of the oldest entry once the ring is full
		std::uint64_t written = 0;

	public:
		explicit MemorySink(std::size_t capacity = 256);

		void write(const LogRecord& record) override;

		// Oldest first.
		[[nodiscard]] std::vector<Entry> snapshot() const;
		[[nodiscard]] std::size_t size() const;
		[[nodiscard]] std::size_t capacity() const { return capacityValue; }
		// Every record ever written, including the ones the ring has dropped.
		[[nodiscard]] std::uint64_t totalWritten() const;
		void clear();
	};

	// Adds a ConsoleSink and a DebuggerSink.
	void installDefaultSinks(Logger& logger);
}