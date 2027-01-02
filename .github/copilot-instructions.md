# Copilot Instructions for IconiQuest

Canonical repository instructions live in [AGENTS.md](../AGENTS.md). Keep all conventions, build rules, and style rules aligned with `AGENTS.md`.

## Quick Reference
- **Build & test**: `cmake --preset debug && cmake --build --preset debug --parallel && ./build/iconiquest --test`
- **Sanitizer check**: `cmake --preset asan && cmake --build --preset asan --parallel && ./build-asan/iconiquest --test`
- **Map validation**: `./build/iconiquest --validate-maps`
- **Include order**: `#include "pch.hpp"` first in every `.hpp`/`.cpp`.
- **Ownership**: Use RAII smart pointers from `pch.hpp` (`SdlWindowPtr`, `SdlTexturePtr`, `MixTrackPtr`, etc.) and `observer_ptr<T>` for non-owning references. Never call raw `SDL_Destroy*`, `TTF_CloseFont`, `MIX_Destroy*`, `SDL_free`, `new`, or `delete`.
- **Control flow**: Single `return` per function; no `break`/`continue` (use `endcase` in `switch`).
- **Docs**: See `docs/tilde-basic.md` for script syntax and `docs/map-xml.md` for `_map.xml` format.
