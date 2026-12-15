#include "pch.h"
#include "RuntimeFrameLoop.h"

namespace Engine::Runtime {

	namespace {

		// Ends the GPU frame when leaving the scope, also if the render callback throws.
		class GpuFrameGuard final {
		public:
			explicit GpuFrameGuard(IFramePlatform& platform) noexcept : _platform(platform) {}
			~GpuFrameGuard() { _platform.endGpuFrame(); }
			GpuFrameGuard(const GpuFrameGuard&) = delete;
			GpuFrameGuard& operator=(const GpuFrameGuard&) = delete;

		private:
			IFramePlatform& _platform;
		};

	}

	FrameLoop::FrameLoop(Time::TimeManager& time, IFramePlatform& platform, FrameCallbacks callbacks,
		FrameServices services, FrameLoopConfig config)
		: _time(time), _platform(platform), _callbacks(std::move(callbacks)),
		_services(services), _config(config) {
		if (_config.redrawDuringLiveResize) {
			_platform.setRedrawHandler([this] { redrawFromPlatform(); });
		}
	}

	FrameLoop::~FrameLoop() {
		if (_config.redrawDuringLiveResize) {
			_platform.setRedrawHandler({});
		}
	}

	bool FrameLoop::tick() {
		_time.beginFrame();
		if (_services.input) {
			_services.input->beginFrame();
		}

		SDL_Event event;
		while (pollNext(event)) {
			_platform.handleWindowEvent(event);
			if (_services.gamepads) {
				_services.gamepads->processEvent(event);
			}
			if (_services.input) {
				_services.input->processEvent(event);
			}
			if (_callbacks.event) {
				_callbacks.event(event);
			}
		}

		if (_platform.closeRequested()) {
			return false;
		}

		runServices();

		if (_callbacks.beginFrame) {
			_callbacks.beginFrame(_time.getDeltaTime());
		}

		// The loop always drains the accumulator, even without a fixedUpdate callback.
		const float fixedDelta = static_cast<float>(_time.getFixedDelta());
		while (_time.consumeFixedStep()) {
			if (_callbacks.fixedUpdate) {
				_callbacks.fixedUpdate(fixedDelta);
			}
		}

		if (_callbacks.update) {
			_callbacks.update(_time.getDeltaTime());
		}

		drawFrame();

		_time.endFrame();
		return true;
	}

	bool FrameLoop::pollNext(SDL_Event& event) {
		// A live-resize redraw is only allowed while the platform is inside pollEvent().
		struct Reset {
			bool& flag;
			~Reset() { flag = false; }
		};
		_polling = true;
		const Reset reset{ _polling };
		return _platform.pollEvent(event);
	}

	void FrameLoop::runServices() {
		const InputDispatch& dispatch = _services.inputDispatch;
		if (dispatch.system && dispatch.registry) {
			dispatch.system->update(*dispatch.registry, _time.getDeltaTime());
		}
		if (_services.timers) {
			_services.timers->update(_time);
		}
		if (_services.gameClock) {
			_services.gameClock->update(_time);
		}
		if (_services.playtime) {
			_services.playtime->update(_time.getUnscaledDeltaTime());
		}
	}

	void FrameLoop::drawFrame() {
		if (_platform.isMinimized()) {
			idle();
			return;
		}
		if (renderGpuFrame() == Platform::FrameStatus::NoSwapchain) {
			idle();
		}
	}

	Platform::FrameStatus FrameLoop::renderGpuFrame() {
		const Platform::FrameStatus status = _platform.beginGpuFrame();
		if (status == Platform::FrameStatus::Ready) {
			GpuFrameGuard guard(_platform);
			if (_callbacks.render) {
				_callbacks.render(_time.getInterpolationAlpha());
			}
		}
		return status;
	}

	void FrameLoop::redrawFromPlatform() {
		if (!_polling || _redrawing) {
			return;
		}
		if (_platform.isMinimized()) {
			return;
		}
		struct Reset {
			bool& flag;
			~Reset() { flag = false; }
		};
		_redrawing = true;
		const Reset reset{ _redrawing };
		(void)renderGpuFrame();   // no idle sleep: the OS is waiting for this frame
	}

	void FrameLoop::idle() {
		if (_config.idleSleepMilliseconds > 0) {
			_platform.idle(_config.idleSleepMilliseconds);
		}
	}

}