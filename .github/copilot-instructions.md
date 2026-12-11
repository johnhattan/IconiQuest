# Copilot instructions for IconiQuest

This repository is a deterministic, repo-local C++20 game project. Treat it as a submodule-based project, not a networked dependency build.

## Key architecture
- Dependencies: git submodules in `lib/`, fail clearly if missing.
- Runtime assets: repo-root `assets/` is canonical.
- Core foundation: `src/pch.hpp` (geometry types, numeric aliases, STL headers).
- SDK: SDL3 + Dear ImGui + SDL_mixer + pugixml.
- Scripting: IQBAS is embedded in XML handlers (`onTap`, `onDrag`, `onDrop`, `onDropped`, `onEnter`, `onExit`).

## Build and test
```bash
git submodule update --init --recursive
cmake -S . -B build -G Ninja
cmake --build build --parallel
./build/iconiquest --test
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/iconiquest --test
```

## Code rules
- **Types**: Use `Point<T>`, `Rect<T>`, `Color` from pch.hpp; prefer f32Point/i32Point for explicit intent.
- **Includes**: All .cpp and .hpp files must include `pch.hpp` first (provides all STL headers, type aliases, geometry).
- **Ownership**: RAII, explicit, non-owning refs via `observer_ptr<T>`.
- **Asset paths**: Resolve from repo-root `assets/` first; fallback to legacy locations only as compatibility.
- **No network access**: No build-time fetches, downloads, or remote code in CMake.
- **Formatting**: Use clang-format with `.clang-format` (tabs, Microsoft style, endcase support).

## IQBAS rules (current)
- Use single-quote string delimiters only (`'text'`). Double-quote script delimiters are invalid.
- Use boolean literals (`true`/`false`) as booleans in script logic; properties may still store string values.
- Use `rem ...;` as comments. `//` comments are not supported in IQBAS.
- Named command options must use option blocks: `command args { key=value }`.
  - Inline `key=value` command args are rejected.
- Drop semantics:
  - `onDrag` / `onDrop` execute on the dragged glyph.
  - `onDropped` executes on the target glyph.
  - `dropped` is the dropped-glyph alias in `onDropped`.
- `accept` syntax: `accept <targetGlyph> { resize=<true|false> reposition=<true|false> }`
  - defaults: `resize=false`, `reposition=true`
  - `accept all` is deprecated/rejected.
- Script formatting helpers exist in code: `formatCode(...)` and `unformatCode(...)`.

## When editing
- Centralize shared types in `src/pch.hpp` if used broadly; do not duplicate type defs.
- Make surgical, focused changes; preserve submodule and asset-folder assumptions.
- Validate with `./build/iconiquest --test` before concluding.
