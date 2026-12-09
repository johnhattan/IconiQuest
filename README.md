# IconiQuest (C++20 / SDL3 / Dear ImGui)

A native C++20 implementation of the **IconiQuest** "Textless Text Adventure" engine and integrated XML world/hierarchy editor featuring:
- **SDL3** Hardware-Accelerated Renderer & high-DPI coordinate handling
- **Direct SVG Vector Glyph Rendering** via `SDL3_image`
- **Hierarchical IconiQuest XML (`_map.xml`) Format** via `pugixml` (`World` → `Location` → nested `Glyph`s with relative coordinates)
- **Integrated In-Engine Hierarchy Editor** powered by **Dear ImGui** (toggled with `~` / tilde)
- **Optional Pop-Out Editor Window** (independent `SDL_Window` + `ImGuiContext`)
- **World Overview Mode** for laying out and resizing `Location`s across the whole world
- **Audio Engine** powered by `SDL3_mixer` (SFX and looping music themes)
- **Sliding UI Drawer ("Pod") System** driven by XML-defined `<pod>` nodes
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
- **Save / Copy**: **Save** writes a numbered XML snapshot and **Copy** places the current world XML text on the system clipboard.
- **Play/Edit Toggle**: Use **Mode: Edit / Mode: Play** near `Current Location:`. `Edit` enables glyph/location selection, dragging, and resizing in the scene; `Play` keeps the editor open while gameplay clicks work normally.
- **Edit Focus Locking**: In Edit mode, first click determines focus:
  - if a pod is already expanded when entering Edit mode, focus auto-locks to that pod and the world is dimmed
  - click world content → pods dim and are non-interactive
  - click a pod slot/glyph → world and other pods dim and are non-interactive
  - switch to Play mode (then back to Edit) to clear the lock
- **World Overview**: Click **World Overview** near `Current Location:` to zoom out to all `Location`s:
  - **Single-click** a `Location` to make it current and select it; **drag** to move it, or drag its **4 corner handles** to resize it (hold **Shift** for square resizing).
  - **Double-click** a `Location` (or click **Back to Location**) to zoom into it.
- **World Hierarchy Tree**:
  - `World` contains `World Properties` (editable inline), `+ Add Location`, and `Location` nodes.
  - Expanding a `Location` shows `+ Add Glyph` and its recursive `Glyph` tree.
  - Expanding a `Pod` shows `+ Add Glyph` and pod glyph entries with editable `x`, `y`, `w`, `h`, and custom properties.
  - **Drag and drop** glyphs onto other glyphs to nest them, or onto a `Location` node to unparent or move them between locations.
  - You can drag glyphs from `Location` trees into `Pod` slot nodes, and drag accepted pod glyphs back into `Location` nodes.
- **Scene Manipulation**:
  - Click any glyph in the scene to select it, **drag** to move it, or drag its **4 corner handles** to resize it (hold **Shift** for square resizing).
  - If a pod is expanded while in Edit mode, glyphs shown in pod slots can also be selected, moved, and resized with the same yellow selection box/handles.
  - Moving or animating a parent `Glyph` moves all nested children with it (child `x`/`y` are stored relative to their parent).
- **Selected Glyph Inspector**:
  - Edit `Parent`, `Move to Location`, `Local Pos (x, y)`, `Size (w, h)`, and add/edit/remove any key in `Selected Properties`.
  - Note: `IqXmlLoader::saveWorld()` is not yet implemented for writing edits back to `_map.xml`.

---

## Glyph Command Reference (`onTap`)

`onTap` command strings support:
- Multiple commands separated by `;`
- Positional args followed by optional `key=value` parameters

Examples:
```xml
onTap="relocate part2 time=1 ease=backOut sound=sfxDoorOpen"
onTap="moverelative -100 50 ease=backOut sound=sfxKey reversible=true; reveal key-skeleton reversible=false"
```

Commands:
- `relocate <locationId>` (alias: `go`)
  - Params: `time=<seconds>`, `ease=<easingName>`, `sound=<sfxId>`
- `load <gameName>`
  - Queues a world/game switch (for example `load mansion`)
- `reveal <glyphName...>` (alias: `reveal_sync`)
  - Params: `reversible=<true|false>`, `ifVisible=<glyphIdOrName>`, `sound=<sfxId>`
  - Accepts one or more glyph names
- `toggle`
  - Toggles the glyph’s `toggled` property
- `moverelative <deltaX> <deltaY>`
  - Params: `time=<seconds>`, `ease=<easingName>`, `sound=<sfxId>`, `reversible=<true|false>`

`onDrop` compatibility note:
- `onDrop` is currently parsed for these patterns:
  - `place <itemName> on <targetName>` (or `place <itemName> and <targetName>`) → sets `toggleTrigger=<itemName>` and `toggleTriggerKeep=true`
  - `toggle` → sets `toggle=true`
  - `load <gameName>` → sets `loadWorld=<gameName>`
- When an `onDrop`/accept trigger keeps the dropped glyph, the dropped glyph is reparented under the accepting glyph.
- Pod slot `onDrop="accept ..."` is honored when dropping into inventory slots/icons; accepted glyphs are tracked under the accepting slot in the tilde pod hierarchy.

Planned direction:
- Additional handler hooks such as `onEnter`, `onExit`, `onDrag`, and expanded `onDrop` behavior are expected.
- A generic command style (for example `play sfxDoorClose`) is planned to make audio triggering more flexible than fixed location attributes.

Pod handler notes:
- Pods can define `onPodOpen` and `onPodClose` attributes with normal command strings.
- Pod UI is now map-driven: if a pod is not defined in XML, it is not shown and does not receive input.
- While a pod is open, taps inside pod content are consumed by pod glyphs/slots and do not propagate to world glyphs behind it.
- Set `dragtarget="true"` on a pod that must remain open while a world glyph is being dragged toward it. A successful drop keeps the pod open; a failed drop retracts it.
