# IconiQuest (C++20 / SDL3 / Dear ImGui)

A native C++20 implementation of the **IconiQuest** "Textless Text Adventure" engine and integrated XML world/hierarchy editor featuring:
- **SDL3** hardware-accelerated renderer with high-DPI logical/physical viewport scaling
- **Vector SVG & Icon Rendering** via **`lunasvg`** (resolution-bucketed SVG rasterization with hex color tinting), **`SDL3_image`** (PNG fallback), **`SDL3_ttf`** (UI text and **Font Awesome 5** icon fallback), and **`SDL3_gfx`** (rounded UI primitives for pods and note bubbles)
- **Hierarchical IconiQuest XML (`_map.xml`) Format** via `pugixml` (`World` → `Location` → nested `Glyph` trees with relative coordinates, plus `<pod>` UI drawers), with both loading and XML serialization (`IqXmlLoader`)
- **Embedded Tilde-BASIC Scripting Engine** (`CommandRegistry`) supporting control flow, local variables, property access, random numbers, and cross-glyph command dispatch
- **Tweeny-Powered Animations** for camera transitions, glyph movement, and sliding UI pods
- **Integrated In-Engine Hierarchy Editor** powered by **Dear ImGui** (toggled with `~` / tilde), featuring a resizable hierarchy/properties split view, multiline BASIC code editor popup, and an optional **Pop-Out OS Window** with persisted layout preferences
- **World Overview Mode** for laying out and resizing `Location`s across the entire world
- **Audio Engine** powered by `SDL3_mixer` (sound effects and looping music themes)
- **Sliding UI Drawer ("Pod") System** (`Pod` inherits from `Location`, driven by XML `<pod>` nodes)
- **Property Dictionary** with original vs. runtime delta tracking and instant revert

---

## Project Layout

```text
IconiQuest/
├── src/               # C++20 engine, tilde-BASIC interpreter, XML loader, and ImGui editor
├── assets/
│   ├── _default/      # Default launcher map (_map.xml), shared pod/UI SVGs, default audio, and fonts
│   ├── mansion/       # Mansion Mystery adventure (_map.xml, SVGs, OGG audio)
│   └── dino/          # Dino adventure (_map.xml, SVGs, OGG audio)
├── lib/               # Repo-local third-party dependencies (git submodules)
└── ~scratch/          # Archived prototypes, legacy TmxLoader, and reference asset packs
```

**Asset resolution order:**
- **Glyphs**: active game `assets/<game>/images/` (`.svg`, `.png`) → shared `assets/_default/images/` → built-in **Font Awesome** icon table (`src/FontAwesomeIcons.hpp`, rendered via `FontAwesome-Regular.otf`).
- **Audio**: active game `assets/<game>/sounds/` (`.ogg`, `.mp3`, `.wav`, `.flac`, `.mod`) → shared `assets/_default/sounds/`.

---

## Quick Start

### Prerequisites
- CMake 3.25+
- A C++20 compiler
- Ninja (or another CMake generator)

### Build
The build is intentionally repo-local and deterministic—CMake expects all dependencies to be checked out under `lib/` and does not download packages at configure time.

```bash
git submodule update --init --recursive
cmake -S . -B build -G Ninja
cmake --build build --parallel
```

Submodules under `lib/`:
- `lib/SDL3` (`release-3.4.x`)
- `lib/SDL_image` (`release-3.4.x`)
- `lib/SDL_mixer` (`release-3.2.x`)
- `lib/SDL_ttf`
- `lib/SDL3_gfx`
- `lib/imgui` (`docking` branch)
- `lib/pugixml`
- `lib/tweeny`
- `lib/fmt`
- `lib/lunasvg`

### Run
```bash
# Default launcher map (assets/_default/_map.xml — buttons to load Mansion or Dino)
./build/iconiquest

# Mansion Mystery map (assets/mansion/_map.xml)
./build/iconiquest --mansion

# Dino map (assets/dino/_map.xml)
./build/iconiquest --dino

# Start with the tilde (~) editor open (can be combined with --mansion or --dino)
./build/iconiquest --debug

# Headless verification test (loads Mansion and verifies scripting, reveals, and animations)
./build/iconiquest --test

# Headless Linux environment (no display/audio device)
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/iconiquest --test
```

---

## Controls

### Gameplay Mode (`~` Editor Closed, or Editor in `Mode: Play`)
- **Left Click / Tap**: Interact with hotspots, doors, drawers, and props (`onTap`). Clicking anywhere while a note bubble is open dismisses it.
- **Double Click**: Tracked within 350 ms (`numTaps = 2`) and passed to `onTap`.
- **Click & Drag**: Drag `draggable="true"` glyphs (past a 10 px threshold) to trigger `onDrag` and drop them onto target glyphs or pod corner handles. Unhandled drops snap back to the glyph's original position and retract any open pods.
- **Corner Pods**: Click a pod's corner handle icon to slide it open or closed (for example, the bottom-left Inventory pod and top-right Settings pod in `mansion`). Clicking outside an expanded pod retracts it.
- **Touch Input**: Basic single-finger tap/selection events (`SDL_EVENT_FINGER_DOWN` / `SDL_EVENT_FINGER_UP`) are supported alongside mouse input.

### In-Engine Editor (`~` / Tilde Key)
- **Toggle**: Press **`~`** (grave/tilde) at any time to open or close the Editor. Closing it via `~`, `X`, or closing the pop-out window clears selection and `World Overview` and returns immediately to gameplay mode.
- **Pop Out / Dock**: Click **Pop Out Window** to move the editor into its own OS window (`SDL_Window` + `SDL_Renderer` + `ImGuiContext`), or **Dock In Game** to bring it back. Window position, size, splitter width, and pop-out state are saved automatically to `editor_prefs.cfg` in the user preferences folder (`SDL_GetPrefPath("IconiQuest", "IconiQuest")`).
- **Save / Copy**:
  - **Save** serializes the current world via `IqXmlLoader::saveWorld()` to numbered XML snapshots (`save000.xml`, `save001.xml`, ...) in the user preferences directory (it does not overwrite `assets/<game>/_map.xml` in place).
  - **Copy** serializes the current world XML via `IqXmlLoader::saveWorldToString()` and places it on the system clipboard.
- **Play / Edit Toggle**: Use **Mode: Edit / Mode: Play** next to `Current Location:`. `Edit` enables selection, dragging, and resizing in the scene; `Play` keeps the editor window open while letting gameplay input work normally.
- **Edit Focus Locking**: In Edit mode, focus locks to either the world or a pod so overlapping elements don't fight for clicks:
  - If a pod is already expanded when entering Edit mode, focus auto-locks to that pod and dims the world.
  - Clicking world content dims pods and makes them non-interactive; clicking a pod dims the world and other pods.
  - Toggle to Play mode (and back to Edit) to clear the lock.
- **World Overview**: Click **World Overview** (available in `Mode: Edit`) to zoom out to all `Location`s:
  - **Single-click** a `Location` to select it; **drag** to reposition it, or drag its **4 corner handles** to resize it (hold **Shift** for square resizing).
  - **Double-click** a `Location` (or click **Back to Location**) to zoom back in.
- **Hierarchy Tree (`World` & `Pods`)**:
  - **World**: Click `World Properties` to inspect/edit world-level attributes, add new locations with `+ Add Location`, and expand `Location` nodes to add glyphs (`+ Add Glyph`, nested under the currently selected glyph if one is selected in that location, or at the location root).
  - **Drag & Drop Reparenting**: Drag glyphs onto other glyphs in the tree to nest them, or onto a `Location` node to unparent or move them between locations. Accepted child glyphs inside pod slots can also be dragged back onto a `Location` node.
  - **Pods**: Lists map-defined `<pod>` entries with `+ Add Glyph` to add new pod slot glyphs and inspect existing slots and their children.
- **Scene Manipulation**:
  - Click any world glyph in the scene to select it, **drag** to move it, or drag its **4 corner handles** to resize it (hold **Shift** for square resizing).
  - Moving or animating a parent `Glyph` moves all nested children with it (child `x`/`y` are stored relative to their parent).
- **Properties Inspector** (resizable right pane):
  - **Glyph**: Rename, Delete Glyph, read-only `ID`, `Parent` dropdown, `Move to Location` dropdown, Local `Pos(x, y)`, `Size(w, h)`, `World Pos(x, y)`, `Tint` RGBA color picker, and an editable property table.
  - **Location**: Rename, `ID`, `Pos`, `Size`, `Background` (`colorBackground`) RGBA color picker, and property table.
  - **Pod / Pod Glyph / World**: Edit pod corner anchor, dimensions, `Icon Size`, `Anim Duration`, `Expanded` state, `Glyph` icon, `Easing` curve, pod slot bounds/glyph, and all custom properties.
  - **Property Table & BASIC Editor**: Shows `original` vs. `modified` delta state, allows adding/removing keys, and provides a **`...`** button on any `on*` handler property (`onTap`, `onDrop`, `onDrag`, `onEnter`, etc.) that opens a multiline **Edit BASIC Code** modal backed by `formatCode()` / `unformatCode()`.

---

## XML World Format (`_map.xml`)

Maps live at `assets/<game>/_map.xml` under a `<game>` root containing a `<world>` with `<location>` nodes (legacy `<room>` is also accepted), recursive `<glyph>` nodes (legacy `<entity>` is also accepted), and optional `<pod>` drawers:

```xml
<?xml version="1.0" encoding="UTF-8"?>
<game name="My Adventure" version="1.0">
	<world currentLocation="room1" moveSpeed="200">
		<location name="room1" x="0" y="0" w="800" h="600" colorBackground="#1A1A24" onEnter="playtheme sndThemeHall 999;">
			<glyph name="glyphTable" x="400" y="320" w="120" h="120" onTap="if glyphKey.visible == false; glyphKey.visible = true; endif;">
				<glyph name="glyphKey" x="40" y="-60" w="60" h="60" visible="false" draggable="true" glyph="key-skeleton" />
			</glyph>
		</location>
	</world>
	<pod name="inventory" glyph="_podInventory" x="left" y="bottom" width="240" height="160" dragtarget="true">
		<glyph name="inventory00" x="5" y="5" w="42" h="42" glyph="_podInventoryBlank" onDrop="take dropped { resize=true };" />
	</pod>
</game>
```

Common glyph & location attributes:
- **Transform & Visual**: `name`, optional immutable `id`, `x`, `y`, `w`/`h` (or `width`/`height`), `visible="true|false"`, `glyph`, `glyphToggled`, `glyphRevealed`, `glyphRotation`, `glyphFlipHoriz`, `glyphFlipVert`, `drawBackground="true|false"`, `tint="#RRGGBB"` / `"#RRGGBBAA"`, `colorBackground` (on `<location>`).
- **Interaction & Scripts**: `draggable="true|false"`, `onTap`, `onDrag`, `onDrop` (on `<glyph>`), `onEnter` (on `<location>`), `onPodOpen`, `onPodClose`, `onDrop`, `dragtarget="true|false"` (on `<pod>`).
- **Declarative Fallback Properties**: For maps that don't use scripts (such as `assets/dino/_map.xml`), `Glyph::onTap` and `Glyph::onDrop` also honor declarative properties like `relocaterDest`, `relocaterMap`, `moveDeltaX`/`moveDeltaY`/`moveTime`, `toggle`/`toggleTrigger`/`toggleTriggerKeep`/`toggleLoop`, `note`/`note1`/..., `soundTap`/`soundMove`/`soundToggle`/`soundRelocate`, and `soundThemeEnter`/`soundEnter` on locations.

---

## Tilde-BASIC Scripting Reference

Scripts are embedded directly in XML event handler attributes rather than external script files.

### Supported Event Handlers
- **Glyph**: `onTap`, `onDrag`, `onDrop`
  - When a dragged glyph is dropped onto a target glyph, the **target's** `onDrop` runs with `dropped` referencing the dragged glyph.
  - On release of any drag, the **dragged glyph's** own `onDrop` also runs.
- **Location**: `onEnter` (runs on initial world load and when transitioning into the location).
- **Pod**: `onPodOpen`, `onPodClose`, and `onDrop` (runs when a draggable glyph is dropped onto the pod's corner handle, with `dropped` referencing the dragged glyph).

### Syntax Rules
- **Statement separators**: Semicolons (`;`) or newlines (`\n` / `\r`). Single-line scripts do not require a trailing semicolon.
- **Comments**: `rem ...` one-line statements (ignored by the interpreter). `//` comments are not supported.
- **Strings**: Single-quote delimiters only (`'text'`). Double-quote delimiters outside single quotes are rejected as a parse error. Escape sequences `\n`, `\t`, `\\`, `\"`, `\'` are supported.
- **Variables & Properties**:
  - Local variables (`x = -100`) live only for the current script invocation.
  - Dotted property access reads and writes properties on `world`, `this`, `dropped`, or any glyph in the current location or pods (`glyphBottle.visible`, `world.currentLocation`, `dropped.name`).
  - `nil` tests whether a property is unset (`if glyphMouse.pos == nil`); assigning `= nil` deletes the property or local variable.
- **Expressions**:
  - Chained `+` and `-` arithmetic on numeric values/variables/properties (`x = x - 50`, `i = i + 1`).
  - `rand(max)` (inclusive `0..max`) and `rand(min, max)` (inclusive `min..max`).
- **Control Flow** (keywords are case-insensitive; malformed blocks log parse errors):
  - `IF <cond>` / `ELSEIF <cond>` / `ELSE` / `ENDIF`
  - `WHILE <cond>` / `ENDWHILE` (capped at 1024 iterations)
  - Comparisons: `==`, `!=`, `<`, `<=`, `>`, `>=`
  - Logical operators: `or`, `and`, `not`
  - Child checks: `has <childName>` (on current glyph) or `<glyphName>.has <childName>`
- **Command Dispatch & Option Blocks**:
  - Target another glyph with `<glyphName>.<command> ...` or `dropped.<command> ...`.
  - Named command options **must** be placed in a trailing `{ key=value key2=value2 }` block; inline `key=value` arguments outside `{ ... }` are rejected.

### Quick Syntax Example
```txt
rem local variable and property assignment;
x = -100;
glyphMouse.pos = nil;

rem conditionals, logical ops, and child checks;
if not inventory00.has key-skeleton and glyphMouse.pos == nil;
	glyphMouse.pos = 1;
elseif glyphMouse.pos == 1;
	glyphMouse.pos = 2;
else;
	glyphMouse.pos = nil;
endif;

rem loop with arithmetic;
i = 0;
while i < 3;
	i = i + 1;
endwhile;

rem command with options block and single-quoted string;
moverelative -100 50 { ease=backOut sound=sfxKey };
log 'state=armed';
```

### XML Handler Examples
```xml
onTap="go part2 { time=1 ease=backOut sound=sfxDoorOpen }"
onTap="if key-skeleton.visible == false; moverelative -100 50 { ease=backOut sound=sfxKey }; key-skeleton.visible = true; endif;"
onTap="showNote %glyphDoorNext %glyphWalking { time=3 }"
onDrag="play sfxKey"
onDrop="if dropped.name == glyphWindup; play sfxClock; glyphWindup.visible = false; glyphCorkscrew.visible = true; endif;"
onDrop="take dropped { resize=true reposition=true };"
onEnter="play sfxDoorClose; playtheme sndThemeHall 999;"
```

### Built-In Commands
All command names are matched case-insensitively:

- **`go <locationId>`**
  - Transitions the camera to `<locationId>` and fires its `onEnter` handler.
  - Options: `time=<seconds>` (default `0.75` or glyph's `relocaterDestTime`), `ease=<easingName>` (default `linear` or `relocaterDestEasing`), `sound=<sfxId>` (or `soundRelocate`).
- **`load <gameName>`**
  - Queues a switch to another game bundle at `assets/<gameName>/_map.xml` (for example `load mansion` or `load dino`).
- **`toggle`**
  - Flips the target glyph's boolean `toggled` property.
- **`moverelative <deltaX> <deltaY>`**
  - Animates the glyph by `(deltaX, deltaY)`. When `reversible=false` (default), movement accumulates from the current position; when `reversible=true`, it toggles between the glyph's original position and `orgPos + (deltaX, deltaY)`.
  - Options: `time=<seconds>` (defaults to distance divided by `world.moveSpeed`, default `200`), `ease=<easingName>` (default `linear`), `sound=<sfxId>`, `reversible=<true|false>` (default `false`).
- **`move <x> <y>`**
  - Animates the glyph to an absolute local `(x, y)` position.
  - Options: `time=<seconds>` (defaults to distance / `world.moveSpeed`), `ease=<easingName>` (default `linear`), `sound=<sfxId>`.
- **`resize <width> <height>`**
  - Immediately resizes the glyph (minimum `1.0`).
- **`take <targetGlyph|dropped>`**
  - Reparents `<targetGlyph>` (or `dropped`) as a child of the current glyph and updates its `container` and `location` properties.
  - Options: `reposition=<true|false>` (default `true`), `resize=<true|false>` (default `false`).
- **`give <recipientGlyph>`**
  - Reparents the current glyph as a child of `<recipientGlyph>` (the inverse of `take`).
  - Options: `reposition=<true|false>` (default `true`).
- **`ontap`**
  - Invokes `onTap` on the target glyph (e.g., `otherGlyph.onTap`).
- **`ondrop [targetGlyph|dropped]`**
  - Invokes `onDrop` on the target glyph with the given glyph (or `dropped`) as the dropped item (e.g., `inventory00.onDrop dropped`).
- **`play <sfxId...>`**
  - Plays one or more sound effects through `AudioEngine`.
- **`playtheme <themeId> [loopCount]`**
  - Starts background theme playback, replacing any currently playing theme. `loopCount` defaults to `-1` (loop forever).
- **`shownote <content...>`**
  - Displays a rounded note bubble above the glyph. Prefix a word with `%` to render an inline glyph icon (e.g., `%glyphDoorNext`); plain words render as text (supporting `\n`).
  - Options: `time=<seconds>` (default `0`, keeping the bubble open until clicked).
- **`log <text...>`**
  - Prints `[Script] <text...>` to stdout.

### Pod Behavior & Formatting Utilities
- Pods are strictly map-driven: only `<pod>` elements declared in `_map.xml` are rendered or receive input.
- While a pod is expanded, clicks inside its bounds are consumed and do not pass through to world glyphs behind it.
- Set `dragtarget="true"` on a pod that should stay open while dragging a world glyph toward it; a failed drop retracts open pods.
- `formatCode(script)` and `unformatCode(script)` (in `src/Commands.hpp`) convert between compact single-line XML scripts and indented multiline BASIC for the editor popup while preserving `rem` statements.
