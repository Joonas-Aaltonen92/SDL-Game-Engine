#pragma once

#include <functional>

#include "PlatformFrameContext.h"   // Platform::FrameStatus

// Forward declaration so this header does not pull in SDL.
union SDL_Event;

namespace Engine::Runtime {

	// Everything FrameLoop needs from the window and the GPU, as an interface, so the
	// frame order can be tested without a real window. WindowFramePlatform is the real
	// implementation; tests use a fake.
	class IFramePlatform {
	public:
		virtual ~IFramePlatform() = default;

		// Next pending SDL event, or false when the queue is empty.
		virtual bool pollEvent(SDL_Event& event) = 0;

		// Receives every polled event (Window::processEvent: close requests).
		virtual void handleWindowEvent(const SDL_Event& event) = 0;

		[[nodiscard]] virtual bool closeRequested() const = 0;
		[[nodiscard]] virtual bool isMinimized() const = 0;

		// FrameContext::begin(). Ready: render, then endGpuFrame(). NoSwapchain / Error:
		// skip rendering and do NOT call endGpuFrame().
		[[nodiscard]] virtual Platform::FrameStatus beginGpuFrame() = 0;
		virtual void endGpuFrame() = 0;

		// Sleeps for roughly this long (used while nothing can be drawn).
		virtual void idle(int milliseconds) = 0;

		// The platform calls this handler when the OS wants the window redrawn while the loop
		// cannot run: on Windows, while a window edge is dragged, pollEvent() does not return.
		// FrameLoop installs a handler in its constructor and clears it (empty function) in its
		// destructor. The handler is only ever called from inside pollEvent(), on the main thread.
		virtual void setRedrawHandler(std::function<void()> handler) = 0;
	};

}