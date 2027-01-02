# tilde-BASIC Script Reference

tilde-BASIC is IconiQuest's embedded scripting language (`src/Commands.hpp/.cpp`), stored in XML event properties such as `onTap`, `onDrag`, `onDrop`, `onEnter`, `onPodOpen`, and `onPodClose`.

## Syntax Rules
- **Statements**: Separated by `;` or newlines. Single-line scripts do not require a trailing `;`.
- **Strings**: Single quotes only (`'text'`). Double quotes (`"text"`) are rejected as a parse error. Escape sequences inside script strings: `\n`, `\t`, `\\`, `\"`, `\'`.
- **Comments**: `rem ...` (case-insensitive). Everything on the statement after `rem` is ignored. `//` is not supported.
- **Options blocks**: Named command options must appear in a trailing `{ key=value ... }` block:
  - Valid: `moverelative -100 50 { ease=backOut time=0.5 }`
  - Invalid: `moverelative -100 50 ease=backOut` (inline `key=value` options are rejected)
- **Formatting**: `formatCode()` / `unformatCode()` convert between compact single-line XML strings and indented multi-line editor scripts.

## Variables, Properties, and Targets
- **Local variables**: `x = -100`, `x = x - 50`, `x = nil` (unsets local).
- **Property access & assignment**: `<target>.<property>`
  - `world.<prop>` — `World::props`
  - `this.<prop>` — invoking `Glyph` (or `Location`/`Pod` when no root glyph)
  - `dropped.<prop>` — dropped `Glyph` during `onDrop`
  - `<glyphName>.<prop>` — looks up glyph by `id` or `name` in the active container or pods
  - Assign `nil` (`glyphMouse.pos = nil`) to remove a property.
  - Reading `<glyph>.visible` defaults to `'true'`/`'false'` from `isHidden()` even when unset.
- **Object-targeted commands**: `<target>.<command> <args...> { <options...> }` dispatches `<command>` with `<target>` as `pGlyph` (`this.<cmd>`, `dropped.<cmd>`, or `<glyphName>.<cmd>`, e.g., `glyphMouse.moveRelative x 0 { ease=linear }`, `this.toggle visible`).

## Expressions & Conditions
- **Arithmetic**: Left-to-right `+` and `-` on numeric tokens/variables (`x = x - 50`).
- **Random**: `rand(max)` (0..max) or `rand(min, max)` (inclusive integers).
- **Literals**: Numbers, `'strings'`, `true`, `false`, `nil`.
- **Logical operators** (lowest to highest precedence, no parentheses): `or`, `and`, `not`.
- **Comparison operators**: `==`, `!=`, `<=`, `>=`, `<`, `>`. Numeric if both sides parse as numbers (epsilon `0.0001`), otherwise string equality (`==`/`!=`). `== nil` / `!= nil` checks property existence.
- **Child check**: `has <childName>` or `<glyphName>.has <childName>`. Pass `anything` or `any` (e.g., `inventory00.has anything`) to check whether the glyph has any child at all.

## Control Flow
```basic
if glyphRug.step == nil
	moverelative -100 50 { ease=backOut }
	glyphRug.step = 1
elseif glyphRug.step == 1
	move 265 397.5 { ease=backOut }
	glyphRug.step = nil
else
	play sfxBeep
endif

while n <= 4
	n = n + 1
endwhile
```
`while` loops are capped at 1024 iterations as an infinite-loop guard.

## Built-in Commands (`CommandRegistry::registerDefaultCommands`)
Command names are case-insensitive.

| Command | Arguments | Options (`{ ... }`) | Behavior |
| :--- | :--- | :--- | :--- |
| `go` | `<location>` | `time`, `ease`, `sound` | Transition camera/world to `<location>` |
| `load` | `<gameName>` | — | Queue `world.pendingWorldLoad` to switch game bundle |
| `toggle` | `[propName]` | — | Flip boolean property on target glyph (defaults to `toggled`; `visible` defaults to `true`) |
| `moverelative` | `<dx> <dy>` | `reversible`, `time`, `ease`, `sound` | Animate glyph by offset (or back to origin if `reversible=true` and already moved) |
| `move` | `<x> <y>` | `time`, `ease`, `sound` | Animate glyph to local position `(x, y)` |
| `resize` | `<w> <h>` | — | Resize glyph (clamped to min `1.0`) |
| `take` | `<glyph\|dropped>` | `reposition` (default `true`), `resize` (default `false`) | Reparent target glyph as a child of the invoking glyph |
| `give` | `<recipient>` | `reposition` (default `true`) | Reparent invoking glyph as a child of `<recipient>` |
| `ontap` | — | — | Invoke `onTap` on target glyph |
| `ondrop` | `[<glyph\|dropped>]` | — | Invoke `onDrop` on target glyph with item |
| `play` | `<sfx1> [sfx2 ...]` | — | Play sound effect(s) via `Audio::instance().playSfx` |
| `playtheme` | `<theme> [loops]` | — | Play looping music theme (`loops` defaults to `-1` = infinite) |
| `shownote` | `<tokens...>` | `time` (default `0` = stay until clicked) | Show note bubble; tokens prefixed with `%` render as glyph icons, others as text |
| `log` | `<tokens...>` | — | Print `[Script] ...` message to stdout |
