# AGENTS.md — Agent Developer Guide for `cw-cf-0x07` (Canvas Clockface)

This document defines the architecture, design rules, constraints, and improvement guidelines for AI agents working on **`cw-cf-0x07` (Canvas)**.

---

## 1. Concept & Purpose

Unlike theme-specific C++ clockfaces (`cw-cf-0x01` through `cw-cf-0x06`), **`cw-cf-0x07` ("Canvas") is a generic, domain-agnostic runtime JSON theme interpreter** for Clockwise's 64×64 RGB LED matrix (HUB75/HUB75E).

- **Documentation**: [Canvas Clockface Wiki](https://github.com/jnthas/clockwise/wiki/Canvas-Clockface)
- **Theme Repository**: [Clock-Club](https://github.com/jnthas/clock-club)
- **Core Idea**: Instead of writing and flashing C++ firmware for every visual design, users point Canvas at a remote or local JSON descriptor (`canvasServer` + `canvasFile` in Clockwise Settings). Canvas downloads the JSON at startup and renders primitives, text, `ezTime` date/time strings, and base64-encoded PNG sprites on the 64×64 display.

---

## 2. Repository & File Layout

`cw-cf-0x07` lives in its own repository (`https://github.com/jnthas/cw-cf-0x07.git`) and is mounted as a git submodule inside the main Clockwise repository at `firmware/clockfaces/cw-cf-0x07`.

```text
cw-cf-0x07/
├── Clockface.h / Clockface.cpp       # IClockface implementation & JSON interpreter
├── CustomSprite.h / CustomSprite.cpp # Sprite state, frame loop, linear movement
├── PNGRender.h                       # Base64 decode (mbedtls) + PNGdec RGB565 rendering
├── fonts/                            # Embedded Adafruit_GFX bitmap fonts
│   ├── atari.h                       # "square"
│   ├── hour8pt7b.h                   # "big"
│   └── minute7pt7b.h                 # "medium"
├── CMakeLists.txt                    # ESP-IDF component registration
└── README.md                         # Overview & wiki pointer
```

### Host & Library Dependencies
Canvas integrates with Clockwise through `cw-commons` and `cw-gfx-engine`:
- **`IClockface`**: Implements `setup(CWDateTime*)` and `update()`.
- **`Locator`**: Accesses `Adafruit_GFX*` via `Locator::getDisplay()`.
- **`ClockwiseParams`**: Reads persisted `canvasServer` and `canvasFile`.
- **`ClockwiseHttpClient`**: Performs HTTPS GET requests (`WiFiClientSecure`).
- **`StatusController`**: Displays splash/status messages (`Downloading`, errors).
- **`ArduinoJson`**: Parses the theme descriptor into `static DynamicJsonDocument doc(32768);`.
- **`PNGdec` + `mbedtls/base64`**: Decodes base64 PNGs into a static `1024`-byte buffer (`IMAGE_BUFFER_SIZE`).

---

## 3. Current JSON Schema Contract

Any change to `cw-cf-0x07` **must preserve backward compatibility** with existing Clock-Club themes:

- **Root fields**: `name`, `version`, `author`, `bgColor` (decimal RGB565), `delay` (ms).
- **`setup` array** (drawn once at startup; `datetime` refreshed every 1000 ms):
  - `datetime`: `content` (`ezTime` format), `font` (`picopixel`, `square`, `big`, `medium`, or default GLCD), `fgColor`, `bgColor`, `x`, `y`.
  - `text`: static `content`, `font`, `fgColor`, `bgColor`, `x`, `y`.
  - `line`: `color`, `x`, `y`, `x1`, `y1`.
  - `rect` / `fillrect`: `color`, `x`, `y`, `width`, `height`.
  - `image`: `x`, `y`, `image` (base64 PNG).
- **`sprites` + `loop` arrays** (animated layer):
  - `sprites`: 2D array of `{ "image": "<base64 PNG>" }` frames.
  - `loop`: `type: "sprite"`, `sprite` (index), `x`, `y`, plus optional `loopDelay`, `frameDelay`, `moveStartTime`, `moveDuration`, `moveTargetX`, `moveTargetY`, `shouldReturnToOrigin`.

---

## 4. Mandatory Architectural Rules

These rules define the boundaries of `cw-cf-0x07` and must be respected by every contribution:

### 4.1 Keep `cw-cf-0x07` Generic and Domain-Agnostic
- **Canvas is a pure presenter/renderer, never a domain client.**
- **Do NOT hardcode external service integrations** (e.g., Open-Meteo, `ip-api.com`, specific REST APIs) inside `cw-cf-0x07`.
- **Do NOT hardcode domain-specific visual assets** (e.g., built-in weather icon bitmaps in C++ header files). Locking visuals into C++ prevents theme authors from choosing their own icon style, size, or palette, and bloats Canvas with non-generic code.
- **Do NOT hardcode domain assumptions** (e.g., `°C`-only formatting, WMO weather code tables, or fixed polling endpoints).
- **Data acquisition belongs in Clockwise (`cw-commons`)**: Hardware sensors (e.g., temperature) or external data providers should be read by Clockwise itself and **injected generically** into clockfaces—so *any* clockface can consume them and `cw-cf-0x07` gains no external dependencies.

### 4.2 Preserve Clockface Isolation (`IClockface`)
- Clockwise supports multiple decoupled clockfaces (`cw-cf-0x01` through `cw-cf-0x07`) injected via symlink into `firmware/lib/`.
- **Never couple `clockwise/firmware/src/main.cpp` or `cw-commons` to concrete `cw-cf-0x07` methods.**
- If a new host-to-clockface lifecycle capability is needed (such as live theme `reload()` without rebooting), define it cleanly as an optional `virtual` method with a default no-op in `IClockface` (`cw-commons`) so `cw-cf-0x01`–`0x06` continue to compile untouched.
- Avoid adding single-clockface API routes or unrelated domain settings to `CWWebServer.h` / `ClockwiseParams`.

### 4.3 Know When Something Should Not Be in Canvas
- Per the Canvas Wiki, complex stateful experiences with heavy custom logic or large bitmaps belong in a dedicated C++ clockface (`cw-cf-0x00` template) rather than overloading the generic JSON interpreter.

---

## 5. Best Approach for Improving `cw-cf-0x07`

When adding features or fixing bugs in Canvas, prefer **composable, data-driven primitives** over specialized element types:

1. **Generic Variable / Placeholder Binding (instead of domain types):**
   - Extend `"text"` (or shared text rendering) with generic `{variable}` substitution fed by a host-provided key/value context (e.g., sensor readings or system state injected by Clockwise), rather than creating one-off `"temperature"` or `"weather"` element types.
2. **State-Mapped Visuals (instead of hardcoded icons):**
   - To support dynamic icons (weather conditions, day/night indicators, alerts, etc.) in *any* visual style, support a generic **state-driven image/sprite element** in JSON that maps a variable's value (or fallback) to a theme-defined base64 PNG or sprite index. Theme authors retain full creative control over style and dimensions.
3. **Composable Lifecycle & Safe Reloads:**
   - If supporting live reload or conditional theme switching, never discard the active theme (`sprites`, `doc`, display state) until the replacement JSON has been successfully downloaded and parsed—so a transient Wi-Fi or server failure never leaves the clockface stranded on an error splash screen.
4. **JSON Schema & Robustness Fixes:**
   - Guard missing/null JSON fields safely (e.g., `value["font"] | ""` before `strcmp`, since `as<const char*>()` can return `nullptr`).
   - Validate JSON structure before clearing the display and initializing sprites.

---

## 6. ESP32 & Graphics Implementation Pitfalls

Keep these verified codebase details in mind when editing C++ in `cw-cf-0x07`:

1. **`Adafruit_GFX::getTextBounds()` Coordinate Convention:**
   - `getTextBounds(str, x, y, &x1, &y1, &w, &h)` returns `x1` and `y1` **already offset by `(x, y)`**.
   - Either pass `(0, 0)` and draw/clear at `(posX + x1, posY + y1)` (matching existing `renderText()`), **or** pass `(posX, posY)` and use `(x1, y1)` directly. **Never add `posX`/`posY` twice.**
   - When clearing previously rendered dynamic text, save and clear `(lastX, lastY, lastW, lastH)` from `getTextBounds`, not just the cursor origin.
2. **12-Hour vs. 24-Hour Time (`CWDateTime`):**
   - `CWDateTime::getHour()` returns `1..12` when `use24hFormat` is `false`. Any time-of-day comparison expecting `0..23` must explicitly query 24-hour format (e.g., `getFormattedTime("H").toInt()`).
3. **ESP32 SRAM & Heap Fragmentation:**
   - `doc` (32 KB), `PNGdec` buffers, `WiFiClientSecure` (mbedTLS), and DMA framebuffers share ~320 KB usable SRAM.
   - Avoid heap allocations and `String` concatenation inside `update()` / `clockfaceLoop()`.
   - Never build HTTP/JSON response bodies by appending `char`-by-`char` into `String` (`body += (char)net.read()`); stream directly into `ArduinoJson` (with filters where possible) or fixed buffers.
   - Avoid opening multiple `WiFiClientSecure` sessions back-to-back or blocking `loop()` with long synchronous network reads (which freeze sprite animations and the 1-second clock update).
4. **Clearing Overwritten Regions:**
   - When redrawing dynamic sprites/PNGs in place, clear the previous bounding box with `bgColor` before decoding transparent PNGs so pixels from prior frames/states do not persist.

---

## 7. Build, Verification & Git Workflow

Because `cw-cf-0x07` is compiled as a library inside the parent `clockwise` repository, run all verification commands from the **parent `clockwise` workspace root**:

### Run Native Unit Tests
```bash
pio test -d firmware/ -e native
```

### Build Firmware with `cw-cf-0x07`
```bash
ln -sf ../clockfaces/cw-cf-0x07 firmware/lib/cw-cf-0x07
pio run -d firmware/ -e esp32dev
rm -f firmware/lib/cw-cf-0x07
```
*(If `pio` is not in `PATH`, use `~/.platformio/penv/bin/pio`.)*

### Testing & VCS Rules
- **Verify every change**: Always build `esp32dev` with `cw-cf-0x07` symlinked and run `pio test -d firmware/ -e native` after code changes.
- **Test pure logic**: Extract pure logic (e.g., JSON value mapping, placeholder formatting, URL parsing) into testable helpers covered by unit tests where feasible.
- **Do not commit or push** without explicit developer approval; leave changes uncommitted for review, and when authorized, work on a dedicated branch targeting `main`.
