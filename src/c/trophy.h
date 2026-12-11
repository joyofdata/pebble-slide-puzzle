// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <pebble.h>

// Draws a simple winner's cup with "YOU WIN" on it over the square board (board.size.w is used as its width and
// height): TROPHY_BOARD_PERCENT of the board width, centered on it. Outline and text in line_and_text_color.
void trophy_draw(GContext *ctx, GRect board, GColor line_and_text_color);
