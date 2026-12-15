#pragma once

#include <cstdint>
#include <functional>

#include "PlatformWindow.h"
#include "RuntimeFramePlatform.h"

namespace Engine::Runtime {

	// The real IFramePlatform: a Platform::Window plus the FrameContext of its GpuDevice.
	// Both must outlive this object.
	//
	// It also registers an SDL event watch for the lifetime of the object. While the OS runs
	// its own loop (dragging a window edge), SDL keeps sending SDL_EVENT_WINDOW_EXPOSED to the
	// watch, which forwards it to the redraw handler (see IFramePlatform::setRedrawHandler).
	class WindowFramePlatform final : public IFramePlatform {
	public:
		WindowFramePlatform(Platform::Window& window, Platform::FrameContext& frame);
		~WindowFramePlatform() override;

		WindowFramePlatform(const WindowFramePlatform&) = delete;
		WindowFramePlatform& operator=(const WindowFramePlatform&) = delete;
		WindowFramePlatform(WindowFramePlatform&&) = delete;
		WindowFramePlatform& operator=(WindowFramePlatform&&) = delete;

		bool pollEvent(SDL_Event& event) override;
		void handleWindowEvent(const SDL_Event& event) override;
		[[nodiscard]] bool closeRequested() const override;
		[[nodiscard]] bool isMinimized() const override;
		[[nodiscard]] Platform::FrameStatus beginGpuFrame() override;
		void endGpuFrame() override;
		void idle(int milliseconds) override;
		void setRedrawHandler(std::function<void()> handler) override;

		// Called by the SDL event watch (not by game code). Calls the redraw handler if the
		// event belongs to this window and arrives on the main thread. An exception from the
		// handler is logged and swallowed: it must not unwind through SDL's C code.
		void onWindowExposed(std::uint32_t windowId);

	private:
		Platform::Window& _window;
		Platform::FrameContext& _frame;
		std::function<void()> _redrawHandler;
		bool _watching = false;
	};

}