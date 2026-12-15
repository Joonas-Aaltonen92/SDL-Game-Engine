# Runtime (`Engine::Runtime`)

`FrameLoop`: one frame of the game, in a fixed order. The game keeps its own `while` loop in `main.cpp` and calls `tick()` once per frame.

**Depends on:** Platform (and through its headers Core's `Color.h` / `EngineMath.h`), Time, InputLibrary, InputSystemLibrary, EnTT (through `InputSystem.h`) and the SDL3 headers. It does **not** depend on `Systems`, Entity or InputSerialization: the game connects `Systems` through the callbacks.

## Files

| File | Contents |
|---|---|
| `RuntimeFramePlatform.h` | `IFramePlatform`: the window and GPU as an interface (so the loop is testable without a window) |
| `RuntimeWindowFramePlatform.h/.cpp` | `WindowFramePlatform`: the real implementation over `Platform::Window` + `Platform::FrameContext`; also owns the SDL event watch for live-resize redraws |
| `RuntimeFrameLoop.h/.cpp` | `FrameLoop`, `FrameCallbacks`, `FrameServices`, `InputDispatch`, `FrameLoopConfig` |
| `pch.h` / `pch.cpp` | The library's precompiled header |

## Usage

```cpp
// Declared in this order (destroyed in reverse). Everything the loop references must outlive it.
Time::TimeManager time;
Time::TimerManager timers;
Time::GameClock gameClock;
Time::PlaytimeTracker playtime;
Input::InputManager inputManager;
Input::GamepadRegistry gamepads;               // destroy before SDL_Quit()
entt::registry registry;
Input::InputSystem inputSystem(inputManager);
Systems::SystemScheduler scheduler;
// ... window, gpu, frame (FrameContext), screen as in the Platform README ...

Runtime::WindowFramePlatform platform(*window, frame);

Runtime::FrameCallbacks callbacks;
callbacks.beginFrame  = [&](float dt){ scheduler.beginFrame(registry, dt); };
callbacks.fixedUpdate = [&](float dt){ scheduler.fixedUpdate(registry, dt); };
callbacks.update      = [&](float dt){ scheduler.update(registry, dt); };
callbacks.render      = [&](float alpha){
	screen->clear(frame, Math::Colors::Black);
	scheduler.render(registry, alpha);
	screen->present(frame, Math::Colors::Black);
};

Runtime::FrameServices services;
services.input = &inputManager;
services.gamepads = &gamepads;
services.inputDispatch = { &inputSystem, &registry };   // both or neither
services.timers = &timers;
services.gameClock = &gameClock;
services.playtime = &playtime;

Runtime::FrameLoop loop(time, platform, callbacks, services);
while (loop.tick()){}
```

## Order of `tick()`

1. `time.beginFrame()`
2. `input.beginFrame()` (clears last frame's pressed/released edges)
3. Poll events. Each goes to the window, the gamepad registry, the input manager and finally the game's `event` callback.
4. A close request ends the frame here: `tick()` returns false.
5. Services: `InputSystem::update(registry, dt)`, timers, game clock, playtime (unscaled delta).
6. `beginFrame` callback
7. `fixedUpdate` callback, once per fixed step
8. `update` callback
9. GPU frame: `begin()`, `render` callback, `end()`
10. `time.endFrame()` (applies the FPS cap, if one is set)

- **Input reaches the simulation in the same frame:** it is dispatched (step 5) before the fixed steps. A pressed/released edge lasts the whole frame, so every fixed step of that frame sees it.
- **Time values are scaled** (`getDeltaTime()`), except playtime, which gets the unscaled delta. Values are read from the `TimeManager` at the moment of each call, so a callback that changes the time scale affects the later phases of the same frame.
- **The accumulator is always drained**, also when there is no `fixedUpdate` callback.
- **Empty callbacks and null services are skipped.** An `InputDispatch` with only one of its two pointers is skipped, not dereferenced.

## Closing

`tick()` returns false once a close was requested (OS close button, `SDL_EVENT_QUIT`, `Window::requestClose()`). The frame is not run. For an "unsaved changes" prompt, call `Window::cancelClose()` and keep looping: the next `tick()` runs normally.

## Minimized window and no swapchain

- **Minimized** (`Window::isMinimized()`): the GPU frame is not even begun, the game logic still runs, and the loop sleeps `idleSleepMilliseconds` (default 10).
- **`FrameStatus::NoSwapchain`**: nothing is rendered, `end()` is not called, and the loop sleeps the same way.
- **`FrameStatus::Error`**: nothing is rendered, `end()` is not called, no sleep (the GPU rejected one frame; Platform has logged it).
- With the minimized check first, the loop does not depend on whether a minimized window returns `NoSwapchain` (unverified in the Platform README).
- The sleep happens before `time.endFrame()`, so the next frame's delta includes it. It is far below the 0.1 s hitch clamp.
- `idleSleepMilliseconds = 0` turns the sleep off.

If the `render` callback throws, the GPU frame is still ended before the exception propagates.

## Live resize

On Windows, dragging a window edge (or the title bar) makes the OS run its own loop inside `SDL_PollEvent`, so the game loop stops and the last frame is stretched until the mouse button is released. SDL's answer is an event watch: while the OS loop runs, SDL keeps sending `SDL_EVENT_WINDOW_EXPOSED` to it, and an app may redraw directly from the watch.

- `WindowFramePlatform` registers that watch in its constructor and removes it in its destructor. For an expose event of its own window, on the main thread, it calls the **redraw handler** that `FrameLoop` installed (`IFramePlatform::setRedrawHandler`).
- A redraw is a bare GPU frame: `begin()`, the `render` callback, `end()`. **No time advance, no services, no other callbacks, no idle sleep.** The `render` callback therefore runs for redraws too: it must only draw.
- **Only from inside the event polling.** A redraw is ignored at any other moment: SDL also raises window events synchronously from calls such as `toggleFullscreen()` or `setSize()`, and drawing in the middle of `update` would run the render systems and the deferred-change flush while an update is half done. Redraws are also ignored while one is already drawing, and while the window is minimized.
- If the `render` callback throws during a redraw, the adapter logs it and swallows it: an exception must not unwind through SDL's C code. The GPU frame is still ended.
- `FrameLoopConfig::redrawDuringLiveResize` (default true) turns it off; the handler is then not installed.
- After the drag the next `tick()` sees a long frame; `TimeManager` clamps it to 0.1 s (a burst of up to 6 fixed steps).
- One `FrameLoop` per platform object: the loop installs the handler in its constructor and clears it in its destructor.

Not verified on real hardware yet: that SDL keeps sending expose events while the mouse is held still (the SDL header documents `data1 == 1` for live-resize expose events; the watch does not rely on it), a drag on a HiDPI display, and macOS/Linux (the watch is plain SDL, but only Windows is a target for now). `PlatformSmoke` is the place to check it.

## Testing seam

`IFramePlatform` is everything the loop needs from the window and the GPU: `pollEvent`, `handleWindowEvent`, `closeRequested`, `isMinimized`, `beginGpuFrame`, `endGpuFrame`, `idle`, `setRedrawHandler`. `WindowFramePlatform` is the only real implementation. Tests implement the interface with a fake that records calls.

## Integration

- Static library project with `Engine.Common.props` attached (SDL3 and EnTT include paths).
- Additional include directories: Platform, Core, Time, InputLibrary, InputSystemLibrary.
- `pch.cpp` is `/Yc`, the other `.cpp` files are `/Yu` and start with `#include "pch.h"`.
- **No `SDL3.lib`, no `Engine.App.props` in this project** (a static library forwards its linker inputs to every project that references it). Only executables link SDL3.
- An executable adds the `Runtime` header folder and project references to `Runtime`, `Platform`, `Core`, `Time`, `InputLibrary` and `InputSystemLibrary` (also `PlatformSmoke`, which now runs on `FrameLoop`; its include directories gain `Runtime` and `InputSystemLibrary`).

## Tests

`RuntimeTests` (no precompiled header, own `main`, non-zero exit code on failure) uses the **real** `TimeManager` (on a fake clock), `TimerManager`, `InputManager`, `GameClock` and friends, with a fake `IFramePlatform`:

- Exact call order of one frame with all services set; events drained before the close check; a close in the middle of the event queue; cancelling a close.
- Input pressed in a frame is seen by the event, begin, every fixed step, update and render phase of that frame, and gone in the next.
- Callback arguments: scaled dt, fixed step length, interpolation alpha in `[0, 1]`.
- Pause and slow motion; fixed-step counts compared with a second `TimeManager` driven by the canonical loop (including a 240-frame run with hitches, pausing and time-scale changes).
- Accumulator drained without a fixed callback.
- GPU statuses: `Ready`, `NoSwapchain`, `Error`, minimized; the idle sleep and its configuration; `end()` after a throwing render callback.
- `InputSystem` dispatch through a real `InputListenerComponent`: a press is dispatched after the events and the close check, before the other services, the `beginFrame` callback and every fixed step; it gets the scaled dt (0 while paused); a held key keeps dispatching on frames without events.
- `PlaytimeTracker` is fed the unscaled delta (it keeps counting while time is paused; a 2 s hitch counts as the 0.1 s clamp); `setCounting(false)` is respected.
- `time.endFrame()` is called once per frame (shown through the FPS cap: `TimeManager::endFrame` sleeps in real time even on a fake clock; only a lower bound of about 19 ms for a 50 FPS cap is checked).
- Live resize: the handler is installed and cleared with the loop (and not installed when switched off); redraws inside the event polling are bare GPU frames (no logic, no services, no time advance); they are ignored from every callback, between frames and while a redraw is drawing; skipped while minimized; `NoSwapchain` / `Error` inside a redraw neither end the frame nor idle; a throwing render callback ends the frame and leaves the loop usable.
- Game clock follows scaled time; scaled timers stand still while paused; null and half-set services.

**Not covered by the unit tests:** the SDL event watch inside `WindowFramePlatform` (it needs a real window; it was checked against a stand-in SDL: right window only, main thread only, exceptions swallowed, watch removed on destruction) and everything that needs a real window or GPU: the smoke test is the check for those.

**Not observable:** that `GamepadRegistry::processEvent` is called (it only does something with a real device). Also not tested: the relative order of the timers, the game clock and playtime among themselves (only that each runs; the timers are also checked to run after the input dispatch and before the callbacks). The checks that read real time (the FPS cap test) only use a lower bound, so a loaded machine cannot make them fail.

Project setup: `Engine.Tests.props` **plus** `Engine.Common.props` (SDL3, EnTT) **plus** `Engine.App.props` (`TimeManager` links SDL3 for its default clock, so `SDL3.lib` and `SDL3.dll` are needed). Include directories: `Runtime`, Platform, Core, Time, InputLibrary, InputSystemLibrary. Project reference to `Runtime`, `Time`, `InputLibrary`, `InputSystemLibrary`.
