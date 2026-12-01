/*
 * screen_main.c - builds the main window frame (top bar, sidebar, main area,
 * footer) and lets each panel draw its part. See screen_main.h.
 */
#include "ui/screen_main.h"

#include "raygui.h"
#include "ui/layout.h"
#include "ui/panel_devices.h"
#include "ui/panel_footer.h"
#include "ui/panel_options.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#define SCREEN_MAIN_TOP_BAR_HEIGHT 44.0f
#define SCREEN_MAIN_SIDEBAR_WIDTH 260.0f
/* The footer takes about a quarter of the window height, within limits that
 * keep one session card and a few log lines visible. */
#define SCREEN_MAIN_FOOTER_HEIGHT_RATIO 0.26f
#define SCREEN_MAIN_FOOTER_MIN_HEIGHT 150.0f
#define SCREEN_MAIN_FOOTER_MAX_HEIGHT 220.0f
#define SCREEN_MAIN_BUTTON_HEIGHT 28.0f
#define SCREEN_MAIN_CONFIG_BUTTON_WIDTH 160.0f
#define SCREEN_MAIN_TITLE_WIDTH 200.0f

static const TextStyle SCREEN_MAIN_TITLE_STYLE = {
    THEME_FONT_SEMIBOLD, THEME_TEXT_SIZE_TITLE, THEME_COLOR_TEXT_STRONG, TEXT_ALIGN_LEFT
};

void screen_main_init(MainScreenState *state, OptionSet *options)
{
    if (state == NULL) {
        return;
    }
    *state = (MainScreenState){ 0 };
    state->selected_device_index = MAIN_VIEW_NO_INDEX;
    state->log_text = "";
    state->log_device_name = "";
    state->status_message = "";
    state->options = options;
    state->selected_tab = OPTION_TAB_VIDEO;
    state->is_log_following = true;
}

static float screen_main_footer_height(float window_height)
{
    float height = window_height * SCREEN_MAIN_FOOTER_HEIGHT_RATIO;
    if (height < SCREEN_MAIN_FOOTER_MIN_HEIGHT) {
        return SCREEN_MAIN_FOOTER_MIN_HEIGHT;
    }
    if (height > SCREEN_MAIN_FOOTER_MAX_HEIGHT) {
        return SCREEN_MAIN_FOOTER_MAX_HEIGHT;
    }
    return height;
}

static void screen_main_reset_actions(MainScreenActions *actions)
{
    *actions = (MainScreenActions){ 0 };
    actions->selected_device_index = MAIN_VIEW_NO_INDEX;
    actions->restart_session_index = MAIN_VIEW_NO_INDEX;
    actions->stop_session_index = MAIN_VIEW_NO_INDEX;
    actions->remove_session_index = MAIN_VIEW_NO_INDEX;
}

static void screen_main_draw_top_bar(const UiContext *ui, Rectangle bar,
                                     MainScreenActions *actions)
{
    widgets_draw_box(bar, THEME_COLOR_TITLE_BAR, THEME_COLOR_BORDER);

    /* Same side padding as the panels below, so the title lines up with the
     * sidebar content; the single row is centered vertically in the bar. */
    Rectangle content = bar;
    layout_cut_left(&content, LAYOUT_PADDING);
    layout_cut_right(&content, LAYOUT_PADDING);
    content = layout_center(content, content.width, SCREEN_MAIN_BUTTON_HEIGHT);
    Layout layout = layout_begin(content, LAYOUT_SPACING);
    layout_row(&layout, SCREEN_MAIN_BUTTON_HEIGHT);
    Rectangle title_cell = layout_next(&layout, SCREEN_MAIN_TITLE_WIDTH);
    widgets_draw_text(ui, title_cell, "scrcpy-gui", &SCREEN_MAIN_TITLE_STYLE);
    /* The Configuration button returns with the Configuration screen; a
     * button that does nothing would only confuse the user. */
    (void)actions;
}

void screen_main_draw(UiContext *ui, MainScreenState *state, MainScreenActions *actions)
{
    if (ui == NULL || state == NULL || actions == NULL) {
        return;
    }
    screen_main_reset_actions(actions);

    Rectangle window = { 0.0f, 0.0f, (float)GetScreenWidth(), (float)GetScreenHeight() };
    DrawRectangleRec(window, GetColor(THEME_COLOR_BODY));

    /* Cut the fixed strips first; the main area is whatever is left, so it
     * grows and shrinks with the window. */
    Rectangle top_bar = layout_cut_top(&window, SCREEN_MAIN_TOP_BAR_HEIGHT);
    Rectangle footer = layout_cut_bottom(&window, screen_main_footer_height(window.height));
    Rectangle sidebar = layout_cut_left(&window, SCREEN_MAIN_SIDEBAR_WIDTH);

    screen_main_draw_top_bar(ui, top_bar, actions);
    panel_devices_draw(ui, sidebar, state, actions);
    panel_options_draw(ui, window, state, actions);
    panel_footer_draw(ui, footer, state, actions);
}
