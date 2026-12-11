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

// True if p is a consistent board: every value 0..n_fields-1 (NO_TILE and the tiles) is on exactly
// one field, the empty field holds NO_TILE, and the selected tile is next to the empty field.
static bool prv_is_valid(const Puzzle *p)
{
    int n_fields = p->size * p->size;
    bool is_on_board[PUZZLE_MAX_SIZE * PUZZLE_MAX_SIZE] = {false}; // is_on_board[tile]
    for (int i = 0; i < n_fields; i++)
    {
        uint8_t tile = p->tile_on[i];
        if (tile >= n_fields || is_on_board[tile])
        {
            return false;
        }
        is_on_board[tile] = true;
    }
    if (p->tile_on[p->empty] != NO_TILE)
    {
        return false;
    }

    // Next to each other: same row and neighboring columns, or same column and neighboring rows.
    RowCol selected = puzzle_field_to_row_col(p, p->selected);
    RowCol empty = puzzle_field_to_row_col(p, p->empty);
    int row_distance = abs(selected.row - empty.row);
    int col_distance = abs(selected.col - empty.col);
    return row_distance + col_distance == 1;
}

// The examples from puzzle.h on 4x4, and the round trip field -> (row, col) -> field for every field.
static void test_row_col(int size)
{
    Puzzle p;
    puzzle_generate_sorted(&p, size);
    if (size == 4)
    {
        RowCol top_left = puzzle_field_to_row_col(&p, 0);
        RowCol diagonal = puzzle_field_to_row_col(&p, 5);
        RowCol right_of_diagonal = puzzle_field_to_row_col(&p, 6);
        RowCol bottom_right = puzzle_field_to_row_col(&p, 15);
        assert(top_left.row == 0 && top_left.col == 0);
        assert(diagonal.row == 1 && diagonal.col == 1);
        assert(right_of_diagonal.row == 1 && right_of_diagonal.col == 2);
        assert(bottom_right.row == 3 && bottom_right.col == 3);
    }
    for (int field = 0; field < size * size; field++)
    {
        assert(puzzle_row_col_to_field(&p, puzzle_field_to_row_col(&p, field)) == field);
    }
}

// Sorted board: tiles 1.. in order, empty field last, the tile above it selected.
static void test_generate(int size)
{
    Puzzle p;
    puzzle_generate_sorted(&p, size);
    int n_fields = size * size;
    assert(p.size == size);
    assert(prv_is_sorted(&p));
    assert(p.empty == n_fields - 1);
    assert(p.selected == n_fields - 1 - size);
    assert(p.n_moves == 0);
}

// Empty field in the bottom right corner: the selection cycles between the tile above and the tile to
// the left, in both directions.
// Select moves the tile down and keeps it selected; Select again undoes the move.
static void test_select_and_move(int size)
{
    Puzzle p;
    puzzle_generate_sorted(&p, size);
    int n_fields = size * size;
    int above = n_fields - 1 - size;
    int left = n_fields - 2;

    puzzle_select_next_tile_in_direction(&p, CLOCKWISE);
    assert(p.selected == left);
    puzzle_select_next_tile_in_direction(&p, CLOCKWISE);
    assert(p.selected == above);
    puzzle_select_next_tile_in_direction(&p, COUNTERCLOCKWISE);
    assert(p.selected == left);
    puzzle_select_next_tile_in_direction(&p, COUNTERCLOCKWISE);
    assert(p.selected == above);

    puzzle_move_selected_tile(&p);
    assert(p.tile_on[n_fields - 1] == above + 1);
    assert(p.tile_on[above] == NO_TILE);
    assert(p.empty == above);
    assert(p.selected == n_fields - 1);
    assert(p.n_moves == 1);

    puzzle_move_selected_tile(&p);
    assert(prv_is_sorted(&p));
    assert(p.n_moves == 2); // undoing a move is a move too
}

// Every way to move a tile counts the move; a refused move (tap or swipe with no tile) does not.
static void test_move_counter(int size)
{
    Puzzle p;
    puzzle_generate_sorted(&p, size);
    // The empty field is in the bottom right corner: there is no tile right of it or below it.
    assert(!puzzle_move_tile_in_direction(&p, DIR_LEFT));
    assert(!puzzle_move_tile_in_direction(&p, DIR_UP));
    assert(!puzzle_move_tile_on_field(&p, 0));
    assert(p.n_moves == 0);

    assert(puzzle_move_tile_in_direction(&p, DIR_DOWN));
    assert(p.n_moves == 1);
    assert(puzzle_move_tile_on_field(&p, p.selected));
    assert(p.n_moves == 2);
}

// Generated and shuffled boards are consistent (see prv_is_valid()).
static void test_boards_are_valid(int size)
{
    Puzzle p;
    puzzle_generate_sorted(&p, size);
    assert(prv_is_valid(&p));
    puzzle_shuffle(&p, DEFAULT_N_SHUFFLE_MOVES);
    assert(prv_is_valid(&p));
    assert(p.n_moves == 0); // shuffle moves are not the player's
}

// The sorted board is solved; one move makes it unsolved, and moving the tile back solves it again.
// A shuffled board agrees with prv_is_sorted() (an independent check).
static void test_is_solved(int size)
{
    Puzzle p;
    puzzle_generate_sorted(&p, size);
    assert(puzzle_is_solved(&p));
    puzzle_move_selected_tile(&p);
    assert(!puzzle_is_solved(&p));
    puzzle_move_selected_tile(&p);
    assert(puzzle_is_solved(&p));

    puzzle_shuffle(&p, DEFAULT_N_SHUFFLE_MOVES);
    assert(puzzle_is_solved(&p) == prv_is_sorted(&p));
}

// 0 moves change nothing. 2 moves can never lead back to the sorted board, because a move never
// undoes the move right before it.
static void test_shuffle_never_undoes(int size)
{
    Puzzle p;
    puzzle_generate_sorted(&p, size);
    Puzzle sorted = p;
    puzzle_shuffle(&p, 0);
    assert(memcmp(&p, &sorted, sizeof(Puzzle)) == 0);

    for (int run = 0; run < 100; run++)
    {
        puzzle_generate_sorted(&p, size);
        puzzle_shuffle(&p, 2);
        assert(!prv_is_sorted(&p));
    }
}

// Empty field in the bottom right corner: only DIR_DOWN (tile above) and DIR_RIGHT (tile on the left)
// have a tile to move. The other two directions return false and change nothing.
static void test_move_tile_in_direction(int size)
{
    Puzzle sorted;
    puzzle_generate_sorted(&sorted, size);
    int n_fields = size * size;
    int old_empty = n_fields - 1;

    Puzzle p = sorted;
    assert(puzzle_move_tile_in_direction(&p, DIR_DOWN));
    int above = old_empty - size;
    assert(p.tile_on[old_empty] == above + 1); // the tile above moved down ...
    assert(p.tile_on[above] == NO_TILE);
    assert(p.empty == above);
    assert(p.selected == old_empty); // ... and is the selected tile
    assert(prv_is_valid(&p));

    p = sorted;
    assert(puzzle_move_tile_in_direction(&p, DIR_RIGHT));
    int left = old_empty - 1;
    assert(p.tile_on[old_empty] == left + 1);
    assert(p.empty == left);
    assert(p.selected == old_empty);
    assert(prv_is_valid(&p));

    p = sorted;
    assert(!puzzle_move_tile_in_direction(&p, DIR_UP));
    assert(memcmp(&p, &sorted, sizeof(Puzzle)) == 0);
    assert(!puzzle_move_tile_in_direction(&p, DIR_LEFT));
    assert(memcmp(&p, &sorted, sizeof(Puzzle)) == 0);
}

// Empty field at (0, 3), the top right corner of a 4x4 board: swipes left and down have no tile.
static void test_move_tile_in_direction_top_right_corner(void)
{
    Puzzle p;
    puzzle_generate_sorted(&p, 4);
    for (int i = 0; i < 3; i++)
    {
        assert(puzzle_move_tile_in_direction(&p, DIR_DOWN)); // empty field moves up: (3,3) -> (0,3)
    }
    RowCol empty = puzzle_field_to_row_col(&p, p.empty);
    assert(empty.row == 0 && empty.col == 3);

    Puzzle before = p;
    assert(!puzzle_move_tile_in_direction(&p, DIR_LEFT));
    assert(!puzzle_move_tile_in_direction(&p, DIR_DOWN));
    assert(memcmp(&p, &before, sizeof(Puzzle)) == 0);

    assert(puzzle_move_tile_in_direction(&p, DIR_UP)); // the tile below moves up
    assert(prv_is_valid(&p));
    p = before;
    assert(puzzle_move_tile_in_direction(&p, DIR_RIGHT)); // the tile on the left moves right
    assert(prv_is_valid(&p));
}

// Empty field in the bottom right corner: only the tiles above it and on its left can move. Tapping
// the empty field, a diagonal neighbor or a far away field returns false and changes nothing.
static void test_move_tile_on_field(int size)
{
    Puzzle sorted;
    puzzle_generate_sorted(&sorted, size);
    int n_fields = size * size;
    int old_empty = n_fields - 1;
    int above = old_empty - size;
    int diagonal = above - 1; // above and to the left of the empty field

    Puzzle p = sorted;
    assert(!puzzle_move_tile_on_field(&p, old_empty));
    assert(!puzzle_move_tile_on_field(&p, diagonal));
    assert(!puzzle_move_tile_on_field(&p, 0));
    assert(memcmp(&p, &sorted, sizeof(Puzzle)) == 0);

    assert(puzzle_move_tile_on_field(&p, above)); // the tile above moves down ...
    assert(p.tile_on[old_empty] == above + 1);
    assert(p.empty == above);
    assert(p.selected == old_empty); // ... and is the selected tile
    assert(prv_is_valid(&p));

    int left = above - 1;                        // left of the new empty field
    assert(puzzle_move_tile_on_field(&p, left)); // the tile on the left moves right
    assert(p.tile_on[above] == left + 1);
    assert(p.empty == left);
    assert(p.selected == above);
    assert(prv_is_valid(&p));
}

// Empty field in the middle of a 3x3 board: all 4 directions have a tile, so the order is visible.
// Clockwise from up: right, down, left. Counterclockwise from up: left, down, right.
static void test_select_order(void)
{
    // Fields of a 3x3 board:  0 1 2 / 3 4 5 / 6 7 8. Bring the empty field from 8 to the middle (4)
    // with two legal moves: the tile on 5 moves down, then the tile on 4 moves right.
    Puzzle p;
    puzzle_generate_sorted(&p, 3);
    p.selected = 5;
    puzzle_move_selected_tile(&p);
    p.selected = 4;
    puzzle_move_selected_tile(&p);
    assert(p.empty == 4);
    int up = 1, right = 5, down = 7, left = 3;

    p.selected = up;
    puzzle_select_next_tile_in_direction(&p, CLOCKWISE);
    assert(p.selected == right);
    puzzle_select_next_tile_in_direction(&p, CLOCKWISE);
    assert(p.selected == down);
    puzzle_select_next_tile_in_direction(&p, CLOCKWISE);
    assert(p.selected == left);

    p.selected = up;
    puzzle_select_next_tile_in_direction(&p, COUNTERCLOCKWISE);
    assert(p.selected == left);
    puzzle_select_next_tile_in_direction(&p, COUNTERCLOCKWISE);
    assert(p.selected == down);
    puzzle_select_next_tile_in_direction(&p, COUNTERCLOCKWISE);
    assert(p.selected == right);
}

int main(void)
{
    test_select_order();
    test_move_tile_in_direction_top_right_corner();
    srand(1); // fixed seed: test runs are repeatable
    for (int size = PUZZLE_MIN_SIZE; size <= PUZZLE_MAX_SIZE; size++)
    {
        test_row_col(size);
        test_generate(size);
        test_select_and_move(size);
        test_move_counter(size);
        test_is_solved(size);
        test_move_tile_in_direction(size);
        test_move_tile_on_field(size);
        test_boards_are_valid(size);
        test_shuffle_never_undoes(size);
    }
    puts("All puzzle tests passed.");
    return 0;
}
