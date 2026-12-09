// SPDX-License-Identifier: GPL-3.0-or-later
#include "puzzle.h"
#include <pebble.h>

#define MARGIN 4 // space between board and screen edge (rectangular screens)
#define GAP 2    // space between tiles

// The text box of FONT_KEY_LECO_26_BOLD_NUMBERS_AM_PM has 8 px more empty space above the digits than
// below them (measured in the emery and gabbro emulators; the SDK has no glyph metrics API).
#define DIGITS_EXTRA_SPACE_ABOVE 8
#define RESHUFFLE_HOLD_MS 1500 // hold Up this long to reshuffle

// Persistent storage keys. STORAGE_VERSION tells which layout the stored data has: increase it
// whenever the Puzzle struct changes, so data written by an older app version is discarded.
#define STORAGE_VERSION_KEY 0
#define PUZZLE_KEY 1
#define STORAGE_VERSION 1

static Window *s_window;
static Layer *s_board_layer;
static Puzzle s_puzzle;

static void prv_board_update_proc(Layer *layer, GContext *ctx)
{
    GRect bounds = layer_get_bounds(layer);
    int w = bounds.size.w;
    int h = bounds.size.h;

    // Largest square that fits. On round screens that is the square inscribed in the circle: its
    // diagonal is the diameter w, so its side is w * cos(45°). cos_lookup() returns the cosine
    // scaled by TRIG_MAX_RATIO, hence the division.
    int side = PBL_IF_ROUND_ELSE(w * cos_lookup(DEG_TO_TRIGANGLE(45)) / TRIG_MAX_RATIO, (w < h ? w : h) - 2 * MARGIN);
    int n = s_puzzle.size;
    int n_fields = n * n;
    int tile = (side - (n - 1) * GAP) / n;
    side = n * tile + (n - 1) * GAP; // remove rounding leftovers
    int x0 = (w - side) / 2;
    int y0 = (h - side) / 2;

    GFont font = fonts_get_system_font(FONT_KEY_LECO_26_BOLD_NUMBERS_AM_PM); // digits only
    graphics_context_set_stroke_color(ctx, GColorBlack);
    graphics_context_set_text_color(ctx, GColorBlack);

    for (int i = 0; i < n_fields; i++)
    {
        if (s_puzzle.tile_on[i] == NO_TILE)
        {
            continue;
        }

        RowCol row_col = puzzle_field_to_row_col(&s_puzzle, i);
        GRect rect = GRect(x0 + row_col.col * (tile + GAP), y0 + row_col.row * (tile + GAP), tile, tile);

        graphics_context_set_fill_color(ctx, i == s_puzzle.selected ? GColorLightGray : GColorWhite);
        graphics_fill_rect(ctx, rect, 0, GCornerNone);
        graphics_draw_rect(ctx, rect);

        char text[4]; // any uint8_t value (max "255") + terminating '\0'
        snprintf(text, sizeof(text), "%d", s_puzzle.tile_on[i]);

        // Center the number vertically: measure the height of its text box, center the box, then move it
        // up by half the extra space the font leaves above the digits.
        GSize size = graphics_text_layout_get_content_size(
            text, font, rect, GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter
        );
        int text_y = rect.origin.y + (tile - size.h) / 2 - DIGITS_EXTRA_SPACE_ABOVE / 2;
        GRect text_rect = GRect(rect.origin.x, text_y, tile, size.h);
        graphics_draw_text(ctx, text, font, text_rect, GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
    }
}

// Starts a new game: a sorted board of the given size, then shuffled.
static void prv_start_new_game(uint8_t size)
{
    puzzle_generate_sorted(&s_puzzle, size);
    puzzle_shuffle(&s_puzzle, DEFAULT_N_SHUFFLE_MOVES);
}

static void prv_up_click_handler(ClickRecognizerRef recognizer, void *context)
{
    puzzle_select_next_tile_in_direction(&s_puzzle, COUNTERCLOCKWISE);
    layer_mark_dirty(s_board_layer);
}

static void prv_up_long_click_handler(ClickRecognizerRef recognizer, void *context)
{
    prv_start_new_game(s_puzzle.size);
    layer_mark_dirty(s_board_layer);
}

static void prv_select_click_handler(ClickRecognizerRef recognizer, void *context)
{
    puzzle_move_selected_tile(&s_puzzle);
    layer_mark_dirty(s_board_layer);
}

static void prv_down_click_handler(ClickRecognizerRef recognizer, void *context)
{
    puzzle_select_next_tile_in_direction(&s_puzzle, CLOCKWISE);
    layer_mark_dirty(s_board_layer);
}

static void prv_click_config_provider(void *context)
{
    // Up: a short press turns the selection counterclockwise. Holding it for RESHUFFLE_HOLD_MS
    // reshuffles as soon as that time is reached (no release handler). Because Up also has a long
    // click, the short press fires on release, not on press (SDK note on window_single_click_subscribe).
    window_single_click_subscribe(BUTTON_ID_UP, prv_up_click_handler);
    window_long_click_subscribe(BUTTON_ID_UP, RESHUFFLE_HOLD_MS, prv_up_long_click_handler, NULL);
    window_single_click_subscribe(BUTTON_ID_SELECT, prv_select_click_handler);
    window_single_click_subscribe(BUTTON_ID_DOWN, prv_down_click_handler);
}

static void prv_window_load(Window *window)
{
    Layer *window_layer = window_get_root_layer(window);
    s_board_layer = layer_create(layer_get_bounds(window_layer));
    layer_set_update_proc(s_board_layer, prv_board_update_proc);
    layer_add_child(window_layer, s_board_layer);
}

static void prv_window_unload(Window *window)
{
    layer_destroy(s_board_layer);
}

static void prv_init(void)
{
    // Seed rand() once per launch with the current time in milliseconds, so every launch shuffles
    // differently (seconds alone would repeat the shuffle when the app is opened twice in a second).
    // Later reshuffles continue the same random sequence, so they never repeat either.
    time_t seconds;
    uint16_t milliseconds;
    time_ms(&seconds, &milliseconds);
    srand((unsigned int)seconds * 1000u + milliseconds);

    // Resume the game saved on the last exit. Start a new one if there is none, or if the stored data
    // has another layout (version) or another size.
    bool is_restored = persist_read_int(STORAGE_VERSION_KEY) == STORAGE_VERSION &&
                       persist_read_data(PUZZLE_KEY, &s_puzzle, sizeof(Puzzle)) == sizeof(Puzzle);
    if (!is_restored)
    {
        // Start with the classic 15 puzzle. The size is a runtime value: starting a new game with
        // another size (PUZZLE_MIN_SIZE..PUZZLE_MAX_SIZE) changes the board while the app runs.
        uint8_t board_size = 4;
        prv_start_new_game(board_size);
    }

    // Keep the backlight on while the app is open (released in prv_deinit()).
    light_enable(true);

    s_window = window_create();
    window_set_background_color(s_window, GColorWhite);
    window_set_click_config_provider(s_window, prv_click_config_provider);
    WindowHandlers handlers = {
        .load = prv_window_load,
        .unload = prv_window_unload,
    };
    window_set_window_handlers(s_window, handlers);
    const bool animated = true;
    window_stack_push(s_window, animated);
}

static void prv_deinit(void)
{
    // Save the game on exit, as the storage guide recommends (writing on every move could cause pauses).
    persist_write_int(STORAGE_VERSION_KEY, STORAGE_VERSION);
    persist_write_data(PUZZLE_KEY, &s_puzzle, sizeof(Puzzle));

    // Give the backlight back to automatic control.
    light_enable(false);

    window_destroy(s_window);
}

int main(void)
{
    prv_init();
    app_event_loop();
    prv_deinit();
}
