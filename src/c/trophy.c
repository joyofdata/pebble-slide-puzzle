// SPDX-License-Identifier: GPL-3.0-or-later
#include "trophy.h"

#define TROPHY_COLOR GColorYellow // fill of cup and handles
#define TROPHY_BOARD_PERCENT 85   // trophy grid width in percent of the board width

// The shape is designed on a grid of TROPHY_GRID x TROPHY_GRID units (x right, y down), which is scaled to the
// trophy's square area: TROPHY_BOARD_PERCENT of the board width, centered on the board. The trophy itself spans grid
// x 2..38 and y 2..38.
#define TROPHY_GRID 40
#define TROPHY_OUTLINE_WIDTH 2 // px, outline around cup and handles
// Cup (bowl, stem and foot) as one polygon, clockwise from the top left corner of the rim, in grid units.
static const GPoint TROPHY_CUP_POINTS[] = {
    {9, 2},
    {31, 2},
    {31, 12},
    {30, 16},
    {28, 19},
    {25, 22},
    {22, 23},
    {22, 29},
    {26, 33},
    {29, 33},
    {29, 38},
    {11, 38},
    {11, 33},
    {14, 33},
    {18, 29},
    {18, 23},
    {15, 22},
    {12, 19},
    {10, 16},
    {9, 12},
};
// Handles: rings centered on the left and right edges of the rim (the cup covers their inner halves).
#define TROPHY_RIM_LEFT_X 9
#define TROPHY_RIM_RIGHT_X 31
#define TROPHY_HANDLE_CENTER_Y 10
#define TROPHY_HANDLE_OUTER_RADIUS 7
#define TROPHY_HANDLE_INNER_RADIUS 4
// Text on the bowl, centered in the bowl's upper part (grid x 9..31, y 2..19).
#define TROPHY_TEXT "YOU\nWIN"
#define TROPHY_TEXT_LEFT_X 9
#define TROPHY_TEXT_TOP_Y 2
#define TROPHY_TEXT_RIGHT_X 31
#define TROPHY_TEXT_BOTTOM_Y 19
// The text box of FONT_KEY_BITHAM_30_BLACK has more empty space above the letters than below them
// (measured in the emulators; the SDK has no glyph metrics).
#define TROPHY_TEXT_EXTRA_SPACE_ABOVE 10

static GPoint prv_grid_point_to_screen(GPoint grid_point, GPoint origin, int trophy_width);

void trophy_draw(GContext *ctx, GRect board, GColor line_and_text_color)
{
    int trophy_width = board.size.w * TROPHY_BOARD_PERCENT / 100;
    int offset = (board.size.w - trophy_width) / 2; // from the board's top left corner to the trophy's
    GPoint origin = GPoint(board.origin.x + offset, board.origin.y + offset);

    graphics_context_set_stroke_width(ctx, TROPHY_OUTLINE_WIDTH);
    graphics_context_set_stroke_color(ctx, line_and_text_color);
    graphics_context_set_fill_color(ctx, TROPHY_COLOR);

    // Handles first, so the cup drawn afterwards covers their inner halves.
    int outer_radius = TROPHY_HANDLE_OUTER_RADIUS * trophy_width / TROPHY_GRID;
    int inner_radius = TROPHY_HANDLE_INNER_RADIUS * trophy_width / TROPHY_GRID;
    int handle_center_xs[] = {TROPHY_RIM_LEFT_X, TROPHY_RIM_RIGHT_X};
    for (unsigned int i = 0; i < ARRAY_LENGTH(handle_center_xs); i++)
    {
        GPoint center =
            prv_grid_point_to_screen(GPoint(handle_center_xs[i], TROPHY_HANDLE_CENTER_Y), origin, trophy_width);
        GRect ring = GRect(center.x - outer_radius, center.y - outer_radius, 2 * outer_radius, 2 * outer_radius);
        graphics_fill_radial(ctx, ring, GOvalScaleModeFitCircle, outer_radius - inner_radius, 0, TRIG_MAX_ANGLE);
        graphics_draw_circle(ctx, center, outer_radius);
        graphics_draw_circle(ctx, center, inner_radius);
    }

    // GPath is a plain struct, so the cup's path can live on the stack (no gpath_create(), no malloc).
    GPoint cup_points[ARRAY_LENGTH(TROPHY_CUP_POINTS)];
    for (unsigned int i = 0; i < ARRAY_LENGTH(TROPHY_CUP_POINTS); i++)
    {
        cup_points[i] = prv_grid_point_to_screen(TROPHY_CUP_POINTS[i], origin, trophy_width);
    }
    GPath cup = {.num_points = ARRAY_LENGTH(cup_points), .points = cup_points};
    gpath_draw_filled(ctx, &cup);
    // After gpath_draw_filled() the outline stayed invisible, also when the stroke color was set to line_and_text_color
    // again (found in the emulators). Switching to another stroke color first and then back works.
    graphics_context_set_stroke_color(ctx, TROPHY_COLOR);
    graphics_context_set_stroke_color(ctx, line_and_text_color);
    gpath_draw_outline(ctx, &cup);

    // Fill the handle rings again, inset by half the outline width on both sides: this covers the cup's outline
    // where it crosses a handle, so handle and cup look like one piece, and keeps the ring outlines.
    int outline_half = TROPHY_OUTLINE_WIDTH / 2;
    for (unsigned int i = 0; i < ARRAY_LENGTH(handle_center_xs); i++)
    {
        GPoint center =
            prv_grid_point_to_screen(GPoint(handle_center_xs[i], TROPHY_HANDLE_CENTER_Y), origin, trophy_width);
        int radius = outer_radius - outline_half;
        GRect ring = GRect(center.x - radius, center.y - radius, 2 * radius, 2 * radius);
        graphics_fill_radial(
            ctx, ring, GOvalScaleModeFitCircle, radius - (inner_radius + outline_half), 0, TRIG_MAX_ANGLE
        );
    }

    // The text, centered in the bowl's upper part.
    GFont font = fonts_get_system_font(FONT_KEY_BITHAM_30_BLACK);
    GPoint text_top_left =
        prv_grid_point_to_screen(GPoint(TROPHY_TEXT_LEFT_X, TROPHY_TEXT_TOP_Y), origin, trophy_width);
    GPoint text_bottom_right =
        prv_grid_point_to_screen(GPoint(TROPHY_TEXT_RIGHT_X, TROPHY_TEXT_BOTTOM_Y), origin, trophy_width);
    GRect text_area = GRect(
        text_top_left.x, text_top_left.y, text_bottom_right.x - text_top_left.x, text_bottom_right.y - text_top_left.y
    );
    // Measured in a box as tall as the trophy, so all lines count even if they are taller than text_area.
    GRect measure_box = GRect(text_area.origin.x, text_area.origin.y, text_area.size.w, trophy_width);
    GSize text_size = graphics_text_layout_get_content_size(
        TROPHY_TEXT, font, measure_box, GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter
    );
    int text_y = text_area.origin.y + (text_area.size.h - text_size.h) / 2 - TROPHY_TEXT_EXTRA_SPACE_ABOVE / 2;
    GRect text_rect = GRect(text_area.origin.x, text_y, text_area.size.w, text_size.h);
    graphics_context_set_text_color(ctx, line_and_text_color);
    graphics_draw_text(
        ctx, TROPHY_TEXT, font, text_rect, GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL
    );

    graphics_context_set_stroke_width(ctx, 1); // back to the default for the other drawing
}

// Converts a point of the trophy grid (TROPHY_GRID units) to screen pixels: the grid is trophy_width px wide and
// its top left corner is at origin.
static GPoint prv_grid_point_to_screen(GPoint grid_point, GPoint origin, int trophy_width)
{
    return GPoint(
        origin.x + grid_point.x * trophy_width / TROPHY_GRID, origin.y + grid_point.y * trophy_width / TROPHY_GRID
    );
}
