// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <stdint.h>

#define PUZZLE_MAX_SIZE 5 // capacity of the tile_on array (largest supported board is 5x5)
#define NO_TILE 0         // value of tile_on[] at the empty field: there is no tile on it

// The board has n_fields = size * size fields, indexed 0..n_fields-1 row-major (0 = top left).
typedef struct
{
    uint8_t size;                                       // board is size x size
    uint8_t tile_on[PUZZLE_MAX_SIZE * PUZZLE_MAX_SIZE]; // tile_on[field index] = tile on that field, or NO_TILE
    uint8_t empty;                                      // field index of the empty field
    uint8_t selected;                                   // field index of the selected tile
} Puzzle;

// Sets up a sorted size x size board (tiles 1.., empty field last) and the initial selection.
// size must be between 3 and PUZZLE_MAX_SIZE.
void puzzle_generate(Puzzle *p, uint8_t size);

// Selects the next movable tile, clockwise around the empty field.
void puzzle_select_next(Puzzle *p);

// Moves the selected tile into the empty field. The moved tile stays selected.
void puzzle_move_selected(Puzzle *p);
