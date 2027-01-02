# IconiQuest AI Agent Instructions

## Project overview
IconiQuest is a native C++20 game project built around SDL3, Dear ImGui, lunasvg, SDL_mixer, SDL_ttf, pugixml, fmt, and tweeny. The repo is intentionally deterministic: dependencies live under `lib/` as git submodules, runtime assets live under repo-root `assets/`, and the build must never fetch code from the network at configure time.

Core layout in `src/`:
- `src/pch.hpp` — precompiled canonical foundation for STL headers, numeric/geometry/color types, `observer_ptr<T>`, RAII C-API smart pointers (`SdlWindowPtr`, `SdlRendererPtr`, `SdlTexturePtr`, `SdlSurfacePtr`, `SdlStringPtr`, `TtfFontPtr`, `MixMixerPtr`, `MixTrackPtr`, `MixAudioPtr`), and shared helpers (`tryParseFloat`, `tryParseInt`, `trim`, `toLower`, `capitalizeFirst`, `equalsIgnoreCase`, `encodeUtf8`, `toSdlRect`, `findFirstExistingFile`, `getPrefDir`, `resolveEasing`).
- `src/iqfwd.hpp` / `src/iqh.hpp` — forward declarations and umbrella engine include.
- `src/Glyph.hpp/.cpp` — `GlyphCache`, `Glyph`, and `GlyphContainer` (base class for `Location` and `Pod`).
- `src/Location.hpp`, `src/Pod.hpp`, `src/World.hpp/.cpp`, `src/Camera.hpp`, `src/Animation.hpp`, `src/Audio.hpp`, `src/FontEngine.hpp`.
- `src/FontAwesomeIcons.hpp/.cpp` — sorted `constexpr` Font Awesome icon lookup table.
- `src/Commands.hpp/.cpp` — tilde-BASIC script interpreter and `CommandRegistry`.
- `src/IqXmlLoader.hpp/.cpp` — `_map.xml` loader and UTF-8 serializer.
- `src/Editor.hpp/.cpp` — Dear ImGui tilde (`~`) runtime editor, inspector panes, and pop-out `EditorWindowState`.
- `src/Tests.hpp/.cpp` — headless engine verification (`--test`) and map bundle validation (`--validate-maps`).
- `src/main.cpp` — SDL3/ImGui lifecycle, event loop, and CLI entry point.

Reference docs (read on demand when editing scripts or maps):
- `docs/tilde-basic.md` — tilde-BASIC syntax, operators, control flow, and registered commands.
- `docs/map-xml.md` — `_map.xml` hierarchy, attributes, coordinate spaces, and pods.

## Build and validation
CMake presets are defined in `CMakePresets.json` (`debug`, `asan`, `release`):

```bash
# initialize repo-local dependencies
git submodule update --init --recursive

# configure and build (Debug, Ninja, precompiled pch.hpp, -Wall -Wextra)
cmake --preset debug
cmake --build --preset debug --parallel

# headless verification and map validation
./build/iconiquest --test
./build/iconiquest --validate-maps

# AddressSanitizer + UBSan build and verification
cmake --preset asan
cmake --build --preset asan --parallel
./build-asan/iconiquest --test

# minimal Linux environment
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/iconiquest --test
```

Rules:
- Keep dependency management repo-local. Do not add build-time fetches or remote downloads in CMake.
- Prefer `lib/` submodule checkout; if a dependency is missing, fail with a clear message rather than silently downloading code.
- Treat `assets/` (`assets/mansion`, `assets/dino`, `assets/_default`) as the canonical runtime folder.

## Architecture conventions

### Shared foundation (`src/pch.hpp`)
- **All `.cpp` and `.hpp` files must `#include "pch.hpp"` as the first include.**
- **STL headers**: Consolidated in `pch.hpp` (`algorithm`, `array`, `charconv`, `chrono`, `cmath`, `cstdint`, `filesystem`, `float.h`, `fstream`, `iostream`, `limits.h`, `memory`, `set`, `sstream`, `string`, `string_view`, `unordered_map`, `unordered_set`, `utility`, `vector`). Do not repeat them locally.
- **Numeric types**: `u8/u16/u32/u64`, `i8/i16/i32/i64`, `f32/f64`, `usize`, `uindex` with min/max constants.
- **Geometry & color types**:
  - `Point<T>` (`f32Point`, `i32Point`, etc.) — value type with arithmetic operators and `distanceTo()` / `distance()`.
  - `Size<T>` (`f32Size`, `i32Size`, etc.) — value type with `width`, `height`, `area()`.
  - `Rectangle<T>` (`f32Rectangle`, `i32Rectangle`, etc.) — `x/y/w/h`, `left()`, `top()`, `right()`, `bottom()`, `center()`, `contains()`, `normalized()`, `unionWith()`, `intersection()`, `expanded()`, `scaled()`, `fromMinMax()`.
  - `Color` — 8-bit RGBA with `fromHex()`, `toHex()`, `toFloatRgba()`, `fromFloatRgba()`, plus CSS `Colors::*` constants.
- **Utility macros**:
  - `endcase` — used in `switch` statements instead of `break`.
  - `nullfn` — alias for `delete` to mark unavailable class functions.
- **Shared helpers**: Reuse `tryParseFloat`, `tryParseInt`, `trim`, `toLower`, `capitalizeFirst`, `equalsIgnoreCase`, `encodeUtf8`, `toSdlRect`, `findFirstExistingFile`, `getPrefDir`, `resolveEasing`, and `fmt::to_string` instead of reimplementing them locally.
- Prefer not to duplicate types or general utilities across files; move broadly useful helpers into `src/pch.hpp`.

**Include order** (enforced):
1. `#include "pch.hpp"` — always first
2. Third-party headers — only if not already in `pch.hpp`
3. Project headers (`#include "iqh.hpp"`, `#include "Glyph.hpp"`, etc.) — last

### Ownership, pointers, and move semantics
- **RAII for all owning handles**: Never call `SDL_Destroy*`, `TTF_CloseFont`, `MIX_Destroy*`, `SDL_free`, `new`, or `delete` directly in engine code. Use `std::unique_ptr` and the RAII deleters in `pch.hpp` (`SdlWindowPtr`, `SdlRendererPtr`, `SdlTexturePtr`, `SdlSurfacePtr`, `SdlStringPtr`, `TtfFontPtr`, `MixMixerPtr`, `MixTrackPtr`, `MixAudioPtr`).
- **`observer_ptr<T>`**: Non-owning reference into externally owned objects (`World`, `Location`, `Pod`, `Glyph`, `SDL_Renderer`, `SDL_Texture`, etc.). Never delete through `observer_ptr<T>`.
- **Non-copyable / non-movable owners**: Singletons (`Audio`, `FontEngine`, `GlyphCache`, `AnimationManager`, `CommandRegistry`) and parent-referenced owners (`World`, `GlyphContainer`, `Glyph`) explicitly delete copy and move (`= nullfn`) so back-pointers (`pWorld`, `pLocation`, `pParent`) can never dangle. Move heap-allocated `Glyph`/`Location`/`Pod` objects via `std::unique_ptr`.
- **Hierarchy**:
  - `World` owns `locations` (`std::vector<std::unique_ptr<Location>>`), `pods` (`std::vector<std::unique_ptr<Pod>>`), `camera`, `props`, and runtime interaction state.
  - `GlyphContainer` (base of `Location` and `Pod`) owns root `Glyph`s (`std::vector<std::unique_ptr<Glyph>>`), `props`, `getAllGlyphs()` (pre-order), `findGlyph()`, `addGlyph()`, `removeGlyph()`, `takeGlyph()`, `reparentGlyph()`, and `containsGlyph()`. **Always use "Location" terminology; never introduce "Room" or "RoomNode" names.**
  - `Glyph` owns recursive `children` (`std::vector<std::unique_ptr<Glyph>>`), `pParent`, `pLocation`, and `props`.
    - `getPos()` / `setPos()` are local to `pParent` (or `pLocation->getOrigin()` when root).
    - `getWorldPos()` / `setWorldPos()` walk the parent chain.
    - `getBounds()` is center-anchored around `getWorldPos()`.

### Rendering, audio, and editor UI
- SDL3 is the rendering and windowing layer; SDL_mixer (`Audio::instance()`) handles SFX and themes; SDL_ttf (`FontEngine::instance()`) handles note/overlay text; lunasvg + `GlyphCache::instance()` render SVG/PNG/FontAwesome glyphs.
- Tweeny easing names must be valid `tweeny::easing::byName(...)` identifiers (e.g. `"cubicOut"`, `"linear"`, `"backOut"`). Always load easings through `resolveEasing(...)` so invalid names fall back safely instead of throwing. Keep a blank line between `<tweeny/tweeny.h>` and `<tweeny/detail/easing/by-name.h>` in `pch.hpp`.
- Dear ImGui (`lib/imgui`, compiled as its own `imgui` static library) powers the tilde (`~`) editor in `src/Editor.hpp/.cpp`:
  - `ImGui_ImplSDLRenderer3` does not implement `RendererHasViewports`, so the optional pop-out editor uses `EditorWindowState` (move-only RAII wrapper around a dedicated `SDL_Window`, `SDL_Renderer`, and `ImGuiContext`).
  - Mouse events passed to ImGui must be converted via `SDL_ConvertEventToRenderCoordinates`, and each context tracks its own DPI scale.
  - Closing the editor clears `EditorState` selection and `worldOverview`, returning immediately to playable mode.

### Coding style
- **C++20**: Use `constexpr`, `enum class` / `enum struct`, RAII, `std::string_view`, `std::from_chars`, and `const` correctness.
- **Naming conventions**:
  - `PascalCase` for types, structs, and classes.
  - `camelCase` for local variables, function parameters, and methods (`r` prefix for const/non-const references, `p` prefix for pointers where consistent).
  - Leading `_` prefix for private member variables (`_pRenderer`, `_org`, `_textures`).
  - Use `= nullfn` instead of `= delete`.
- **Control flow**:
  - **Single return**: Functions must have a single `return` statement at the end (e.g., `return retVal;`); avoid early returns.
  - **No `break` or `continue`**: `break` is only allowed inside `switch` statements via `endcase`; use loop-condition flags or `if` blocks instead.
- **Formatting**: Match `.clang-format` (4-space tabs, Microsoft brace wrapping, `endcase` support, no column limit).
- **Comments**: Only comment code that needs clarification; avoid obvious comments.

## Guardrails for AI-generated changes
- Never introduce automatic downloads, remote fetches, or internet access during build configuration.
- Do not move canonical assets into `build/` or a generated output folder.
- Keep edits surgical with clear ownership boundaries; avoid broad rewrites unless requested.
- Validate changes with `cmake --build --preset debug --parallel && ./build/iconiquest --test` (and the `asan` preset when touching ownership, lifetimes, or containers).
