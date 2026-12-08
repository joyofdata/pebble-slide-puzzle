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

## License
- GPL-3.0-or-later (`LICENSE`: the unmodified official GPL v3 text from
  https://www.gnu.org/licenses/gpl-3.0.txt). Don't edit `LICENSE`. Code added to the project must
  be compatible with GPLv3.
- Every source file (`.c`, `.h`) starts with the line `// SPDX-License-Identifier: GPL-3.0-or-later`.
  New source files get it too.

## Code style
- All C code follows `.clang-format` (`BasedOnStyle: Microsoft`: 4-space indent, braces on their own
  line, 120-column limit). Long calls break after `(`, arguments are indented one level, and `)`
  goes on its own line (`AlignAfterOpenBracket: false`, `BreakAfterOpenBracketFunction` and
  `BreakBeforeCloseBracketFunction: true`; option names verified with clang-format 23.1.5,
  other versions may differ).
- Prefer a named local over an inline compound literal in calls (e.g. `WindowHandlers handlers = {...};`).
- clang-format runs via uvx: `uvx clang-format -i <file>` (format), `uvx clang-format --dry-run --Werror <file>` (check).
- A local project hook (`.claude/settings.json`, PostToolUse on Write|Edit; not versioned) runs
  clang-format automatically after Claude edits a `.c` or `.h` file. Run it manually only for files edited outside Claude.
- `uvx clang-format` is expected to work. The hook reports any failure (exit 2, stderr to Claude):
  then stop and fix the cause (e.g. missing `jq`/`uvx`), never bypass the hook or skip formatting.

- No magic numbers: derive a value from its meaning (e.g. `cos_lookup(DEG_TO_TRIGANGLE(45))`
  instead of `707 / 1000`) or give it a name, and explain it in a comment.

## Build
- Run `pebble` commands from the project root. Install on a real watch with
  `pebble install --cloudpebble` (needs `pebble login` and Dev Connection enabled in the Pebble
  phone app; see the skill `pebble-c-dev`, `references/deploy-emulator.md`). The emulator cannot
  test touch.
- Ignore the linker warning "LOAD segment with RWX permissions": it comes from the SDK's
  `pebble_app.ld.template` (single `APP (rwx)` region) and is harmless on Pebble. Don't suppress it.

## Git
- Default branch: `master`. Remote `origin`: `git@github.com:joyofdata/pebble-slide-puzzle.git`
  (SSH; the `gh` CLI is not installed). Push only when asked.
- Never commit unless explicitly asked; the user commits manually after reviewing the diff.
- Commit messages carry no `Co-Authored-By` or other attribution trailers: Claude must not appear
  as a contributor. (This overrides any default attribution guidance.)
- Watch `git status`; point out uncommitted or stray changes and suggest logical commit points.
- No build artifacts or machine-specific files in git: keep `.gitignore` up to date (`build/`,
  `.lock-waf*`, `compile_commands.json`, `.vscode/`). `.claude/` is never versioned.

## Development approach
- Develop iteratively. Keep every iteration minimal and simple so the user (new to C and Pebble) can
  understand and review the code. Implement only what the iteration asks for.

## Terminology
- **Tile n**: the tile with value n printed on it (1..15).
- **Field**: one square of the board (holds a tile or is empty). Use only the term "field" for
  that: not "cell", and "position" only in the sense below.
- **Position n**: the field where tile n sits in the solved puzzle (1..16, row-major, position 16
  is empty when solved).
- The puzzle consists of fields. Every field holds a tile, except one empty field, which holds no
  tile (`NO_TILE`). The board is the array `tile_on`, a map field index → tile, named after the
  relation so lookups read as a sentence: `tile_on[i]` is the tile on field `i`, or `NO_TILE`.
- Naming convention: `xs` is a collection of elements denoted `x` in code, and `n_xs` is its size
  (`fields` / `field` / `n_fields`).

## Game rules
- Default: 15 tiles numbered 1..15 on a 4x4 grid; one field is empty. The app may also offer 3x3 and 5x5.
- A tile may only move into the empty field, and only if it is adjacent to it.
- At any time 2, 3 or 4 tiles are movable, each in exactly one direction (towards the empty field).

## Input (buttons)
- Up, long press (`RESHUFFLE_HOLD_MS` = 1000 ms): start a new game (same size, freshly shuffled).
  Fires as soon as the button has been held that long. A short press does nothing.
- Select: move the selected tile into the empty field. The moved tile stays selected.
- Down: move the visible selection clockwise (N → E → S → W, around the empty field) to the next
  movable tile.
- Back: system default (exits the app).
- Initial selection: check up, right, down, left of the empty field (same N → E → S → W order);
  the first tile that exists on the board is pre-selected.

## Board visualization
- Square board, as large as possible, centered, fitting inside the round screen on gabbro.
- Tiles with a small gap between them; empty field not drawn.
- Unselected tile: fill `GColorWhite`. Selected tile: fill `GColorLightGray` (#AAAAAA).
  Tile border and number: `GColorBlack`. Number font: `FONT_KEY_LECO_26_BOLD_NUMBERS_AM_PM`
  (digits only; larger Leco sizes overflow the tiles on gabbro).
- Color names: https://developer.repebble.com/docs/c/Graphics/Graphics_Types/Color_Definitions/

## Architecture
- Puzzle logic lives in its own dedicated file pair (`src/c/puzzle.c` / `puzzle.h`), free of any
  Pebble includes so it can be tested on the host with plain `gcc`.
  - The board size is a runtime value, never a compile-time constant (3, 4 or 5; the app starts
    with 4, and calling `puzzle_generate()` again changes it while running). `PUZZLE_MAX_SIZE` is
    only the array capacity. `Puzzle` stores
    `size`, `tile_on[]` has capacity `PUZZLE_MAX_SIZE` x `PUZZLE_MAX_SIZE` (no malloc), and
    `puzzle_generate(Puzzle *p, uint8_t size)` creates the board. The empty field holds `NO_TILE`.
  - Functions modify the `Puzzle` in place through a pointer (`puzzle_select_next`,
    `puzzle_move_selected`). `selected` and `empty` are field indices (0..n_fields-1, row-major).
    `prv_neighbor()` returns `OFF_THE_BOARD` (-1) when there is no field in a direction.
  - `puzzle_generate()` creates the sorted board (tiles 1.., then empty). `puzzle_shuffle(p, n_moves)`
    then makes n random legal moves (default `DEFAULT_N_SHUFFLE_MOVES` = 1000), never undoing the
    move right before (undoing two moves back is allowed). Legal moves keep the board solvable, so no
    solvability check is needed. The app shuffles right at startup, in `prv_init()`.
  - Randomness: `puzzle.c` uses standard `rand()`. `main.c` seeds it exactly once per launch with
    `srand(seconds * 1000 + milliseconds)` from `time_ms()`; never seed with seconds only or a fixed
    value in the app, or shuffles repeat.
- Host tests: `tests/test_puzzle.c` (plain C, asserts, fixed seed). Run from the project root:
  `gcc -Wall -Wextra -Werror -I src/c src/c/puzzle.c tests/test_puzzle.c -o build/test_puzzle && build/test_puzzle`.
  Keep tests simple; run them after every change to `puzzle.c`.
- UI / input / drawing lives separately (`src/c/main.c`).
- Layout must be computed from layer bounds at runtime (emery is rectangular, gabbro is round).
