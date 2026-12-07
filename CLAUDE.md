# Pebble Slide Puzzle

Game app for Pebble watches: the classic slide puzzle (15 puzzle).

## Targets
- Pebble Time 2 (`emery`)
- Pebble Round 2 (`gabbro`)
- Only these two: `package.json` `targetPlatforms` lists exactly `emery` and `gabbro`.
- Hardware reference: https://developer.repebble.com/guides/tools-and-resources/hardware-information/
- Both devices have a touchscreen. Verify screen sizes, color depth and the touch API against the
  hardware page / SDK docs before use; never rely on memory.

## Rules
- Language: C, using the Pebble C API/SDK (not JavaScript / PebbleKit JS).
- Use the user-level skill `pebble-c-dev` for all Pebble development questions.
- Do NOT create or edit files without the user's permission. An approved plan, auto mode or an
  explicit "implement X" grants bulk permission for the agreed scope. Exception: keep this
  CLAUDE.md up to date at any time.
- CLAUDE.md holds durable information only (rules, conventions, architecture). No progress/status notes.

## Code style
- All C code follows `.clang-format` (`BasedOnStyle: Microsoft`: 4-space indent, braces on their own
  line, 120-column limit).
- clang-format runs via uvx: `uvx clang-format -i <file>` (format), `uvx clang-format --dry-run --Werror <file>` (check).
- Format every C file Claude writes or edits before presenting it.

## Git
- Default branch: `master`.
- Never commit unless explicitly asked; the user commits manually after reviewing the diff.
- Watch `git status`; point out uncommitted or stray changes and suggest logical commit points.
- No build artifacts in git: keep `.gitignore` up to date (`build/`, `.lock-waf*`).

## Development approach
- Develop iteratively. Keep every iteration minimal and simple so the user (new to C and Pebble) can
  understand and review the code. Implement only what the iteration asks for.

## Terminology
- **Tile n**: the tile with value n printed on it (1..15).
- **Position n**: the field where tile n sits in the solved puzzle (1..16, row-major, position 16
  is empty when solved).

## Game rules
- 15 tiles numbered 1..15 on a 4x4 grid; one field is empty.
- A tile may only move into the empty field, and only if it is adjacent to it.
- At any time 2, 3 or 4 tiles are movable, each in exactly one direction (towards the empty field).

## Input (buttons)
- Up: move the visible selection clockwise (N → E → S → W, around the empty field) to the next
  movable tile.
- Select: move the selected tile into the empty field. The moved tile stays selected.
- Down: unused (reserved for future iterations).
- Back: system default (exits the app).
- Initial selection: check up, right, down, left of the empty field (same N → E → S → W order);
  the first tile that exists on the board is pre-selected.

## Board visualization
- Square board, as large as possible, centered, fitting inside the round screen on gabbro.
- Tiles with a small gap between them; empty field not drawn.
- Unselected tile: fill `GColorWhite`. Selected tile: fill `GColorLightGray` (#AAAAAA).
  Tile border and number: `GColorBlack`, system font.
- Color names: https://developer.repebble.com/docs/c/Graphics/Graphics_Types/Color_Definitions/

## Architecture
- Puzzle logic lives in its own dedicated file pair (`src/c/puzzle.c` / `puzzle.h`), free of any
  Pebble includes so it can be tested on the host with plain `gcc`.
  - Puzzle generation currently returns only the solved end position (1..15, then empty).
    Any future shuffling must keep the puzzle solvable (e.g. random legal moves from solved).
- UI / input / drawing lives separately (`src/c/main.c`).
- Layout must be computed from layer bounds at runtime (emery is rectangular, gabbro is round).
