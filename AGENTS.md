# IconiQuest AI Agent Instructions

## Project overview
IconiQuest is a native C++20 game project built around SDL3, Dear ImGui, lunasvg, SDL_mixer, SDL_ttf, and pugixml. The repo is intentionally deterministic: dependencies live under `lib/` as git submodules, runtime assets live under repo-root `assets/`, and the build must not fetch code from the network at configure time.

The game architecture is centered around a minimal shared game layer in `src/`:
- `src/pch.hpp` is the canonical shared foundation for geometry, primitive aliases, and low-level types.
- `src/*.hpp` and `src/*.cpp` implement the world, editor, locations, actors, property system, and IconiQuest XML/asset loading.
- `assets/mansion` and `assets/dino` are the canonical runtime data bundles; legacy `org/.../assets` paths are backup-only compatibility fallbacks and should not be treated as the primary project layout.

## Build and validation
```bash
# initialize repo-local dependencies
git submodule update --init --recursive

# configure and build
cmake -S . -B build -G Ninja
cmake --build build --parallel

# headless verification
./build/iconiquest --test

# if running in a minimal Linux environment
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/iconiquest --test
```

Rules:
- Keep dependency management repo-local. Do not add build-time fetches or remote downloads in CMake.
- Prefer `lib/` submodule checkout; if a dependency is missing, fail with a clear message rather than silently downloading code.
- Treat `assets/` as the canonical runtime folder. New map or image data should be placed there and referenced relative to that directory.

## Architecture conventions

### Shared type foundation
- `src/pch.hpp` is the shared core header. **All .cpp and .hpp files must `#include "pch.hpp"` as the first include.**
- **STL headers**: All standard library includes (algorithm, array, chrono, cmath, cstdint, filesystem, fstream, iostream, limits.h, memory, set, sstream, string, string_view, unordered_map, vector) are consolidated in pch.hpp. Do not repeat them locally.
- **Numeric types**: `u8/u16/u32/u64`, `i8/i16/i32/i64`, `f32/f64`, `usize` with min/max constants.
- **Geometry types**:
  - `Point<T>` — templated 2D point with arithmetic operators and conversions. Aliases: `f32Point` (primary), `i32Point`, `Vec2` (backward compat).
  - `Rect<T>` — templated rectangle with x/y/w/h. Methods: `Left()`, `Top()`, `Right()`, `Bottom()`, `Center()`, `Contains()`, `Normalized()`, `Union()`, `Intersection()`, `FromMinMax()`.
  - `Color` — 8-bit RGBA with hex parsing via `fromHex()`.
- **Utility macros**:
  - `endcase` — used in switch statements instead of break for clarity.
  - `nullfn` — alias for `delete` to mark unavailable class functions.
- **observer_ptr<T>** — non-owning smart pointer for references into externally-owned objects (World, Location, etc.); never delete through this type.
- Prefer not to duplicate type declarations across files. If a type is broadly used, move it into the shared core header instead of local copies.
- `src/Types.hpp` remains a compatibility wrapper for older includes; prefer `#include "pch.hpp"` for new code.

**Include order** (enforced):
1. `#include "pch.hpp"` — always first, provides all STL, type aliases, geometry
2. Third-party headers (`<SDL3/SDL.h>`, `<pugixml.hpp>`, etc.) — only if not in pch.hpp
3. Project headers (`#include "Glyph.hpp"`, etc.) — last

### Ownership and data flow
- `World` owns `locations` (`std::vector<std::unique_ptr<Location>>`), `currentLocation`, `selectedLocation`, `selectedActor`, `worldOverview` state, camera, pods, and inventory state.
- `Location` owns root-level `Glyph`s (`std::vector<std::unique_ptr<Glyph>>`), location bounds/origin, and location-local properties. **Always use "Location" terminology; never introduce "Room" or "RoomNode" names.**
- `Glyph` owns its child `Glyph`s (`children`) in a recursive tree, `pParent` (`observer_ptr<Glyph>`), local `props`, and `bounds`.
  - `Glyph::getPos()` / `setPos()` operate in **local coordinates** relative to `pParent` (or relative to `pLocation->getOrigin()` when `pParent == nullptr`).
  - `Glyph::getWorldPos()` / `setWorldPos()` walk the parent chain to compute or assign world-space coordinates.
  - `Location::getAllActors()` returns a pre-order traversal of all actors in the location (parents before children).
  - `Location::reparentActor()` moves an actor to a new parent (or `nullptr` for location root) while preserving its world position.
- Keep ownership clear and avoid deleting objects from outside their owner; prefer RAII and scoped lifetime management.

### XML & asset loading
- `IqXmlLoader` (`src/IqXmlLoader.hpp/.cpp`) loads `<game><world><location><item|glyph|entity>` hierarchies from `assets/<game>/_map.xml`.
- `IqXmlLoader::saveWorld()` serializes the in-memory `<game><world><location><item|glyph>` hierarchy to UTF-8 XML via `pugixml`.
- Visibility uses `visible="false"` (default `visible="true"`), and `World::props["currentLocation"]` tracks the active/starting location.
- `Location` and `Glyph` have an immutable `id` (initialized from `name` if omitted) and a mutable display `name`; lookups (`findLocation`, `findGlyph`) match `id` or `name`.
- `CommandRegistry` (`src/Commands.hpp/.cpp`) implements the **tilde-BASIC** interpreter and maps string command names (`go`, `relocate`, `load`, `reveal`, `reveal_sync`, `toggle`, and game-specific commands) to C++ handlers. Single-line scripts do not require a trailing semicolon (e.g., `play sfxBeep`).
- Resolve assets from project-root `assets/<game>` before falling back to legacy backup locations, without assuming the working directory is the repo root.

### Rendering, camera, and editor UI
- SDL3 is the renderer and windowing layer; use SDL3 APIs directly for display and audio plumbing.
- Tweeny easing names must be valid `tweeny::easing::byName(...)` identifiers (e.g., `"cubicOut"`, `"linear"`, not `"easeOut"`). Note `<tweeny/tweeny.h>` must be included before `<tweeny/detail/easing/by-name.h>` (keep a blank line between them so `clang-format` doesn't reorder them).
- Dear ImGui (`lib/imgui`, docking branch `1.93.1 WIP`) is used for the tilde (`~`) editor in `src/main.cpp`:
  - `ImGui_ImplSDLRenderer3` does not implement `RendererHasViewports`, so the optional pop-out editor window uses `EditorWindowState` (a dedicated `SDL_Window`, `SDL_Renderer`, and `ImGuiContext`) rather than `ImGuiConfigFlags_ViewportsEnable`.
  - Mouse events passed to ImGui must be converted via `SDL_ConvertEventToRenderCoordinates`, and each context tracks its own DPI scale.
  - Closing the editor (via `~`, `X`, or closing the pop-out window) clears `selectedActor`, `selectedLocation`, and `worldOverview`, returning immediately to playable mode.

### Coding style
- **C++20**: Use `constexpr`, `enum class`, RAII, and `const` correctness.
- **Header/impl consistency**: Keep headers `.hpp` and implementation `.cpp` consistent with existing codebase.
- **Naming conventions**:
  - `PascalCase` for types, structs, and classes.
  - `camelCase` for local variables, function parameters, and member access functions.
  - `m_` prefix for private member variables when consistent with existing file style (prefer modern approach).
  - Use `= nullfn` (defined in `pch.hpp`) instead of `= delete` for explicitly unavailable class functions.
- **Geometry types**: Prefer value semantics for `Point<T>`, `Rect<T>`, and `Color`; avoid ad hoc object graphs.
- Prefer `f32Point` for screen/world coordinates; use `i32Point` when integer semantics are needed (e.g., tile indices).
- **Pointer ownership**: Use `observer_ptr<T>` for non-owning references into objects owned elsewhere (World, Location, etc.); document ownership when introducing new pointers.
- **Control flow**:
  - **Single return**: Functions must have a single `return` statement at the end (e.g., `return retVal;`); avoid early returns.
  - **No `break` or `continue`**: `break` is only allowed inside `switch` statements (via `endcase`); use loop-condition flags or `if` blocks instead of `break`/`continue`.
- **Code formatting**: Use clang-format with `.clang-format` config (tabs, Microsoft style, `endcase` support).
  - Brace wrapping: After function, class, struct, namespace, union, enum; before catch/else.
  - Indentation: 4-space tabs; no column limit.
- **Function/method style**:
  - Return type on same line as function name.
  - Opening brace on same line for constructors, on next line for function bodies.
  - Prefer explicit copy/move semantics; default when appropriate via `= default`.
- **Comments**: Only comment code that needs clarification; avoid obvious comments.
- **Preserve repo-local conventions**: Never introduce automatic downloads, remote fetches, or network access during build.

**Example (C++20 struct with value semantics)**:
```cpp
struct Glyph
{
	Point<f32> position;
	observer_ptr<Location> location;

	Glyph() = default;
	Glyph(const Point<f32>& pos, Location* loc) : position(pos), location(loc) {}

	auto operator<=>(const Glyph&) const = default;
};
```

## Typical workflows
- Add new engine helpers to the shared `src` layer when they are useful across the project.
- Keep game-specific logic in the relevant world/location/editor files rather than burying it into platform code.
- If changes affect map loading or editor behavior, validate with the headless test and confirm asset resolution still works from the repo root.

## Guardrails for AI-generated changes
- Never introduce automatic downloads, remote fetches, or internet access during build configuration.
- Do not move canonical assets into `build/` or a generated output folder as the primary solution.
- Keep the project portable across clones by relying on checked-out submodules and repo-local `assets/` directories.
- Prefer surgical edits with clear ownership boundaries; avoid broad rewrites unless the architecture specifically requires it.
