/*
 * panel_options.c - tab bar, scrollable option area, command preview and
 * start bar of the main window. See panel_options.h.
 */
#include "ui/panel_options.h"

#include <stdio.h>

#include "model/options.h"
#include "raygui.h"
#include "ui/layout.h"
#include "ui/panel_option_list.h"
#include "ui/theme.h"
#include "ui/ui_math.h"
#include "ui/widgets.h"
#include "util/text.h"

#define PANEL_OPTIONS_TAB_BAR_HEIGHT 38.0f
#define PANEL_OPTIONS_SEARCH_ROW_HEIGHT 44.0f
#define PANEL_OPTIONS_SEARCH_WIDTH 220.0f
#define PANEL_OPTIONS_FIELD_HEIGHT 28.0f
#define PANEL_OPTIONS_BOTTOM_BAR_HEIGHT 64.0f
#define PANEL_OPTIONS_START_BUTTON_WIDTH 220.0f
#define PANEL_OPTIONS_START_BUTTON_HEIGHT 40.0f
#define PANEL_OPTIONS_INFO_LINE_HEIGHT 20.0f
#define PANEL_OPTIONS_TEXT_MAX 160
#define PANEL_OPTIONS_COMMAND_HEIGHT 48.0f
#define PANEL_OPTIONS_COPY_BUTTON_WIDTH 72.0f
#define PANEL_OPTIONS_COMMAND_PADDING 4.0f

/* Space left and right of each tab title: as much as fits, within limits. */
#define PANEL_OPTIONS_TAB_MIN_PADDING 6.0f
#define PANEL_OPTIONS_TAB_MAX_PADDING 14.0f
#define PANEL_OPTIONS_LINE_WIDTH 1.0f

static const TextStyle PANEL_OPTIONS_TAB_STYLE = {
    THEME_FONT_REGULAR, THEME_TEXT_SIZE_SMALL, THEME_COLOR_TEXT_TAB, TEXT_ALIGN_CENTER
};

static const TextStyle PANEL_OPTIONS_ACTIVE_TAB_STYLE = {
    THEME_FONT_SEMIBOLD, THEME_TEXT_SIZE_SMALL, THEME_COLOR_TEXT_STRONG, TEXT_ALIGN_CENTER
};

static const TextStyle PANEL_OPTIONS_PLACEHOLDER_STYLE = {
    THEME_FONT_REGULAR, THEME_TEXT_SIZE, THEME_COLOR_TEXT_DISABLED, TEXT_ALIGN_CENTER
};

static const TextStyle PANEL_OPTIONS_TARGET_STYLE = {
    THEME_FONT_REGULAR, THEME_TEXT_SIZE, THEME_COLOR_TEXT_LABEL, TEXT_ALIGN_LEFT
};

static const TextStyle PANEL_OPTIONS_STATUS_STYLE = {
    THEME_FONT_REGULAR, THEME_TEXT_SIZE_SMALL, THEME_COLOR_WARNING_HINT, TEXT_ALIGN_LEFT
};

static const TextStyle PANEL_OPTIONS_COMMAND_STYLE = {
    THEME_FONT_REGULAR, THEME_TEXT_SIZE_SMALL, THEME_COLOR_TEXT_PRIMARY, TEXT_ALIGN_LEFT
};

/* Width of all tab titles together, without padding. */
static float panel_options_titles_width(const UiContext *ui)
{
    float total_width = 0.0f;
    for (int tab_index = 0; tab_index < OPTION_TAB_COUNT; tab_index++) {
        total_width += widgets_measure_text(ui, options_tab_name((OptionTab)tab_index),
                                            &PANEL_OPTIONS_ACTIVE_TAB_STYLE);
    }
    return total_width;
}

static void panel_options_draw_tab(const UiContext *ui, Rectangle tab, const char *title,
                                   bool is_active)
{
    if (is_active) {
        /* The active tab has the body color and no bottom line, so it looks
         * joined to the option area below it. */
        DrawRectangleRec(tab, GetColor(THEME_COLOR_BODY));
        Rectangle left_line = { tab.x, tab.y, PANEL_OPTIONS_LINE_WIDTH, tab.height };
        Rectangle right_line = left_line;
        right_line.x = tab.x + tab.width - PANEL_OPTIONS_LINE_WIDTH;
        DrawRectangleRec(left_line, GetColor(THEME_COLOR_BORDER));
        DrawRectangleRec(right_line, GetColor(THEME_COLOR_BORDER));
        widgets_draw_text(ui, tab, title, &PANEL_OPTIONS_ACTIVE_TAB_STYLE);
        return;
    }
    if (ui_is_hovered(tab)) {
        Rectangle hover = tab;
        hover.height -= PANEL_OPTIONS_LINE_WIDTH;
        DrawRectangleRec(hover, GetColor(THEME_COLOR_SELECTED));
    }
    widgets_draw_text(ui, tab, title, &PANEL_OPTIONS_TAB_STYLE);
}

static void panel_options_draw_tabs(const UiContext *ui, Rectangle strip, MainScreenState *state)
{
    float titles_width = panel_options_titles_width(ui);
    float padding = (strip.width - titles_width) / (2.0f * (float)OPTION_TAB_COUNT);
    padding = ui_clamp(padding, PANEL_OPTIONS_TAB_MIN_PADDING, PANEL_OPTIONS_TAB_MAX_PADDING);

    /* Search results come from every tab, so no tab is shown as active then;
     * clicking a tab leaves the search and shows that tab. */
    bool is_searching = !text_is_empty(state->search_text);
    float tab_left = strip.x;
    for (int tab_index = 0; tab_index < OPTION_TAB_COUNT; tab_index++) {
        const char *title = options_tab_name((OptionTab)tab_index);
        float tab_width = widgets_measure_text(ui, title, &PANEL_OPTIONS_ACTIVE_TAB_STYLE)
                          + 2.0f * padding;
        Rectangle tab = { tab_left, strip.y, tab_width, strip.height };
        bool is_active = !is_searching && tab_index == (int)state->selected_tab;
        panel_options_draw_tab(ui, tab, title, is_active);
        if (ui_is_clicked(tab)) {
            state->selected_tab = (OptionTab)tab_index;
            state->search_text[0] = '\0';
        }
        tab_left += tab_width;
    }
}

static void panel_options_draw_search(UiContext *ui, Rectangle area, MainScreenState *state)
{
    Rectangle field_area = area;
    layout_cut_right(&field_area, LAYOUT_PADDING);
    Rectangle field_bounds = layout_cut_right(&field_area, PANEL_OPTIONS_SEARCH_WIDTH);
    field_bounds = layout_center(field_bounds, field_bounds.width, PANEL_OPTIONS_FIELD_HEIGHT);
    TextField search_field = {
        MAIN_WIDGET_SEARCH, state->search_text, (int)sizeof(state->search_text),
        "Search options" THEME_GLYPH_ELLIPSIS
    };
    widgets_text_field(ui, field_bounds, &search_field);
}

/* Centered text shown when the option area has nothing to list. */
static void panel_options_draw_empty_area(const UiContext *ui, Rectangle area,
                                          const OptionListRequest *request)
{
    if (text_is_empty(request->search_text)) {
        widgets_draw_text(ui, area, "Coming soon", &PANEL_OPTIONS_PLACEHOLDER_STYLE);
        return;
    }
    char text[PANEL_OPTIONS_TEXT_MAX];
    int written = snprintf(text, sizeof(text), "No options match \"%s\"", request->search_text);
    bool is_complete = written >= 0 && (size_t)written < sizeof(text);
    widgets_draw_text(ui, area, is_complete ? text : "No options match",
                      &PANEL_OPTIONS_PLACEHOLDER_STYLE);
}

static void panel_options_draw_option_area(UiContext *ui, Rectangle area,
                                           MainScreenState *state)
{
    OptionListRequest request = { state->selected_tab, state->search_text, state->options };
    if (state->options == NULL || panel_option_list_count(&request) == 0) {
        panel_options_draw_empty_area(ui, area, &request);
        return;
    }
    Rectangle view = layout_inset(area, LAYOUT_PADDING);
    /* The content height is measured while drawing, so scrolling uses the
     * value from the previous frame; the layout rarely changes between two
     * frames, so this is never visible. */
    widgets_update_scroll(view, state->options_content_height, &state->options_scroll);

    UiClipScope clip = ui_begin_clip(view);
    state->options_content_height = panel_option_list_draw(ui, view, state->options_scroll,
                                                           &request);
    ui_end_clip(clip);
    widgets_draw_scrollbar(view, state->options_content_height, state->options_scroll);
}

static void panel_options_draw_command(const UiContext *ui, Rectangle area,
                                       const MainScreenState *state,
                                       MainScreenActions *actions)
{
    /* Same side margins as the option boxes above; the box is centered
     * vertically and just tall enough for a button plus a thin padding. */
    layout_cut_left(&area, LAYOUT_PADDING);
    layout_cut_right(&area, LAYOUT_PADDING);
    float box_height = PANEL_OPTIONS_FIELD_HEIGHT + 2.0f * PANEL_OPTIONS_COMMAND_PADDING;
    Rectangle box = layout_center(area, area.width, box_height);
    widgets_draw_box(box, THEME_COLOR_TITLE_BAR, THEME_COLOR_BORDER);
    Rectangle inner = layout_inset(box, PANEL_OPTIONS_COMMAND_PADDING);
    Layout layout = layout_begin(inner, LAYOUT_SPACING);
    layout_row(&layout, inner.height);
    Rectangle copy_cell = layout_next_right(&layout, PANEL_OPTIONS_COPY_BUTTON_WIDTH);
    Rectangle text_area = layout_rest(&layout);

    /* A long command is cut at the box edge; Copy still copies all of it. */
    UiClipScope clip = ui_begin_clip(text_area);
    widgets_draw_text(ui, text_area, state->command_text, &PANEL_OPTIONS_COMMAND_STYLE);
    ui_end_clip(clip);
    actions->is_copy_command_clicked = widgets_button(copy_cell, "Copy", WIDGET_BUTTON_NORMAL);
}

static void panel_options_format_target(const MainScreenState *state, char *text,
                                        size_t text_size)
{
    int written = -1;
    int device_index = state->selected_device_index;
    if (device_index >= 0 && (size_t)device_index < state->device_count) {
        const DeviceRowView *device = &state->devices[device_index];
        written = snprintf(text, text_size, "Target: %s " THEME_GLYPH_MIDDLE_DOT " %s",
                           device->name, device->serial);
    } else {
        written = snprintf(text, text_size, "Target: no device selected");
    }
    if (written < 0 || (size_t)written >= text_size) {
        /* Too long to show in full: show nothing rather than a cut name. */
        text[0] = '\0';
    }
}

/* Target line, with the status message under it when there is one. */
static void panel_options_draw_info(const UiContext *ui, Rectangle area,
                                    const MainScreenState *state)
{
    char target_text[PANEL_OPTIONS_TEXT_MAX];
    panel_options_format_target(state, target_text, sizeof(target_text));
    if (text_is_empty(state->status_message)) {
        widgets_draw_text(ui, area, target_text, &PANEL_OPTIONS_TARGET_STYLE);
        return;
    }
    Rectangle target_line = layout_cut_top(&area, PANEL_OPTIONS_INFO_LINE_HEIGHT);
    widgets_draw_text(ui, target_line, target_text, &PANEL_OPTIONS_TARGET_STYLE);
    widgets_draw_text(ui, area, state->status_message, &PANEL_OPTIONS_STATUS_STYLE);
}

static void panel_options_draw_bottom_bar(const UiContext *ui, Rectangle bar,
                                          const MainScreenState *state,
                                          MainScreenActions *actions)
{
    Rectangle top_line = { bar.x, bar.y, bar.width, PANEL_OPTIONS_LINE_WIDTH };
    DrawRectangleRec(top_line, GetColor(THEME_COLOR_BORDER));

    Rectangle content = bar;
    layout_cut_left(&content, LAYOUT_PADDING);
    layout_cut_right(&content, LAYOUT_PADDING);
    content = layout_center(content, content.width, PANEL_OPTIONS_START_BUTTON_HEIGHT);
    Layout layout = layout_begin(content, LAYOUT_SPACING);
    layout_row(&layout, PANEL_OPTIONS_START_BUTTON_HEIGHT);
    Rectangle start_cell = layout_next_right(&layout, PANEL_OPTIONS_START_BUTTON_WIDTH);
    panel_options_draw_info(ui, layout_rest(&layout), state);

    /* Without a ready device there is nothing to start: raygui's disabled
     * state greys the button out and makes it ignore clicks. */
    if (!state->is_start_enabled) {
        GuiDisable();
    }
    const char *start_text = GuiIconText(ICON_PLAYER_PLAY, "Start mirroring");
    bool is_pressed = widgets_button(start_cell, start_text, WIDGET_BUTTON_ACCENT);
    GuiEnable();
    actions->is_start_clicked = is_pressed && state->is_start_enabled;
}

/* Puts the search field in the tab strip when the tabs still fit beside it
 * (with their smallest padding); otherwise it gets its own row below.
 * Returns the search area; 'tab_strip' and 'area' lose the space it takes. */
static Rectangle panel_options_place_search(const UiContext *ui, Rectangle *tab_strip,
                                            Rectangle *area)
{
    float tabs_min_width = panel_options_titles_width(ui)
                           + 2.0f * PANEL_OPTIONS_TAB_MIN_PADDING * (float)OPTION_TAB_COUNT;
    float search_area_width = PANEL_OPTIONS_SEARCH_WIDTH + 2.0f * LAYOUT_PADDING;
    if (tab_strip->width >= tabs_min_width + search_area_width) {
        return layout_cut_right(tab_strip, search_area_width);
    }
    return layout_cut_top(area, PANEL_OPTIONS_SEARCH_ROW_HEIGHT);
}

void panel_options_draw(UiContext *ui, Rectangle area, MainScreenState *state,
                        MainScreenActions *actions)
{
    if (ui == NULL || state == NULL || actions == NULL) {
        return;
    }
    Rectangle tab_strip = layout_cut_top(&area, PANEL_OPTIONS_TAB_BAR_HEIGHT);
    Rectangle bottom_bar = layout_cut_bottom(&area, PANEL_OPTIONS_BOTTOM_BAR_HEIGHT);
    widgets_draw_box(tab_strip, THEME_COLOR_SIDEBAR, THEME_COLOR_BORDER);
    Rectangle search_area = panel_options_place_search(ui, &tab_strip, &area);

    panel_options_draw_tabs(ui, tab_strip, state);
    panel_options_draw_search(ui, search_area, state);
    if (state->is_command_visible) {
        Rectangle command_area = layout_cut_bottom(&area, PANEL_OPTIONS_COMMAND_HEIGHT);
        panel_options_draw_command(ui, command_area, state, actions);
    }
    panel_options_draw_option_area(ui, area, state);
    panel_options_draw_bottom_bar(ui, bottom_bar, state, actions);
}
