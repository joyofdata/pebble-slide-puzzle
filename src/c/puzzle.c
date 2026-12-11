// SPDX-License-Identifier: GPL-3.0-or-later
#include "puzzle.h"
#include <stdlib.h>

// Returned by prv_index_of_neighbor_at_direction() when there is no field in the requested direction.
#define OFF_THE_BOARD -1

// Private helpers, defined below the public functions. C needs a declaration before the first use.
static int prv_index_of_neighbor_at_direction(const Puzzle *p, int index, Direction dir);
static bool prv_row_col_is_on_board(const Puzzle *p, RowCol row_col);

RowCol puzzle_field_to_row_col(const Puzzle *p, int field)
{
    // Fields are numbered row by row (row-major), and each row has `size` fields.
    RowCol row_col = {
        .row = field / p->size,
        .col = field % p->size,
    };
    return row_col;
}

int puzzle_row_col_to_field(const Puzzle *p, RowCol row_col)
{
    return row_col.row * p->size + row_col.col;
}

void puzzle_generate_sorted(Puzzle *p, uint8_t size)
{
    p->size = size;
    int n_fields = size * size;
    for (int i = 0; i < n_fields - 1; i++)
    {
        p->tile_on[i] = i + 1;
    }
    p->empty = n_fields - 1;
    p->tile_on[p->empty] = NO_TILE;

    // Select the tile above the empty field. The empty field is in the bottom right corner, so that
    // field always exists (on 4x4: field 11 with tile 12).
    p->selected = p->empty - size;

    p->n_moves = 0;
}

bool puzzle_is_solved(const Puzzle *p)
{
    // Field i must hold tile i + 1 on every field but the last; then the last one is the empty field.
    int n_fields = p->size * p->size;
    for (int i = 0; i < n_fields - 1; i++)
    {
        if (p->tile_on[i] != i + 1)
        {
            return false;
        }
    }
    return true;
}

void puzzle_select_next_tile_in_direction(Puzzle *p, Rotation rotation)
{
    RowCol empty = puzzle_field_to_row_col(p, p->empty);
    RowCol selected = puzzle_field_to_row_col(p, p->selected);
    // Step from the empty field to the selection: one of the two is 0, the other -1 or 1.
    int row_step = selected.row - empty.row;
    int col_step = selected.col - empty.col;

    // Turn the step by 90° until it points to a field on the board. Rows grow downwards:
    // clockwise, up (-1, 0) becomes right (0, 1); counterclockwise, up becomes left (0, -1).
    // Ends after at most 3 turns: after 4, the step would point to the current selection again.
    RowCol next;
    do
    {
        int old_row_step = row_step;
        if (rotation == CLOCKWISE)
        {
            row_step = col_step;
            col_step = -old_row_step;
        }
        else
        {
            row_step = -col_step;
            col_step = old_row_step;
        }
        next.row = empty.row + row_step;
        next.col = empty.col + col_step;
    } while (!prv_row_col_is_on_board(p, next));

    p->selected = puzzle_row_col_to_field(p, next);
}

bool puzzle_move_tile_in_direction(Puzzle *p, Direction dir)
{
    // The tile that can move in direction `dir` is on the opposite side of the empty field.
    RowCol tile = puzzle_field_to_row_col(p, p->empty);
    switch (dir)
    {
    case DIR_UP:
        tile.row++;
        break;
    case DIR_RIGHT:
        tile.col--;
        break;
    case DIR_DOWN:
        tile.row--;
        break;
    case DIR_LEFT:
        tile.col++;
        break;
    }
    if (!prv_row_col_is_on_board(p, tile))
    {
        return false;
    }

    p->selected = puzzle_row_col_to_field(p, tile);
    puzzle_move_selected_tile(p);
    return true;
}

bool puzzle_move_tile_on_field(Puzzle *p, int field)
{
    // Two fields are next to each other if they differ by exactly 1 in either the row or the column
    // (not both: that would be a diagonal neighbor). The empty field itself differs by 0.
    RowCol tile = puzzle_field_to_row_col(p, field);
    RowCol empty = puzzle_field_to_row_col(p, p->empty);
    int distance = abs(tile.row - empty.row) + abs(tile.col - empty.col);
    if (distance != 1)
    {
        return false;
    }

    p->selected = field;
    puzzle_move_selected_tile(p);
    return true;
}

void puzzle_move_selected_tile(Puzzle *p)
{
    // Move the tile into the empty field.
    p->tile_on[p->empty] = p->tile_on[p->selected];
    p->tile_on[p->selected] = NO_TILE;

    // Swap the field indices: the empty field is now where the tile was, and the tile stays selected.
    uint8_t old_empty = p->empty;
    p->empty = p->selected;
    p->selected = old_empty;

    p->n_moves++;
}

void puzzle_shuffle(Puzzle *p, int n_moves)
{
    // Field the empty field came from in the previous move. Moving that tile back would undo the
    // previous move, so it is excluded. OFF_THE_BOARD before the first move: nothing to exclude.
    int previous_empty = OFF_THE_BOARD;

    for (int move = 0; move < n_moves; move++)
    {
        // Collect the movable tiles: the fields next to the empty field (2, 3 or 4 of them),
        // without the one that would undo the previous move. At least one always remains.
        int neighbors[4];
        int n_neighbors = 0;
        for (Direction dir = DIR_UP; dir <= DIR_LEFT; dir++)
        {
            int neighbor = prv_index_of_neighbor_at_direction(p, p->empty, dir);
            if (neighbor != OFF_THE_BOARD && neighbor != previous_empty)
            {
                neighbors[n_neighbors++] = neighbor;
            }
        }
        previous_empty = p->empty;

        // Move one of them, chosen at random, into the empty field.
        p->selected = neighbors[rand() % n_neighbors];
        puzzle_move_selected_tile(p);
    }
    // No new selection needed: the tile moved last stays selected, and it is next to the empty field.

    // The shuffle moves were counted like player moves. The player starts at 0.
    p->n_moves = 0;
}

// Private helpers

// Returns the index of the field next to field `index` in direction `dir`, or OFF_THE_BOARD.
static int prv_index_of_neighbor_at_direction(const Puzzle *p, int index, Direction dir)
{
    RowCol row_col = puzzle_field_to_row_col(p, index);
    int row = row_col.row;
    int col = row_col.col;

    switch (dir)
    {
    case DIR_UP:
        return row > 0 ? index - p->size : OFF_THE_BOARD;
    case DIR_RIGHT:
        return col < p->size - 1 ? index + 1 : OFF_THE_BOARD;
    case DIR_DOWN:
        return row < p->size - 1 ? index + p->size : OFF_THE_BOARD;
    case DIR_LEFT:
        return col > 0 ? index - 1 : OFF_THE_BOARD;
    }
    return OFF_THE_BOARD;
}

// True if (row, col) is a field of the board.
static bool prv_row_col_is_on_board(const Puzzle *p, RowCol row_col)
{
    return row_col.row >= 0 && row_col.row < p->size && row_col.col >= 0 && row_col.col < p->size;
}
