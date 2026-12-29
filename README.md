# IconiQuest (C++20 / SDL3 / Dear ImGui)

A native C++20 implementation of the **IconiQuest** "Textless Text Adventure" engine and integrated XML world/hierarchy editor featuring:
- **SDL3** Hardware-Accelerated Renderer & high-DPI coordinate handling
- **Direct SVG Vector Glyph Rendering** via `lunasvg` (and PNG via SDL3's `SDL_LoadPNG`)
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
- `lib/SDL_mixer`
- `lib/SDL_ttf`
- `lib/SDL3_gfx`
- `lib/pugixml`
- `lib/tweeny`
- `lib/fmt`
- `lib/lunasvg`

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
- IQBAS-style mini-script syntax for control flow and assignments
- Multiple commands separated by `;`
- Multi-line mini-scripts with `IF/ELSEIF/ELSE/ENDIF` and `WHILE/ENDWHILE`
- Positional args with optional option blocks for named parameters (`command args { key=value }`)
- Optional command option blocks: `command arg1 arg2 { key=value key2=value2 }`
- Local variables via assignment (`x = -100`) that exist only during the current script run
- `nil` constant for unset-property checks (`if glyphMouse.pos == nil; ...; endif;`)
- Assigning `nil` removes the property/local (`glyphMouse.pos = nil;`)
- Property reads/writes through dotted references (`glyphBottle.visible`, `world.currentLocation`)
- Dispatching commands to other glyphs (`glyphMouse.moveRelative -100 0`)
- Scripts are embedded directly in XML handler attributes (`onTap`, `onDrag`, `onDrop`, `onDropped`, `onEnter`, `onExit`), not separate `.iqbas` files
- Drag semantics: `onDrag` / `onDrop` run on the dragged glyph; `onDropped` runs on the target glyph that receives the drop
- `rem` comments are supported as one-line script statements and ignored by the interpreter
- `//` comments are not supported in IQBAS
- Strict block parsing logs script errors for malformed `IF/ELSEIF/ELSE/ENDIF` and `WHILE/ENDWHILE` blocks

Quick syntax reference:
```txt
rem assignment;
x = 1
glyphMouse.pos = nil

rem conditionals;
if glyphMouse.pos == nil;
    glyphMouse.pos = 1;
elseif glyphMouse.pos == 1;
    glyphMouse.pos = 2;
else;
    glyphMouse.pos = nil;
endif;

rem loop;
while i < 3;
    i = i + 1;
endwhile;

rem command options;
moverelative -100 50 { ease=backOut sound=sfxKey }
rem inline key=value options are not valid;
rem IQBAS string delimiters are single quotes only;
log 'state=armed'
rem this is invalid (double-quote delimiter): log "state=armed";
```

Examples:
```xml
onTap="relocate part2 { time=1 ease=backOut sound=sfxDoorOpen }"
onTap="if key-skeleton.visible == false; moverelative -100 50 { ease=backOut sound=sfxKey }; key-skeleton.visible = true; endif;"
onTap="x = -100; IF glyphBottle.visible != true; glyphBottle.key-checked = true; x = x - 50; ENDIF; glyphMouse.moveRelative x 0"
onTap="if glyphMouse.pos == 1; log one; elseif glyphMouse.pos == 2; log two; else; log other; endif;"
onTap="moverelative -100 50 { ease=backOut sound=sfxKey }"
onTap="i = 0; WHILE i < 3; glyphMouse.moveRelative -20 0 { reversible=false }; i = i + 1; ENDWHILE"
onDrag="play sfxKey"
onDrop="play sfxKey"
onDropped="if dropped.name == glyphWindup; play sfxClock; endif;"
onDropped="accept dropped { resize=true reposition=true };"
```

Commands:
- `relocate <locationId>` (alias: `go`)
  - Params: `time=<seconds>`, `ease=<easingName>`, `sound=<sfxId>`
- `load <gameName>`
  - Queues a world/game switch (for example `load mansion`)
- `toggle`
  - Toggles the glyph’s `toggled` property
- `moverelative <deltaX> <deltaY>`
  - Params: `time=<seconds>`, `ease=<easingName>`, `sound=<sfxId>`, `reversible=<true|false>` (default `false`, so movement accumulates from current position)
- `move <x> <y>`
  - Moves a glyph to an absolute local position
  - Params: `time=<seconds>`, `ease=<easingName>`, `sound=<sfxId>`
- `resize <width> <height>`
  - Resizes a glyph immediately
- `accept <targetGlyph>`
  - Reparents the target glyph under the current target glyph during `onDropped`
  - Options: `resize=<true|false>` (default `false`), `reposition=<true|false>` (default `true`)
  - `accept all` is deprecated and rejected
- `playTheme <themeId> [loopCount]`
  - Starts background theme playback and replaces any currently playing theme
  - `loopCount=-1` loops forever; large counts like `999` effectively play for a very long time
- `log <text...>`
  - Prints script debug text to the console
- `showNote <note...>`
  - Unquoted content is treated as one text note up to `;`
  - Prefix a word with `%` to render that token as a glyph (for example `%glyphDoorNext`)
  - Params: `time=<seconds>` (default `0`, which keeps the note visible until clicked)

Pod slot accept note:
- Pod slots honor `onDropped="accept dropped { ... }"` (fallback: `onDrop`) for inventory acceptance rules and optional resize behavior.

Code formatting utilities:
- `formatCode(script)` converts compact one-line IQBAS into multiline indented script text.
- `unformatCode(script)` removes formatting and returns a single-line IQBAS string while preserving `rem` statements.

Planned direction:
- Additional handler hooks such as `onEnter`, `onExit`, `onDrag`, and expanded `onDrop` behavior are expected.

Pod handler notes:
- Pods can define `onPodOpen` and `onPodClose` attributes with normal command strings.
- Pod UI is now map-driven: if a pod is not defined in XML, it is not shown and does not receive input.
- While a pod is open, taps inside pod content are consumed by pod glyphs/slots and do not propagate to world glyphs behind it.
- Set `dragtarget="true"` on a pod that must remain open while a world glyph is being dragged toward it. A successful drop keeps the pod open; a failed drop retracts it.
