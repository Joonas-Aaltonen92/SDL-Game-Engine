#include "pch.h"   // must stay the first include (/Yu)
#include "EngineAssert.h"
#include "Log.h"

#include <mutex>

namespace Engine::Core {
	namespace {
		std::mutex handlerMutex;

		AssertHandler& handlerStorage() {
			static AssertHandler handler;
			return handler;
		}

		AssertAction defaultHandler(const AssertInfo& info) {
			std::string text = "Assertion failed: ";
			text += info.expression;
			if (!info.message.empty()) {
				text += " - ";
				text += info.message;
			}

			Logger& logger = defaultLogger();
			logger.write(LogLevel::Fatal, "Assert", text, info.file, info.line);
			logger.flush();
			return AssertAction::Break;
		}
	}

	void setAssertHandler(AssertHandler handler) {
		std::lock_guard<std::mutex> lock(handlerMutex);
		handlerStorage() = std::move(handler);
	}

	AssertAction reportAssertFailure(const AssertInfo& info) {
		AssertHandler handler;
		{
			std::lock_guard<std::mutex> lock(handlerMutex);
			handler = handlerStorage();
		}
		// Called without the lock held, so a handler may itself log or assert.
		return handler ? handler(info) : defaultHandler(info);
	}
}