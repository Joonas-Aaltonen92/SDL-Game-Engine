#pragma once

#include <functional>

#include "GamepadRegistry.h"
#include "InputManager.h"
#include "InputSystem.h"      // also brings in EnTT (entt::registry)
#include "RuntimeFramePlatform.h"
#include "TimeHeaders.h"
#include "TimeManager.h"

namespace Engine::Runtime {

	// The game's logic, as callbacks. An empty function is skipped. All four phase
	// callbacks mirror the phases of Systems::SystemScheduler:
	//
	//   callbacks.beginFrame  = [&](float dt){ scheduler.beginFrame(registry, dt); };
	//   callbacks.fixedUpdate = [&](float dt){ scheduler.fixedUpdate(registry, dt); };
	//   callbacks.update      = [&](float dt){ scheduler.update(registry, dt); };
	//   callbacks.render      = [&](float alpha){ scheduler.render(registry, alpha); };
	struct FrameCallbacks {
		// Every polled event, after the window, the gamepad registry and the input manager
		// have seen it (for example for Dear ImGui or game-specific events).
		std::function<void(const SDL_Event&)> event;

		// Once per frame, after the services and before the fixed steps. dt is scaled.
		std::function<void(float)> beginFrame;

		// Once per fixed step (zero or more times per frame). The argument is the step length.
		std::function<void(float)> fixedUpdate;

		// Once per frame, after the fixed steps. dt is scaled.
		std::function<void(float)> update;

		// Once per frame, only while a GPU frame is open: draw everything here (including
		// the VirtualScreen present). The loop begins and ends the GPU frame itself.
		// The argument is the interpolation alpha (0..1).
		std::function<void(float)> render;
	};

	// InputSystem::update needs the registry, so the two go together. Set both or neither.
	struct InputDispatch {
		Input::InputSystem* system = nullptr;
		entt::registry* registry = nullptr;
	};

	// Optional per-frame services. A null pointer is skipped. None of them is owned.
	struct FrameServices {
		Input::InputManager* input = nullptr;        // beginFrame() and processEvent()
		Input::GamepadRegistry* gamepads = nullptr;  // processEvent() (hotplug)
		InputDispatch inputDispatch;                 // InputSystem::update(registry, dt)
		Time::TimerManager* timers = nullptr;
		Time::GameClock* gameClock = nullptr;
		Time::PlaytimeTracker* playtime = nullptr;   // fed with the unscaled delta
	};

	struct FrameLoopConfig {
		// How long to sleep per frame while nothing can be drawn (minimized window,
		// no swapchain). Without it the loop would spin at full speed. 0 = no sleep.
		int idleSleepMilliseconds = 10;

		// Redraw the window (render callback only, no game logic, no time advance) when the OS
		// asks for it while the loop is blocked, for example while a window edge is dragged on
		// Windows. Without it the last frame is stretched until the mouse button is released.
		bool redrawDuringLiveResize = true;
	};

	// One frame of the game, in a fixed order. The game keeps its own while loop:
	//
	//   FrameLoop loop(time, platform, callbacks, services);
	//   while (loop.tick()){}
	//
	// Order of tick():
	//   1. time.beginFrame()
	//   2. input.beginFrame()
	//   3. poll events: window, gamepads, input, then the game's event callback
	//   4. a close request ends the frame here: tick() returns false
	//   5. services: InputSystem, timers, game clock, playtime
	//   6. beginFrame callback
	//   7. fixedUpdate callback, once per fixed step
	//   8. update callback
	//   9. GPU frame: begin, render callback, end (skipped, with an idle sleep, while the
	//      window is minimized or has no swapchain)
	//  10. time.endFrame() (applies the FPS cap, if one is set)
	//
	// Live resize: if the OS blocks inside the event polling of step 3 (dragging a window edge
	// on Windows), the platform asks for redraws. The loop then draws a GPU frame with the
	// render callback only: no time advance, no services, no other callbacks. A redraw is only
	// ever done from inside the event polling, never in the middle of the game logic or of
	// another GPU frame, so render systems and the deferred-change flush never run while an
	// update is half done.
	//
	// Input is dispatched before the fixed steps, so input reaches the simulation in the
	// same frame. Time values are read from the TimeManager at the moment of each call.
	//
	// tick() returns false when a close was requested. The game may call
	// Window::cancelClose() and keep looping (for an "unsaved changes" prompt).
	// Do not call tick() from inside a callback. Main thread only.
	//
	// All referenced objects must outlive the FrameLoop. One FrameLoop per platform object: it
	// installs the platform's redraw handler and removes it again in its destructor.
	class FrameLoop final {
	public:
		FrameLoop(Time::TimeManager& time, IFramePlatform& platform, FrameCallbacks callbacks,
			FrameServices services = {}, FrameLoopConfig config = {});

		~FrameLoop();

		FrameLoop(const FrameLoop&) = delete;
		FrameLoop& operator=(const FrameLoop&) = delete;

		[[nodiscard]] bool tick();

	private:
		bool pollNext(SDL_Event& event);
		void runServices();
		void drawFrame();
		Platform::FrameStatus renderGpuFrame();
		void redrawFromPlatform();
		void idle();

		Time::TimeManager& _time;
		IFramePlatform& _platform;
		FrameCallbacks _callbacks;
		FrameServices _services;
		FrameLoopConfig _config;

		bool _polling = false;     // true only while the platform is polling events
		bool _redrawing = false;   // true while a live-resize redraw is drawing
	};

}