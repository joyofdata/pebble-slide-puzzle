// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define PUZZLE_MIN_SIZE 3 // smallest supported board is 3x3
#define PUZZLE_MAX_SIZE 5 // capacity of the tile_on array (largest supported board is 5x5)
#define NO_TILE 0         // value of tile_on[] at the empty field: there is no tile on it

// Default for puzzle_shuffle(). C has no default arguments, so callers pass this explicitly.
#define DEFAULT_N_SHUFFLE_MOVES 1000

// The board has n_fields = size * size fields, indexed 0..n_fields-1 row-major (0 = top left).
typedef struct
{
    uint8_t size;                                       // board is size x size
    uint8_t tile_on[PUZZLE_MAX_SIZE * PUZZLE_MAX_SIZE]; // tile_on[field index] = tile on that field, or NO_TILE
    uint8_t empty;                                      // field index of the empty field
    uint8_t selected;                                   // field index of the selected tile
    uint32_t n_moves;                                   // moves the player made in this game
} Puzzle;

// Row and column of a field, both 0-based: (0, 0) is the top left field.
typedef struct
{
    int row;
    int col;
} RowCol;

// Converts a field index to its row and column, e.g. on 4x4: 0 -> (0, 0), 5 -> (1, 1), 6 -> (1, 2),
// 15 -> (3, 3).
RowCol puzzle_field_to_row_col(const Puzzle *p, int field);

// Converts a row and column to the field index, e.g. on 4x4: (1, 1) -> 5. The inverse of
// puzzle_field_to_row_col().
int puzzle_row_col_to_field(const Puzzle *p, RowCol row_col);

// Sets up a sorted size x size board (tiles 1.., empty field last), selects the tile above the
// empty field and sets n_moves to 0.
// size must be between PUZZLE_MIN_SIZE and PUZZLE_MAX_SIZE.
void puzzle_generate_sorted(Puzzle *p, uint8_t size);

// True if the board is solved: tiles 1.. in order, the empty field last (the board that
// puzzle_generate_sorted() creates).
bool puzzle_is_solved(const Puzzle *p);

// The 4 directions on the board, in clockwise order.
typedef enum
{
    DIR_UP,
    DIR_RIGHT,
    DIR_DOWN,
    DIR_LEFT
} Direction;

// Turning direction of the selection around the empty field.
typedef enum
{
    CLOCKWISE,       // up -> right -> down -> left
    COUNTERCLOCKWISE // up -> left -> down -> right
} Rotation;

// Selects the next movable tile around the empty field, turning in the given direction.
void puzzle_select_next_tile_in_direction(Puzzle *p, Rotation rotation);

// Moves the tile next to the empty field on the side opposite to `dir` one field in direction `dir`,
// into the empty field (e.g. DIR_DOWN moves the tile above the empty field down). The moved tile
// becomes the selected tile. Returns false and changes nothing if there is no such tile.
bool puzzle_move_tile_in_direction(Puzzle *p, Direction dir);

// Moves the tile on `field` into the empty field if the two fields are next to each other (up, right,
// down or left). The moved tile becomes the selected tile. Returns false and changes nothing
// otherwise (e.g. `field` is the empty field or not next to it). `field` must be on the board.
bool puzzle_move_tile_on_field(Puzzle *p, int field);

// Moves the selected tile into the empty field and counts the move in n_moves. The moved tile stays
// selected. All tile moves go through this function, so every move is counted.
void puzzle_move_selected_tile(Puzzle *p);

// Shuffles the board by making n_moves random legal tile moves. The tile moved last stays selected.
// A move never undoes the move right before it. Legal moves never make a board unsolvable, so a
// board shuffled from the sorted board (see puzzle_generate_sorted()) is always solvable.
// The shuffle moves are not the player's: n_moves is 0 afterwards.
// Uses rand(): the app must seed it once per launch with srand() before the first shuffle.
void puzzle_shuffle(Puzzle *p, int n_moves);
