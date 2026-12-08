// SPDX-License-Identifier: GPL-3.0-or-later
#include "puzzle.h"
#include <stdlib.h>

// The 4 directions around the empty field, in clockwise order.
enum
{
    DIR_UP,
    DIR_RIGHT,
    DIR_DOWN,
    DIR_LEFT
};

// Returned by prv_neighbor() when there is no field in the requested direction.
#define OFF_THE_BOARD -1

// Returns the index of the field next to field `index` in direction `dir`, or OFF_THE_BOARD.
static int prv_neighbor(const Puzzle *p, int index, int dir)
{
    int row = index / p->size;
    int col = index % p->size;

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

// Checks the directions start_dir, start_dir + 1, ... (clockwise) around the empty field and
// selects the first tile that exists on the board.
static void prv_select_from(Puzzle *p, int start_dir)
{
    for (int i = 0; i < 4; i++)
    {
        int neighbor = prv_neighbor(p, p->empty, (start_dir + i) % 4);
        if (neighbor != OFF_THE_BOARD)
        {
            p->selected = neighbor;
            return;
        }
    }
}

void puzzle_generate(Puzzle *p, uint8_t size)
{
    p->size = size;
    int n_fields = size * size;
    for (int i = 0; i < n_fields - 1; i++)
    {
        p->tile_on[i] = i + 1;
    }
    p->empty = n_fields - 1;
    p->tile_on[p->empty] = NO_TILE;

    prv_select_from(p, DIR_UP);
}

void puzzle_select_next(Puzzle *p)
{
    // Find the direction of the current selection, then continue clockwise from the next one.
    for (int dir = DIR_UP; dir <= DIR_LEFT; dir++)
    {
        if (prv_neighbor(p, p->empty, dir) == p->selected)
        {
            prv_select_from(p, (dir + 1) % 4);
            return;
        }
    }
}

void puzzle_move_selected(Puzzle *p)
{
    // Move the tile into the empty field.
    p->tile_on[p->empty] = p->tile_on[p->selected];
    p->tile_on[p->selected] = NO_TILE;

    // Swap the field indices: the empty field is now where the tile was, and the tile stays selected.
    uint8_t old_empty = p->empty;
    p->empty = p->selected;
    p->selected = old_empty;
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
        for (int dir = DIR_UP; dir <= DIR_LEFT; dir++)
        {
            int neighbor = prv_neighbor(p, p->empty, dir);
            if (neighbor != OFF_THE_BOARD && neighbor != previous_empty)
            {
                neighbors[n_neighbors++] = neighbor;
            }
        }
        previous_empty = p->empty;

        // Move one of them, chosen at random, into the empty field.
        p->selected = neighbors[rand() % n_neighbors];
        puzzle_move_selected(p);
    }

    prv_select_from(p, DIR_UP);
}
