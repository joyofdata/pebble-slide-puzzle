# pebble-slide-puzzle

The classic slide puzzle (15 puzzle) as a Pebble watchapp, written in C using the Pebble SDK.

## Target platforms

- **emery**: Pebble Time 2
- **gabbro**: Pebble Round 2

Set in `targetPlatforms` in `package.json`.

## Controls

- **Up**: select the next movable tile, clockwise around the empty field
- **Select**: move the selected tile into the empty field
- **Back**: exit

## Building & running

```sh
pebble build                          # build for emery and gabbro
pebble install --emulator emery       # install on the emery emulator
pebble install --emulator gabbro      # install on the gabbro emulator
pebble install --phone <ip>           # install to a paired phone
```

## Project layout

```
src/c/main.c     Window, drawing and button handling (Pebble-specific)
src/c/puzzle.c/h Puzzle logic (plain C, no Pebble includes)
resources/       Images, fonts, and other bundled resources
package.json     Project metadata (UUID, platforms, resources, message keys)
wscript          Build rules (usually no need to edit)
.clang-format    Code style (Microsoft), run via: uvx clang-format -i <file>
```

## Documentation

Full SDK docs, tutorials, and API reference: <https://developer.repebble.com>

## License

Licensed under the GNU General Public License, version 3 or (at your option) any later version
(`GPL-3.0-or-later`). See [LICENSE](LICENSE).
