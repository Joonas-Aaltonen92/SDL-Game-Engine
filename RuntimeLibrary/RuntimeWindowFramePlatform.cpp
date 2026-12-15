#include "pch.h"
#include "RuntimeWindowFramePlatform.h"

#include <exception>

#include "Log.h"

namespace Engine::Runtime {

	namespace {

		bool SDLCALL exposedWatch(void* userdata, SDL_Event* event) {
			if (event->type == SDL_EVENT_WINDOW_EXPOSED) {
				static_cast<WindowFramePlatform*>(userdata)->onWindowExposed(event->window.windowID);
			}
			return true;   // the return value of a watch is ignored
		}

	}

	WindowFramePlatform::WindowFramePlatform(Platform::Window& window, Platform::FrameContext& frame)
		: _window(window), _frame(frame) {
		_watching = SDL_AddEventWatch(&exposedWatch, this);
		if (!_watching) {
			ENGINE_LOG_WARN("Runtime", "Could not register the live-resize redraw watch: {}", SDL_GetError());
		}
	}

	WindowFramePlatform::~WindowFramePlatform() {
		if (_watching) {
			SDL_RemoveEventWatch(&exposedWatch, this);
		}
	}

	bool WindowFramePlatform::pollEvent(SDL_Event& event) {
		return SDL_PollEvent(&event);
	}

	void WindowFramePlatform::handleWindowEvent(const SDL_Event& event) {
		_window.processEvent(event);
	}

	bool WindowFramePlatform::closeRequested() const {
		return _window.closeRequested();
	}

	bool WindowFramePlatform::isMinimized() const {
		return _window.isMinimized();
	}

	Platform::FrameStatus WindowFramePlatform::beginGpuFrame() {
		return _frame.begin();
	}

	void WindowFramePlatform::endGpuFrame() {
		(void)_frame.end();   // failures are logged by FrameContext
	}

	void WindowFramePlatform::idle(int milliseconds) {
		if (milliseconds > 0) {
			SDL_Delay(static_cast<Uint32>(milliseconds));
		}
	}

	void WindowFramePlatform::setRedrawHandler(std::function<void()> handler) {
		_redrawHandler = std::move(handler);
	}

	void WindowFramePlatform::onWindowExposed(std::uint32_t windowId) {
		if (windowId != _window.id() || !_redrawHandler || !SDL_IsMainThread()) {
			return;
		}
		try {
			_redrawHandler();
		}
		catch (const std::exception& e) {
			ENGINE_LOG_ERROR("Runtime", "Exception in the live-resize redraw: {}", e.what());
		}
		catch (...) {
			ENGINE_LOG_ERROR("Runtime", "Unknown exception in the live-resize redraw");
		}
	}

}