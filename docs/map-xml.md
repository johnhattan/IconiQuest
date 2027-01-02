# IconiQuest `_map.xml` Reference

Game bundles live under `assets/<game>/_map.xml` (e.g., `assets/mansion/_map.xml`, `assets/dino/_map.xml`, `assets/_default/_map.xml`). Loading and UTF-8 serialization live in `src/IqXmlLoader.hpp/.cpp`.

## Document Hierarchy
```xml
<?xml version="1.0" encoding="UTF-8"?>
<game name="Mansion Mystery" version="1.0">
	<world currentLocation="part1" moveSpeed="200">
		<location name="part1" x="9076.6" y="544.2" width="698.4" height="495" colorBackground="#151520" onEnter="play sfxDoorClose;">
			<glyph name="glyphTable" x="510.9" y="343.3" width="120" height="120" onTap="...">
				<glyph name="copyright" x="62.5" y="-110" width="120" height="120" visible="false" glyph="glyphNote" onTap="..." />
			</glyph>
		</location>
	</world>
	<pod name="inventory" glyph="_podInventory" x="right" y="top" width="220" height="120" dragTarget="true" onDrop="...">
		<glyph name="slot1" x="38" y="38" width="44" height="44" />
	</pod>
</game>
```

## Elements & Attributes

### `<game>` and `<world>`
- Attributes on `<game>` (`name`, `version`, etc.) and `<world>` (`currentLocation`, `moveSpeed`, `title`, `showLocationInTitle`, `hideLocationInTitle`, etc.) are copied into `World::props`.
- `currentLocation` selects the starting `<location>` by `id` or `name` (falls back to the first loaded location).

### `<location>`
- **Required**: `name` (also initializes `id` unless `id` is provided).
- **Bounds**: `x`, `y`, `width`, `height` in world space. If `width` or `height` is omitted/zero, bounds are derived from the union of child glyph bounds plus `120` units of padding (or an `800x600` default centered on `(x, y)` if empty).
- **Visuals & audio**: `colorBackground` (`#RRGGBB`, `#RRGGBBAA`, or `0xRRGGBB`), `soundThemeEnter` (or legacy `sndThemeEnter`), `soundEnter`.
- **Scripts**: `onEnter` (executed when entering the location).

### `<glyph>` (recursive; legacy `<entity>` alias also parsed)
- **Required**: `name` (initializes `id` unless `id` is provided).
- **Coordinates**:
  - `x`, `y` are **center-anchored local coordinates** relative to the parent `<glyph>`'s center, or relative to the owning `<location>`'s `(x, y)` origin for root glyphs.
  - `width`, `height` default to `48` (clamped to `>= 1`).
- **Visibility**: `visible="false"` hides the glyph (default `visible="true"`; legacy `hidden="true"` is also accepted on load, serialized as `visible="false"`).
- **Rendering**:
  - `glyph` — image stem (`.svg`/`.png` extensions are stripped automatically on load) or Font Awesome icon name (e.g. `key-skeleton`). Defaults to `name`.
  - `glyphToggled`, `glyphRevealed` — alternate glyph names when `toggled` or `revealed` is true.
  - `tint` — `#RRGGBB` or `#RRGGBBAA`.
  - `drawBackground` (default `true`), `glyphRotation` (degrees), `glyphFlipHoriz`, `glyphFlipVert`.
- **Interaction & scripts**:
  - `draggable="true"` enables drag-and-drop.
  - `onTap`, `onDrag`, `onDrop` — tilde-BASIC scripts (see `docs/tilde-basic.md`).
  - Built-in declarative fallbacks on tap/drop (used when scripts don't handle the event): `relocaterDest`, `relocaterMap`, `moveDeltaX`/`moveDeltaY` (+ indexed `moveDeltaX1`, ...), `toggle`/`toggleLoop`/`toggleTrigger`/`toggleTriggerKeep`, `note`/`note1`/..., `soundTap`/`soundMove`/`soundToggle`/`soundNote`.

### `<pod>`
- Can appear under `<game>` or `<world>`.
- **Attributes**: `name`, `glyph` (tab icon), `x` (`left` | `right`), `y` (`top` | `bottom`), `width`, `height`, `dragTarget` (`true`/`false`), `onDrop`, `onPodOpen`, `onPodClose`.
- Child `<glyph>` elements represent pod slots positioned relative to the pod's top-left corner and sorted top-to-bottom, left-to-right on load.

## Asset Resolution Order
1. Game-specific folder: `assets/<currentGame>/{images,sounds}/`
2. Default shared folder: `assets/_default/{images,sounds}/`
3. For glyphs only: Font Awesome 5.15.4 Pro icon table (`src/FontAwesomeIcons.cpp`)

## Validation
Run `./build/iconiquest --validate-maps` to verify every `assets/*/_map.xml` bundle loads with valid locations and round-trip serializes via `IqXmlLoader::saveWorldToString()`.
