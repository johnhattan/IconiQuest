# IconiQuest (C++20 / SDL3 / Dear ImGui)

A native C++20 implementation of the **IconiQuest** "Textless Text Adventure" engine and integrated XML world/hierarchy editor featuring:
- **SDL3** Hardware-Accelerated Renderer & high-DPI coordinate handling
- **Direct SVG Vector Glyph Rendering** via `SDL3_image`
- **Hierarchical IconiQuest XML (`_map.xml`) Format** via `pugixml` (`World` → `Location` → nested `Actor`s with relative coordinates)
- **Integrated In-Engine Hierarchy Editor** powered by **Dear ImGui** (toggled with `~` / tilde)
- **Optional Pop-Out Editor Window** (independent `SDL_Window` + `ImGuiContext`)
- **World Overview Mode** for laying out and resizing `Location`s across the whole world
- **Audio Engine** powered by `SDL3_mixer` (SFX and looping music themes)
- **Sliding UI Drawer ("Pod") System** for inventory and settings
- **Property Dictionary** with original vs. runtime delta tracking and instant revert

---

## Quick Start

### Build
```bash
git submodule update --init --recursive
cmake -S . -B build -G Ninja
cmake --build build --parallel
```

Dependencies live under `lib/` as git submodules:
- `lib/imgui` (docking branch `1.93.1 WIP`)
- `lib/SDL3`
- `lib/SDL_image`
- `lib/SDL_mixer`
- `lib/SDL_ttf`
- `lib/SDL3_gfx`
- `lib/pugixml`
- `lib/tweeny`

### Run
```bash
# Default sandbox map (assets/_default/_map.xml)
./build/iconiquest

# Mansion test map (assets/mansion/_map.xml)
./build/iconiquest --mansion

# Start with the tilde editor open
./build/iconiquest --debug

# Headless verification test
./build/iconiquest --test
```

---

## Controls

### Gameplay Mode (`~` Editor Closed)
- **Left Click**: Tap / interact with hotspots, doors, drawers, and props.
- **Double Click**: Special interactions.
- **Click & Drag**: Pick up draggable items and drop them onto puzzle targets or into the inventory drawer.
- **Top-Right Bag Icon**: Open / close the sliding Inventory drawer.

### In-Engine Editor (`~` / Tilde Key)
- **Toggle**: Press **`~`** (grave/tilde) at any time to open/close the Editor, or click **`X`** on the editor window to return immediately to gameplay mode.
- **Pop Out / Dock**: Click **Pop Out Window** to move the editor into its own OS window (ideal for second monitors), or **Dock In Game** to bring it back.
- **World Overview**: Click **World Overview** near `Current Location:` to zoom out to all `Location`s:
  - **Single-click** a `Location` to make it current and select it; **drag** to move it, or drag its **4 corner handles** to resize it (hold **Shift** for square resizing).
  - **Double-click** a `Location` (or click **Back to Location**) to zoom into it.
- **World Hierarchy Tree**:
  - `World` contains `World Properties` (editable inline), `+ Add Location`, and `Location` nodes.
  - Expanding a `Location` shows `+ Add Actor` and its recursive `Actor` tree.
  - **Drag and drop** actors onto other actors to nest them, or onto a `Location` node to unparent or move them between locations.
- **Scene Manipulation**:
  - Click any actor in the scene to select it, **drag** to move it, or drag its **4 corner handles** to resize it (hold **Shift** for square resizing).
  - Moving or animating a parent `Actor` moves all nested children with it (child `x`/`y` are stored relative to their parent).
- **Selected Actor Inspector**:
  - Edit `Parent`, `Move to Location`, `Local Pos (x, y)`, `Size (w, h)`, and add/edit/remove any key in `Selected Properties`.
  - Note: `IqXmlLoader::saveWorld()` is not yet implemented for writing edits back to `_map.xml`.
