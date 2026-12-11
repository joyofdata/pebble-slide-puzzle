// SPDX-License-Identifier: GPL-3.0-or-later
#include "puzzle.h"
#include "trophy.h"
#include <pebble.h>

#define MARGIN 4 // space between board and screen edge (rectangular screens)
#define GAP 2    // space between tiles

// Colors (see the color names in the Pebble docs). Keep TILE_COLOR light, so the black text stays readable.
#define BACKGROUND_COLOR GColorBrass    // window background
#define TILE_COLOR GColorPastelYellow   // fill of an unselected tile
#define SELECTED_TILE_COLOR GColorRajah // fill of the selected tile (only in BUTTON_MODE)
#define LINE_AND_TEXT_COLOR GColorBlack // tile borders, tile numbers and the move counter

// Rectangular screens: the board sits this many px above the vertical center, which gives the move counter
// below it more room. Round screens: the board stays centered.
#define RECT_BOARD_SHIFT_UP 8

// The text box of FONT_KEY_LECO_26_BOLD_NUMBERS_AM_PM has 8 px more empty space above the digits than
// below them (measured in the emery and gabbro emulators; the SDK has no glyph metrics API).
#define DIGITS_EXTRA_SPACE_ABOVE 8
// Move counter: space between "#" and the digits, and the extra empty space above the glyphs in the text box of
// each font (measured in the emulators, like DIGITS_EXTRA_SPACE_ABOVE).
#define COUNTER_HASH_GAP 1
#define COUNTER_DIGITS_EXTRA_SPACE_ABOVE 4
#define COUNTER_HASH_EXTRA_SPACE_ABOVE 0
#define RESHUFFLE_HOLD_MS 1500 // hold Up this long to reshuffle

// Persistent storage keys. STORAGE_VERSION tells which layout the stored data has: increase it
// whenever the Puzzle struct changes, so data written by an older app version is discarded.
#define STORAGE_VERSION_KEY 0
#define PUZZLE_KEY 1
#define STORAGE_VERSION 2 // 2: Puzzle.n_moves added

#define NO_FIELD -1 // prv_field_at_point(): the point is on no field

// How the player moves tiles. BUTTON_MODE: the selected tile is highlighted and the buttons act on
// it. SCREEN_MODE (after a touch moved a tile: tap or swipe): no highlight, because the selection
// does not matter. Not persisted: the app always starts in BUTTON_MODE.
typedef enum
{
    BUTTON_MODE,
    SCREEN_MODE
} InputMode;

// Where the board is drawn (all in pixels). Drawing and tap hit-testing both use it, so a tap
// always hits the tile drawn at that point. Board and tiles are square, so a width is also a height.
typedef struct
{
    int x0;          // left edge of the board
    int y0;          // top edge of the board
    int tile_width;  // width of one tile
    int board_width; // width of the whole board: all tiles and the gaps between them
} BoardGeometry;

static Window *s_window;
static Layer *s_board_layer;
static Puzzle s_puzzle;
static InputMode s_input_mode = BUTTON_MODE;

// Computes where the board goes inside the given layer bounds.
static BoardGeometry prv_board_geometry_for_bounds(GRect bounds)
{
    int w = bounds.size.w;
    int h = bounds.size.h;

    // Largest square that fits. On round screens that is the square inscribed in the circle: its
    // diagonal is the diameter w, so its width is w * cos(45°). cos_lookup() returns the cosine
    // scaled by TRIG_MAX_RATIO, hence the division.
    int max_available_width =
        PBL_IF_ROUND_ELSE(w * cos_lookup(DEG_TO_TRIGANGLE(45)) / TRIG_MAX_RATIO, (w < h ? w : h) - 2 * MARGIN);

    // A row has n tiles and n - 1 gaps: board_width = n * tile_width + (n - 1) * GAP. Solved for
    // tile_width, with the integer division rounding down, so the board never exceeds the available
    // width. Rounding down leaves a few pixels unused, so board_width can be smaller than
    // max_available_width. The board is centered with its real width.
    int n = s_puzzle.size;
    int tile_width = (max_available_width - (n - 1) * GAP) / n;
    int board_width = n * tile_width + (n - 1) * GAP;

    BoardGeometry geometry = {
        .x0 = (w - board_width) / 2,
        .y0 = (h - board_width) / 2 - PBL_IF_ROUND_ELSE(0, RECT_BOARD_SHIFT_UP),
        .tile_width = tile_width,
        .board_width = board_width,
    };
    return geometry;
}

// Returns the index of the field at `point` (board layer coordinates), or NO_FIELD if the point is
// outside the board. A point in the gap between two tiles counts for the tile on its left or above
// it: simpler, and it makes the tap target slightly larger.
static int prv_field_at_point(GPoint point)
{
    BoardGeometry geometry = prv_board_geometry_for_bounds(layer_get_bounds(s_board_layer));
    int x = point.x - geometry.x0;
    int y = point.y - geometry.y0;
    if (x < 0 || x >= geometry.board_width || y < 0 || y >= geometry.board_width)
    {
        return NO_FIELD;
    }

    RowCol row_col = {
        .row = y / (geometry.tile_width + GAP),
        .col = x / (geometry.tile_width + GAP),
    };
    return puzzle_row_col_to_field(&s_puzzle, row_col);
}

// Draws "#NNN" (move count, at least 3 digits with leading zeros) centered in the space between the bottom
// of the board and the bottom of the screen. The digits use a font with fixed-width digits (the SDK has no
// monospace font), so the text does not change width while counting. That font has no "#", which is drawn
// in a second font next to the digits.
static void prv_draw_move_counter(GContext *ctx, GRect bounds, BoardGeometry geometry)
{
    char digits[sizeof("4294967295")]; // longest count: the largest uint32_t, plus the terminating '\0'
    snprintf(digits, sizeof(digits), "%03lu", (unsigned long)s_puzzle.n_moves);

    // On round screens this space narrows towards the bottom, so the text uses the board's width only.
    int space_top = geometry.y0 + geometry.board_width;
    GRect space = GRect(geometry.x0, space_top, geometry.board_width, bounds.size.h - space_top);

    GFont hash_font = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
    GFont digits_font = fonts_get_system_font(FONT_KEY_LECO_20_BOLD_NUMBERS);
    GSize hash_size = graphics_text_layout_get_content_size(
        "#", hash_font, space, GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft
    );
    GSize digits_size = graphics_text_layout_get_content_size(
        digits, digits_font, space, GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft
    );

    // Center "#" and the digits together, and vertically center the digits (the font leaves extra space
    // above them, like on the tiles). "#" gets the same vertical center.
    int x = space.origin.x + (space.size.w - hash_size.w - COUNTER_HASH_GAP - digits_size.w) / 2;
    int digits_y = space.origin.y + (space.size.h - digits_size.h) / 2 - COUNTER_DIGITS_EXTRA_SPACE_ABOVE / 2;
    int hash_y = space.origin.y + (space.size.h - hash_size.h) / 2 - COUNTER_HASH_EXTRA_SPACE_ABOVE / 2;
    GRect hash_rect = GRect(x, hash_y, hash_size.w, hash_size.h);
    GRect digits_rect = GRect(x + hash_size.w + COUNTER_HASH_GAP, digits_y, digits_size.w, digits_size.h);
    graphics_draw_text(ctx, "#", hash_font, hash_rect, GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
    graphics_draw_text(
        ctx, digits, digits_font, digits_rect, GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL
    );
}

static void prv_board_update_proc(Layer *layer, GContext *ctx)
{
    BoardGeometry geometry = prv_board_geometry_for_bounds(layer_get_bounds(layer));
    int x0 = geometry.x0;
    int y0 = geometry.y0;
    int tile_width = geometry.tile_width;
    int n_fields = s_puzzle.size * s_puzzle.size;

    GFont font = fonts_get_system_font(FONT_KEY_LECO_26_BOLD_NUMBERS_AM_PM); // digits only
    graphics_context_set_stroke_color(ctx, LINE_AND_TEXT_COLOR);
    graphics_context_set_text_color(ctx, LINE_AND_TEXT_COLOR);

    for (int i = 0; i < n_fields; i++)
    {
        if (s_puzzle.tile_on[i] == NO_TILE)
        {
            continue;
        }

        RowCol row_col = puzzle_field_to_row_col(&s_puzzle, i);
        GRect rect =
            GRect(x0 + row_col.col * (tile_width + GAP), y0 + row_col.row * (tile_width + GAP), tile_width, tile_width);

        bool is_highlighted = i == s_puzzle.selected && s_input_mode == BUTTON_MODE && !puzzle_is_solved(&s_puzzle);
        graphics_context_set_fill_color(ctx, is_highlighted ? SELECTED_TILE_COLOR : TILE_COLOR);
        graphics_fill_rect(ctx, rect, 0, GCornerNone);
        graphics_draw_rect(ctx, rect);

        char text[4]; // any uint8_t value (max "255") + terminating '\0'
        snprintf(text, sizeof(text), "%d", s_puzzle.tile_on[i]);

        // Center the number vertically: measure the height of its text box, center the box, then move it
        // up by half the extra space the font leaves above the digits.
        GSize size = graphics_text_layout_get_content_size(
            text, font, rect, GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter
        );
        int text_y = rect.origin.y + (tile_width - size.h) / 2 - DIGITS_EXTRA_SPACE_ABOVE / 2;
        GRect text_rect = GRect(rect.origin.x, text_y, tile_width, size.h);
        graphics_draw_text(ctx, text, font, text_rect, GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
    }

    prv_draw_move_counter(ctx, layer_get_bounds(layer), geometry);
    if (puzzle_is_solved(&s_puzzle))
    {
        GRect board = GRect(geometry.x0, geometry.y0, geometry.board_width, geometry.board_width);
        trophy_draw(ctx, board, LINE_AND_TEXT_COLOR);
    }
}

// Starts a new game: a sorted board of the given size, then shuffled. Shuffling again in the (very
// unlikely) case that the shuffle led back to the solved board, so a game never starts solved.
static void prv_start_new_game(uint8_t size)
{
    do
    {
        puzzle_generate_sorted(&s_puzzle, size);
        puzzle_shuffle(&s_puzzle, DEFAULT_N_SHUFFLE_MOVES);
    } while (puzzle_is_solved(&s_puzzle));
}

// Call after every move: if that move solved the puzzle, the watch vibrates twice. The trophy needs no
// call: the board layer draws it whenever the board is solved.
static void prv_vibrate_if_solved(void)
{
    if (puzzle_is_solved(&s_puzzle))
    {
        vibes_double_pulse();
    }
}

static void prv_up_click_handler(ClickRecognizerRef recognizer, void *context)
{
    // A solved board is locked until a new game (long press Up).
    if (puzzle_is_solved(&s_puzzle))
    {
        return;
    }

    // In SCREEN_MODE the first press only switches back to BUTTON_MODE, which shows the highlight.
    if (s_input_mode == SCREEN_MODE)
    {
        s_input_mode = BUTTON_MODE;
    }
    else
    {
        puzzle_select_next_tile_in_direction(&s_puzzle, COUNTERCLOCKWISE);
    }
    layer_mark_dirty(s_board_layer);
}

static void prv_up_long_click_handler(ClickRecognizerRef recognizer, void *context)
{
    s_input_mode = BUTTON_MODE;
    prv_start_new_game(s_puzzle.size);
    layer_mark_dirty(s_board_layer);
}

static void prv_select_click_handler(ClickRecognizerRef recognizer, void *context)
{
    // A solved board is locked until a new game (long press Up).
    if (puzzle_is_solved(&s_puzzle))
    {
        return;
    }

    // In SCREEN_MODE the first press only switches back to BUTTON_MODE, which shows the highlight.
    if (s_input_mode == SCREEN_MODE)
    {
        s_input_mode = BUTTON_MODE;
    }
    else
    {
        puzzle_move_selected_tile(&s_puzzle);
        prv_vibrate_if_solved();
    }
    layer_mark_dirty(s_board_layer);
}

static void prv_down_click_handler(ClickRecognizerRef recognizer, void *context)
{
    // A solved board is locked until a new game (long press Up).
    if (puzzle_is_solved(&s_puzzle))
    {
        return;
    }

    // In SCREEN_MODE the first press only switches back to BUTTON_MODE, which shows the highlight.
    if (s_input_mode == SCREEN_MODE)
    {
        s_input_mode = BUTTON_MODE;
    }
    else
    {
        puzzle_select_next_tile_in_direction(&s_puzzle, CLOCKWISE);
    }
    layer_mark_dirty(s_board_layer);
}

// A swipe moves the tile that can move in the swiped direction (see puzzle_move_tile_in_direction()).
// A swipe with no such tile does nothing at all: no move, no mode switch, no feedback.
static void prv_swipe_handler(const Recognizer *recognizer, RecognizerEvent event)
{
    // A solved board is locked until a new game (long press Up).
    if (event != RecognizerEvent_Completed || puzzle_is_solved(&s_puzzle))
    {
        return;
    }

    Direction dir;
    switch (swipe_recognizer_get_direction(recognizer))
    {
    case SwipeDirection_Up:
        dir = DIR_UP;
        break;
    case SwipeDirection_Right:
        dir = DIR_RIGHT;
        break;
    case SwipeDirection_Down:
        dir = DIR_DOWN;
        break;
    case SwipeDirection_Left:
        dir = DIR_LEFT;
        break;
    default:
        return;
    }

    if (puzzle_move_tile_in_direction(&s_puzzle, dir))
    {
        prv_vibrate_if_solved();
        s_input_mode = SCREEN_MODE;
        layer_mark_dirty(s_board_layer);
    }
}

// A tap on a tile next to the empty field moves that tile into the empty field (see
// puzzle_move_tile_on_field()). Any other tap (the empty field, a tile further away, or outside the
// board) does nothing at all: no move, no mode switch, no feedback.
static void prv_tap_handler(const Recognizer *recognizer, RecognizerEvent event)
{
    // A solved board is locked until a new game (long press Up).
    if (event != RecognizerEvent_Completed || puzzle_is_solved(&s_puzzle))
    {
        return;
    }

    // The tap point is in screen coordinates. The board layer fills the whole window, which starts at
    // the top left corner of the screen, so these equal the board layer's coordinates.
    int field = prv_field_at_point(tap_recognizer_get_tap_point(recognizer));
    if (field != NO_FIELD && puzzle_move_tile_on_field(&s_puzzle, field))
    {
        prv_vibrate_if_solved();
        s_input_mode = SCREEN_MODE;
        layer_mark_dirty(s_board_layer);
    }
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

    // Swipes in all 4 directions, and taps. Both recognizers watch every touch at the same time, and
    // the first one to recognize its gesture wins. They can never both match: in the firmware a tap
    // fails once the finger moves more than 10 px, and a swipe needs at least 30 px.
    // Don't use recognizer_set_fail_after(tap, swipe) here: the tap would then receive touches only
    // after the swipe failed, which happens at liftoff, so it would miss the touchdown and never
    // complete (tested on the watch). The window owns the recognizers and destroys them on unload.
    // The system touch bridge is disabled so that this window receives the touches itself.
    uint8_t all_directions = SwipeDirection_Up | SwipeDirection_Right | SwipeDirection_Down | SwipeDirection_Left;
    Recognizer *swipe = swipe_recognizer_create(prv_swipe_handler, NULL, all_directions);
    Recognizer *tap = tap_recognizer_create(prv_tap_handler, NULL);
    window_attach_recognizer(window, swipe);
    window_attach_recognizer(window, tap);
    window_set_touch_bridge_disabled(window, true);
}

static void prv_window_unload(Window *window)
{
    layer_destroy(s_board_layer);
}

// Raw touch events are not needed: taps and swipes go through the recognizers. The subscription in
// prv_window_appear() exists only to keep the touch sensor on.
static void prv_ignore_raw_touch_event(const TouchEvent *event, void *context)
{
}

static void prv_window_appear(Window *window)
{
    // Keep the touch sensor on while the game is visible ("The touch sensor is enabled while subscribed",
    // SDK header). Without this subscription, taps and swipes sometimes did nothing for a few seconds
    // after a new game (about 2 of 5 times, tested on the watch): the recognizers alone don't seem to
    // keep the sensor awake.
    touch_service_subscribe(prv_ignore_raw_touch_event, NULL);
}

static void prv_window_disappear(Window *window)
{
    // Let the sensor turn off while the game is hidden (e.g. behind a notification) or closed.
    touch_service_unsubscribe();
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

    // Opt in to the system touch machinery. Third-party apps are opted out by default, and then the
    // window's swipe recognizer receives no touches at all (tested on the watch). The window itself
    // disables the touch bridge, so touches are not turned into button clicks.
    app_touch_navigation_enable(true);

    s_window = window_create();
    window_set_background_color(s_window, BACKGROUND_COLOR);
    window_set_click_config_provider(s_window, prv_click_config_provider);
    WindowHandlers handlers = {
        .load = prv_window_load,
        .appear = prv_window_appear,
        .disappear = prv_window_disappear,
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
