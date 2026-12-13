# Core Library

The basics every other engine library leans on, as one static library: a thread-safe logger with pluggable sinks, assertions with a replaceable failure handler, and a thin math layer over GLM.

Two namespaces:

- **`Engine::Core`**: logging and assertions.
- **`Engine::Math`**: vectors, scalar helpers, rectangles and colors. Header-only.

Examples below omit the prefixes.

**Depends on:** the C++ standard library (C++20, for `std::format`; Visual Studio 2022 17.2 or later) and GLM for the math headers. On Windows the log sinks use the Windows API, but only inside `LogSinks.cpp`.

## Contents

| Component | Namespace | Purpose |
|---|---|---|
| `Logger`, `ILogSink` | Core | Filters records by level and delivers them to sinks. Thread-safe |
| `ConsoleSink`, `DebuggerSink`, `FileSink`, `MemorySink` | Core | The sinks that come with the library |
| `defaultLogger()`, `ENGINE_LOG_INFO(...)` and friends | Core | The process-wide logger and the macros that record file and line |
| `ENGINE_ASSERT`, `ENGINE_VERIFY`, `ENGINE_UNREACHABLE`, `setAssertHandler()` | Core | Assertions, and what happens when one fails |
| Aliases (`Vec2`, `IVec2`, `Mat4`, `Quat`, ...), constants, scalar and 2D vector helpers | Math | The engine's names for GLM's types and the helpers games reach for constantly |
| `RectT<T>`, `Rect`, `IRect` | Math | Axis-aligned rectangles, float and integer |
| `Color`, `Colors::` | Math | RGBA color with float channels, byte and hex conversion |

## Files

| File | Contents |
|---|---|
| `Log.h` / `Log.cpp` | `LogLevel`, `LogRecord`, `ILogSink`, `Logger`, `formatRecord`, `defaultLogger`, the logging macros |
| `LogSinks.h` / `LogSinks.cpp` | The four sinks and `installDefaultSinks()` |
| `EngineAssert.h` / `Assert.cpp` | The assertion macros and the failure handler |
| `EngineMath.h` | Aliases, constants, scalar and 2D vector helpers (header-only) |
| `Rect.h` | `RectT`, `Rect`, `IRect`, `toRect`, `enclosingIRect` (header-only) |
| `Color.h` | `Color` and the named colors (header-only) |
| `Core.h` | Umbrella header that includes all of the above |

The headers are called `EngineAssert.h` and `EngineMath.h` on purpose. A header named `Assert.h` or `Math.h` shadows the standard `<assert.h>` and `<math.h>` once its folder is on an include path, and breaks the standard library.

## Integration

- Add the library's header folder to **Additional Include Directories** and link `Core.lib` (add the project as a reference). The math headers are header-only, but they are part of the same folder and project.
- The library has its own `pch.h` / `pch.cpp` (set to `/Yc`); every source file starts with `#include "pch.h"` and uses `/Yu`.
- Import `Engine.Common.props`. It defines `NOMINMAX` (needed because `LogSinks.cpp` includes `Windows.h`), the C++20 standard, the runtime library, the GLM include path and `GLM_FORCE_DEPTH_ZERO_TO_ONE` (Vulkan's clip space has depth 0 to 1). Every project must see the same GLM macros, so keep them in that one sheet.
- `Core.h` includes the math headers, so GLM must be on the include path wherever you include it. For logging and assertions alone, include `Log.h`, `LogSinks.h` and `EngineAssert.h` directly.
- To change the compile-time settings (`ENGINE_LOG_MIN_LEVEL`, `ENGINE_ENABLE_ASSERTS`), define them in `Engine.Common.props`, so every project agrees.
- GLM's default constructor leaves values uninitialized unless `GLM_FORCE_CTOR_INIT` is defined. The engine's own types value-initialize their members; in your code write `Vec2 v{};` rather than `Vec2 v;`.

## Logging

```cpp
Logger logger;
logger.addSink(std::make_shared<ConsoleSink>());
logger.addSink(std::make_shared<FileSink>("game.log", /*append*/ false));

logger.info("Renderer", "Created {} textures in {} ms", count, ms);
logger.warn("Audio", "Missing sound: {}", name);
logger.setLevel(LogLevel::Debug);
```

The default logger needs no setup. It starts with a console sink and a debugger sink, and the macros use it:

```cpp
ENGINE_LOG_INFO("Renderer", "Created {} textures", count);
ENGINE_LOG_WARN("Audio", "Missing sound: {}", name);     // shows "(Audio.cpp:42)" for Warn and above
ENGINE_LOG_TRACE("Input", "key {} down", key);           // compiled out in Release by default

defaultLogger().clearSinks();                             // replace the default sinks
defaultLogger().addSink(std::make_shared<FileSink>("game.log"));
```

**Levels** are `Trace`, `Debug`, `Info`, `Warn`, `Error`, `Fatal`, and `Off` as a threshold. The default level is `Info`.

- **Format strings** use `std::format` and are checked at compile time. A wrong placeholder or argument count is a compile error. The macros need a literal format string.
- **Dropped records cost nothing.** A record below the level is rejected before it is formatted, so its arguments are never converted to text. The arguments are still evaluated at the call site, so avoid expensive expressions in them.
- **Compile-time floor.** `ENGINE_LOG_MIN_LEVEL` (0 = Trace ... 5 = Fatal) removes lower-level macros entirely. It defaults to 0 in Debug and 2 (Info) when `NDEBUG` is defined.
- **Thread-safe.** Records from any thread reach the sinks one at a time, so lines never interleave. `setLevel` and `getLevel` are atomic.
- **Logging never throws.** A sink that throws is ignored and the others still receive the record.
- **Flushing.** Sinks are flushed after every record at the flush level or above (default `Error`) and when you call `flush()`. Change it with `setFlushLevel()`.

### Sinks

| Sink | Behaviour |
|---|---|
| `ConsoleSink(options, allowColor)` | stdout, and stderr for Error and Fatal. Color only when the terminal supports it (Windows consoles are switched to ANSI mode). `options.color` is ignored |
| `DebuggerSink(options)` | `OutputDebugString`, so lines appear in Visual Studio's Output window. UTF-8 text is converted to UTF-16. Does nothing on other platforms |
| `FileSink(path, append = true, options)` | Appends to or truncates a text file. `isOpen()` is false if the file could not be opened, and records are then dropped quietly |
| `MemorySink(capacity = 256)` | Keeps the most recent records. `snapshot()` returns them oldest first and is safe from other threads. For tests and an in-game or editor log window |

`LogFormatOptions` controls the text of a line: `timestamp`, `utc` (default is local time), `location` and `color`. `formatRecord(record, options)` gives you the same formatting directly:

```
[22:13:20.123] [INFO ] [Renderer] Created 3 textures
[22:13:20.123] [WARN ] [Audio] Missing sound: jump (Audio.cpp:42)
```

Write your own destination by deriving from `ILogSink`:

```cpp
class MySink final : public ILogSink {
    void write(const LogRecord& record) override { /* record.level, category, message, file, line, time */ }
};
```

The views inside a `LogRecord` are only valid during `write()`: copy what you keep.

## Assertions

```cpp
ENGINE_ASSERT(index < size);
ENGINE_ASSERT(index < size, "index {} out of range (size {})", index, size);
ENGINE_VERIFY(file.open(), "could not open {}", name);     // the condition runs in every build
ENGINE_UNREACHABLE("unknown state {}", state);
```

- **On or off.** Assertions are on unless `NDEBUG` is defined. Set `ENGINE_ENABLE_ASSERTS` to 0 or 1 to override.
- **Evaluation.** In an enabled build `ENGINE_ASSERT` evaluates its condition once, and the message arguments only when the assertion fails. When assertions are off the condition is not evaluated at all, so it must not have side effects you need. `ENGINE_VERIFY` evaluates its condition in every build and only checks it when assertions are on.
- **`ENGINE_UNREACHABLE`** reports a failure when assertions are on, and is an optimizer hint (`__assume(0)`) when they are off. Reaching it with assertions off is undefined behaviour.
- **Default handler.** A failure is logged as `Fatal` (category `Assert`) to the default logger, flushed, and the program breaks into the debugger.
- **Custom handler.** `setAssertHandler()` replaces what happens, for tests or for tools that report and recover. The handler receives an `AssertInfo` (expression, message, file, line, function) and returns `AssertAction::Break` or `AssertAction::Continue`. Passing an empty handler restores the default. The handler may itself replace the handler.

```cpp
setAssertHandler([](const AssertInfo& info) {
    report(info.expression, info.message, info.file, info.line);
    return AssertAction::Continue;
});
```


## Math

A thin layer over GLM. Anything GLM already does well (`dot`, `cross`, `normalize`, `mix`, `clamp`, matrix and projection functions) is used from GLM directly rather than wrapped. Everything here is in `Engine::Math` and header-only.

### Math conventions

- **2D space is y-down**, with the origin at the top-left. This suits pixel art and SDL. "Up" is negative y.
- **Angles are in radians.** Positive angles turn from +x toward +y, which is clockwise on screen.
- **Rectangles are half-open.** They include their left and top edges and exclude their right and bottom edges, so rectangles that only touch do not overlap, and tiles of width 1 at integer positions tile perfectly.

### Aliases and constants

```cpp
Vec2 Vec3 Vec4        // glm::vec2 ...
IVec2 IVec3 IVec4     // glm::ivec2 ...
UVec2
Mat3 Mat4 Quat

Pi  Tau  HalfPi  Epsilon   // Epsilon = 1e-5f
```

### Scalar helpers

| Function | Behaviour |
|---|---|
| `toRadians(deg)`, `toDegrees(rad)` | Angle conversion. `constexpr` |
| `nearlyEqual(a, b, eps = Epsilon)` | True when the values differ by at most `eps` absolutely or relative to their size. Equal infinities are equal; any other pair involving an infinity or NaN is not |
| `sign(x)` | -1, 0 or +1 as a float. `constexpr` |
| `approach(current, target, maxDelta)` | Moves toward the target without overshooting. A negative step counts as positive. `constexpr` |
| `remap(v, inMin, inMax, outMin, outMax)` | Maps between ranges without clamping. A zero-width input range returns `outMin`. `constexpr` |
| `remapClamped(...)` | Like `remap`, but the result stays inside the output range, even when it is reversed |
| `wrap(v, min, max)` | Wraps into `[min, max)`. An empty range returns `min`. Never returns `max` itself |
| `wrapAngle(rad)` | Wraps into `[-Pi, Pi)` |

### 2D vector helpers

| Function | Behaviour |
|---|---|
| `lengthSquared(v)` | `x*x + y*y` |
| `safeNormalize(v, fallback = {0,0})` | The unit vector, or `fallback` when `v` is (almost) zero, infinite or NaN. Never produces NaN, and works for very large vectors |
| `perpendicular(v)` | Turned 90 degrees in the positive direction: +x becomes +y |
| `rotated(v, rad)` | Rotates by an angle. The length is kept |
| `fromAngle(rad)`, `angleOf(v)` | Unit vector for an angle, and the angle of a vector in `(-Pi, Pi]` (0 for the zero vector) |
| `moveTowards(current, target, maxDistance)` | Moves toward the target without overshooting. A negative distance counts as positive |
| `nearlyEqual(a, b, eps)` | Component-wise, for `Vec2` |
| `floorToInt(v)`, `ceilToInt(v)` | Round each component to an `IVec2`. Negative positions round the right way for tiles. NaN becomes 0 and out-of-range values saturate, so there is no undefined behaviour |

```cpp
IVec2 tile = floorToInt(worldPosition / 16.0f);       // world position to 16-pixel tile coordinate
Vec2 velocity = safeNormalize(input) * speed;          // no NaN when the stick is centered
position = moveTowards(position, target, speed * dt);
```

### Rect and IRect

```cpp
Rect  r(10.0f, 20.0f, 30.0f, 40.0f);       // x, y, width, height
Rect  c = Rect::fromCenter(Vec2{ 100, 100 }, Vec2{ 32, 16 });
IRect cell(2, 3, 4, 5);                    // integer: atlas cells, tile ranges, pixel regions
```

`RectT<T>` stores `position` (the top-left corner) and `size`. `Rect` is `RectT<float>` and `IRect` is `RectT<int>`.

| Member | Behaviour |
|---|---|
| `left()`, `top()`, `right()`, `bottom()`, `width()`, `height()`, `area()` | Edges and measures |
| `min()`, `max()`, `center()` | Corners and center. For an `IRect` the center rounds toward zero |
| `fromMinMax(min, max)`, `fromCenter(center, size)` | Constructors. `fromCenter` exists for floating-point types only |
| `isEmpty()` | True when the width or height is not positive |
| `contains(point)` | Half-open test: the top-left corner is inside, the bottom-right edge is not |
| `contains(rect)` | True when the other rectangle lies completely inside. An empty rectangle is never contained |
| `intersects(rect)` | True when they overlap. Touching edges do not overlap, and empty rectangles intersect nothing |
| `intersection(rect)` | The overlapping part, or an empty rectangle |
| `unionWith(rect)` | The smallest rectangle containing both. An empty rectangle is ignored |
| `expanded(amount)`, `expanded(vec)` | Grows on every side. A negative amount shrinks, possibly to empty |
| `translated(offset)` | Moves the rectangle |
| `==`, `!=` | Member-wise comparison |

Free functions: `toRect(irect)` converts to a float rectangle, and `enclosingIRect(rect)` gives the smallest integer rectangle that covers a float one (it floors the top-left corner and ceils the bottom-right), for example the tiles a sprite touches.

### Color

```cpp
Color a(1.0f, 0.5f, 0.0f);                       // opaque orange; the alpha defaults to 1
Color b = Color::fromRGBA8(255, 128, 0, 64);
Color c = Color::fromHex(0xFF8000);              // 0xRRGGBB, opaque
Color d = Color::fromHexRGBA(0xFF800040);        // 0xRRGGBBAA
uint32_t packed = a.toRGBA8();                   // 0xRRGGBBAA
Color mid = Color::lerp(Colors::Red, Colors::Blue, 0.5f);
```

- **Channels** are floats, normally 0 to 1. The library does no sRGB or linear conversion: choose one and stay with it (pixel art usually just uses the values it was drawn with).
- `toRGBA8()` clamps each channel to 0..1 and rounds. A NaN channel counts as 0. Every byte value survives a round trip through `fromRGBA8`.
- `withAlpha(a)`, `premultiplied()`, `toVec4()`, and `Color::lerp(from, to, t)` with `t` clamped to 0..1.
- Almost everything is `constexpr`, so colors can be compile-time constants.
- Named colors in `Colors::`: `Transparent`, `Black`, `White`, `Gray`, `Red`, `Green`, `Blue`, `Yellow`, `Cyan`, `Magenta`.


## Testing

The `CoreTests` project covers the whole library. It returns a non-zero exit code if any check fails.

- **Logging and assertions:** `LogTests.cpp`, `AssertTests.cpp` and `AssertDisabledTests.cpp`. The logging tests include multi-threaded logging; run them under ThreadSanitizer when you can.
- **Math:** `MathTests.cpp`, `RectTests.cpp` and `ColorTests.cpp`. They cover the helpers (including infinities, NaN and very large values), the half-open rectangle rules for both `Rect` and `IRect`, the conversions between them, and the byte and hex conversions of `Color`. Several helpers are also checked with `static_assert`, so they are verified at compile time.
- A shared `TestSupport.h` (the `CHECK` macro) and `main.cpp`.
- In a Release configuration (`NDEBUG`) assertions are off, so `AssertTests.cpp` skips itself. `AssertDisabledTests.cpp` covers that configuration in every build.
- Import `Engine.Common.props` and `Engine.Tests.props` (no precompiled header). Keep it a separate project from other libraries' tests.

## Design notes and limitations

**Logging and assertions**

- **Macro commas.** A condition with a comma outside parentheses, such as template arguments, is split into several macro arguments and fails to compile. Wrap it: `ENGINE_ASSERT((std::is_same_v<A, B>))`. The assertion macros also cannot be used inside `constexpr` functions.
- **Sinks must not log or assert.** The logger holds its lock while it calls a sink, so a sink that logs, or that triggers a failed assertion, deadlocks.
- **Hard crashes can lose the last lines.** `FileSink` is buffered. After an access violation the most recent lines may not be on disk. Lower the flush level to keep more of them, at the cost of more disk writes.
- **Console text is UTF-8.** A Windows console shows non-ASCII characters correctly only when its code page is UTF-8. The sink does not change the code page for you.
- **Static destruction.** The default logger is destroyed at program exit. Do not log from the destructors of other static objects.
- Everything is a static library. Each executable gets its own default logger and assert handler.
- Not included: log rotation, asynchronous logging, structured logging and remote sinks.

**Math**

- Matrix, projection and camera helpers come straight from GLM (`glm::ortho`, `glm::translate`, ...). A 2D transform type belongs to a separate library built on top of this one.
- `RectT` accepts any arithmetic type. Integer rectangles can overflow for huge coordinates, as ordinary `int` arithmetic does.
- `Rect` is a bounding box, not a collision system. Circles, sweeps and tile-grid queries belong to the collision library.
- Not included: random numbers, sRGB conversion, easing curves and interpolation helpers beyond `approach`, `remap` and `Color::lerp` (use `glm::mix` and `std::lerp`).
