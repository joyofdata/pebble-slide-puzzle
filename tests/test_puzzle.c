// SPDX-License-Identifier: GPL-3.0-or-later
// Host tests for the puzzle logic (plain C, no Pebble SDK needed). Run from the project root:
//   gcc -Wall -Wextra -Werror -I src/c src/c/puzzle.c tests/test_puzzle.c -o build/test_puzzle && build/test_puzzle
#include "puzzle.h"
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool prv_is_sorted(const Puzzle *p)
{
    int n_fields = p->size * p->size;
    for (int i = 0; i < n_fields - 1; i++)
    {
        if (p->tile_on[i] != i + 1)
        {
            return false;
        }
    }
    return p->tile_on[n_fields - 1] == NO_TILE;
}

// Sorted board: tiles 1.. in order, empty field last, the tile above it selected.
static void test_generate(int size)
{
    Puzzle p;
    puzzle_generate(&p, size);
    int n_fields = size * size;
    assert(p.size == size);
    assert(prv_is_sorted(&p));
    assert(p.empty == n_fields - 1);
    assert(p.selected == n_fields - 1 - size);
}

// Empty field in the bottom right corner: Up cycles between the tile above and the tile to the left.
// Select moves the tile down and keeps it selected; Select again undoes the move.
static void test_select_and_move(int size)
{
    Puzzle p;
    puzzle_generate(&p, size);
    int n_fields = size * size;
    int above = n_fields - 1 - size;
    int left = n_fields - 2;

    puzzle_select_next(&p);
    assert(p.selected == left);
    puzzle_select_next(&p);
    assert(p.selected == above);

    puzzle_move_selected(&p);
    assert(p.tile_on[n_fields - 1] == above + 1);
    assert(p.tile_on[above] == NO_TILE);
    assert(p.empty == above);
    assert(p.selected == n_fields - 1);

    puzzle_move_selected(&p);
    assert(prv_is_sorted(&p));
}

// Every tile exists exactly once and there is exactly one empty field.
static void test_shuffle_keeps_tiles(int size)
{
    Puzzle p;
    puzzle_generate(&p, size);
    puzzle_shuffle(&p, DEFAULT_N_SHUFFLE_MOVES);

    int n_fields = size * size;
    int count_of[PUZZLE_MAX_SIZE * PUZZLE_MAX_SIZE] = {0}; // count_of[tile] = how often it is on the board
    for (int i = 0; i < n_fields; i++)
    {
        count_of[p.tile_on[i]]++;
    }
    for (int tile = 0; tile < n_fields; tile++) // tile 0 is NO_TILE
    {
        assert(count_of[tile] == 1);
    }
    assert(p.tile_on[p.empty] == NO_TILE);
}

// 0 moves change nothing. 2 moves can never lead back to the sorted board, because a move never
// undoes the move right before it.
static void test_shuffle_never_undoes(int size)
{
    Puzzle p;
    puzzle_generate(&p, size);
    Puzzle sorted = p;
    puzzle_shuffle(&p, 0);
    assert(memcmp(&p, &sorted, sizeof(Puzzle)) == 0);

    for (int run = 0; run < 100; run++)
    {
        puzzle_generate(&p, size);
        puzzle_shuffle(&p, 2);
        assert(!prv_is_sorted(&p));
    }
}

int main(void)
{
    srand(1); // fixed seed: test runs are repeatable
    for (int size = 3; size <= PUZZLE_MAX_SIZE; size++)
    {
        test_generate(size);
        test_select_and_move(size);
        test_shuffle_keeps_tiles(size);
        test_shuffle_never_undoes(size);
    }
    puts("All puzzle tests passed.");
    return 0;
}
