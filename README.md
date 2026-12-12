# Slide 15 Puzzle

The classic slide puzzle (15 puzzle) as a Pebble watchapp, written in C using the Pebble SDK.

- Every game starts with a freshly shuffled, always solvable board.
- The game is saved when you leave the app and resumes where you left off.
- The backlight stays on while the app is open.

[Pebble App Store Listing](https://apps.repebble.com/8a5a0ed74e85410ca8cf6799)

## Screenshots

<p align="center">
  <img src="docs/screenshots/emery.png" alt="Slide 15 Puzzle on emery">
  &nbsp;&nbsp;&nbsp;&nbsp;
  <img src="docs/screenshots/gabbro.png" alt="Slide 15 Puzzle on gabbro">
</p>
<p align="center"><sub>Left: Pebble Time 2 (emery). Right: Pebble Round 2 (gabbro).</sub></p>

## Target platforms

- **emery**: Pebble Time 2
- **gabbro**: Pebble Round 2

Set in `targetPlatforms` in `package.json`.

## Controls

- **Up**: select the previous movable tile, counterclockwise around the empty field
- **Up (hold 1.5 s)**: new game, freshly shuffled
- **Select**: move the selected tile into the empty field
- **Down**: select the next movable tile, clockwise around the empty field
- **Tap** (touchscreen): a tile next to the empty field moves into it. Any other tap does nothing.
- **Swipe** (touchscreen): the tile that can move in the swiped direction moves into the empty field.
  A swipe with no such tile does nothing.
- After a tap or swipe the highlight is hidden until you press Up, Down or Select (that first press
  only shows the highlight again).
- **Back**: exit

## Building & running

```sh
pebble build                          # build for emery and gabbro
pebble install --emulator emery       # install on the emery emulator
pebble install --emulator gabbro      # install on the gabbro emulator
pebble install --cloudpebble          # install on your watch via the Pebble phone app
pebble install --phone <ip>           # same, over the local network (LAN connection)
```

Run these from the project folder (`pebble install` looks for `build/<folder name>.pbw`). To install on a
real watch: sign in to the Pebble app, enable **Dev Connection** in the Devices tab (three-dot menu of
your watch), and run `pebble login` once on the computer. Details:
<https://developer.repebble.com/guides/tools-and-resources/developer-connection/>

Host tests for the puzzle logic (no Pebble SDK needed):

```sh
gcc -Wall -Wextra -Werror -I src/c src/c/puzzle.c tests/test_puzzle.c -o build/test_puzzle && build/test_puzzle
```

## Project layout

```
src/c/main.c     Window, drawing, button and touch handling (Pebble-specific)
src/c/puzzle.c/h Puzzle logic (plain C, no Pebble includes)
tests/           Host tests for the puzzle logic (plain C)
resources/       Images, fonts, and other bundled resources (images/menu_icon.png: launcher icon)
package.json     Project metadata (UUID, platforms, resources, message keys)
wscript          Build rules (usually no need to edit)
.clang-format    Code style (Microsoft), run via: uvx clang-format -i <file>
```

## Documentation

Full SDK docs, tutorials, and API reference: <https://developer.repebble.com>

## License

Licensed under the GNU General Public License, version 3 or (at your option) any later version
(`GPL-3.0-or-later`). See [LICENSE](LICENSE).
