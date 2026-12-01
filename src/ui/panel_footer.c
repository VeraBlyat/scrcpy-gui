/*
 * panel_footer.c - sessions panel and log panel of the footer.
 * See panel_footer.h.
 */
#include "ui/panel_footer.h"

#include <stdio.h>

#include "raygui.h"
#include "ui/layout.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#define PANEL_FOOTER_SESSIONS_WIDTH 380.0f
#define PANEL_FOOTER_HEADER_HEIGHT 28.0f
#define PANEL_FOOTER_LINE_WIDTH 1.0f
#define PANEL_FOOTER_TEXT_MAX 128

/* Session card. */
#define PANEL_FOOTER_CARD_HEIGHT 60.0f
#define PANEL_FOOTER_CARD_PADDING 10.0f
#define PANEL_FOOTER_NAME_HEIGHT 20.0f
#define PANEL_FOOTER_BUTTON_HEIGHT 28.0f
#define PANEL_FOOTER_RESTART_WIDTH 84.0f
#define PANEL_FOOTER_STOP_WIDTH 72.0f
#define PANEL_FOOTER_CLEAR_WIDTH 72.0f

/* Log view. */
#define PANEL_FOOTER_LOG_TEXT_PADDING 8.0f
/* Below this distance from the end, the log counts as "at the bottom" and
 * keeps following new lines. */
#define PANEL_FOOTER_FOLLOW_TOLERANCE 1.0f

static const TextStyle PANEL_FOOTER_HEADING_STYLE = {
    THEME_FONT_SEMIBOLD, THEME_TEXT_SIZE_SMALL, THEME_COLOR_TEXT_SECONDARY, TEXT_ALIGN_LEFT
};

static const TextStyle PANEL_FOOTER_NAME_STYLE = {
    THEME_FONT_SEMIBOLD, THEME_TEXT_SIZE, THEME_COLOR_TEXT_PRIMARY, TEXT_ALIGN_LEFT
};

static const TextStyle PANEL_FOOTER_RUNNING_STYLE = {
    THEME_FONT_REGULAR, THEME_TEXT_SIZE_SMALL, THEME_COLOR_ACCENT, TEXT_ALIGN_LEFT
};

static const TextStyle PANEL_FOOTER_STOPPED_STYLE = {
    THEME_FONT_REGULAR, THEME_TEXT_SIZE_SMALL, THEME_COLOR_TEXT_SECONDARY, TEXT_ALIGN_LEFT
};

static const TextStyle PANEL_FOOTER_EMPTY_STYLE = {
    THEME_FONT_REGULAR, THEME_TEXT_SIZE_SMALL, THEME_COLOR_TEXT_DISABLED, TEXT_ALIGN_LEFT
};

static void panel_footer_draw_status(const UiContext *ui, Rectangle line,
                                     const SessionView *session)
{
    if (session->is_running) {
        MarkedText running = { WIDGET_MARKER_FILLED, session->status_text };
        widgets_draw_marked_text(ui, line, &running, &PANEL_FOOTER_RUNNING_STYLE);
        return;
    }
    MarkedText finished = { WIDGET_MARKER_EMPTY, session->status_text };
    widgets_draw_marked_text(ui, line, &finished, &PANEL_FOOTER_STOPPED_STYLE);
}

/* Which buttons of a session card were clicked this frame. */
typedef struct SessionCardClicks {
    bool is_restart_clicked;
    bool is_stop_clicked;
    bool is_remove_clicked;
} SessionCardClicks;

/* Restart only works on a finished session, so it is greyed out (raygui's
 * disabled state) while scrcpy runs. A finished session offers Remove in
 * place of Stop. */
static SessionCardClicks panel_footer_draw_session_buttons(Rectangle restart_cell,
                                                           Rectangle stop_cell,
                                                           bool is_running)
{
    SessionCardClicks clicks = { 0 };
    if (is_running) {
        GuiDisable();
    }
    clicks.is_restart_clicked = widgets_button(restart_cell, "Restart", WIDGET_BUTTON_NORMAL)
                                && !is_running;
    GuiEnable();
    if (is_running) {
        clicks.is_stop_clicked = widgets_button(stop_cell, "Stop", WIDGET_BUTTON_STOP);
    } else {
        clicks.is_remove_clicked = widgets_button(stop_cell, "Remove", WIDGET_BUTTON_NORMAL);
    }
    return clicks;
}

static SessionCardClicks panel_footer_draw_session(const UiContext *ui, Rectangle card,
                                                   const SessionView *session)
{
    widgets_draw_box(card, THEME_COLOR_PANEL, THEME_COLOR_BORDER);
    Rectangle inner = layout_inset(card, PANEL_FOOTER_CARD_PADDING);
    Layout layout = layout_begin(inner, LAYOUT_SPACING);
    layout_row(&layout, inner.height);
    Rectangle stop_cell = layout_next_right(&layout, PANEL_FOOTER_STOP_WIDTH);
    Rectangle restart_cell = layout_next_right(&layout, PANEL_FOOTER_RESTART_WIDTH);
    Rectangle text_area = layout_rest(&layout);

    Rectangle name_line = layout_cut_top(&text_area, PANEL_FOOTER_NAME_HEIGHT);
    widgets_draw_text(ui, name_line, session->device_name, &PANEL_FOOTER_NAME_STYLE);
    panel_footer_draw_status(ui, text_area, session);

    stop_cell = layout_center(stop_cell, stop_cell.width, PANEL_FOOTER_BUTTON_HEIGHT);
    restart_cell = layout_center(restart_cell, restart_cell.width, PANEL_FOOTER_BUTTON_HEIGHT);
    return panel_footer_draw_session_buttons(restart_cell, stop_cell, session->is_running);
}

/* How many session cards to draw (never more than the view array holds). */
static int panel_footer_shown_count(const MainScreenState *state)
{
    size_t shown_count = state->session_count;
    if (shown_count > MAIN_VIEW_MAX_SESSIONS) {
        shown_count = MAIN_VIEW_MAX_SESSIONS;
    }
    /* Safe cast: shown_count is at most MAIN_VIEW_MAX_SESSIONS. */
    return (int)shown_count;
}

static void panel_footer_draw_session_list(const UiContext *ui, Rectangle area,
                                           const MainScreenState *state,
                                           MainScreenActions *actions)
{
    if (state->session_count == 0) {
        widgets_draw_text(ui, layout_cut_top(&area, PANEL_FOOTER_HEADER_HEIGHT),
                          "No running sessions", &PANEL_FOOTER_EMPTY_STYLE);
        return;
    }
    UiClipScope clip = ui_begin_clip(area);
    int session_count = panel_footer_shown_count(state);
    for (int session_index = 0; session_index < session_count; session_index++) {
        Rectangle card = layout_cut_top(&area, PANEL_FOOTER_CARD_HEIGHT);
        layout_cut_top(&area, LAYOUT_SPACING);
        const SessionView *session = &state->sessions[session_index];
        SessionCardClicks clicks = panel_footer_draw_session(ui, card, session);
        if (clicks.is_restart_clicked) {
            actions->restart_session_index = session->source_index;
        }
        if (clicks.is_stop_clicked) {
            actions->stop_session_index = session->source_index;
        }
        if (clicks.is_remove_clicked) {
            actions->remove_session_index = session->source_index;
        }
    }
    ui_end_clip(clip);
}

static void panel_footer_draw_sessions(const UiContext *ui, Rectangle area,
                                       const MainScreenState *state,
                                       MainScreenActions *actions)
{
    Rectangle content = layout_inset(area, LAYOUT_PADDING);
    Rectangle header = layout_cut_top(&content, PANEL_FOOTER_HEADER_HEIGHT);
    widgets_draw_text(ui, header, "SESSIONS", &PANEL_FOOTER_HEADING_STYLE);
    layout_cut_top(&content, LAYOUT_SPACING);
    panel_footer_draw_session_list(ui, content, state, actions);
}

static void panel_footer_draw_log_header(const UiContext *ui, Rectangle header,
                                         const MainScreenState *state,
                                         MainScreenActions *actions)
{
    Layout layout = layout_begin(header, LAYOUT_SPACING);
    layout_row(&layout, header.height);
    Rectangle clear_cell = layout_next_right(&layout, PANEL_FOOTER_CLEAR_WIDTH);

    const char *device_name = (state->log_device_name != NULL) ? state->log_device_name : "";
    char title[PANEL_FOOTER_TEXT_MAX];
    int written = snprintf(title, sizeof(title), "LOG " THEME_GLYPH_MIDDLE_DOT " %s",
                           device_name);
    bool is_complete = written >= 0 && (size_t)written < sizeof(title);
    bool has_device = device_name[0] != '\0';
    const char *shown_title = (is_complete && has_device) ? title : "LOG";
    widgets_draw_text(ui, layout_rest(&layout), shown_title, &PANEL_FOOTER_HEADING_STYLE);

    actions->is_clear_log_clicked = widgets_button(clear_cell, "Clear", WIDGET_BUTTON_NORMAL);
}

static void panel_footer_draw_log_text(const UiContext *ui, Rectangle view,
                                       MainScreenState *state)
{
    const char *log_text = (state->log_text != NULL) ? state->log_text : "";
    Font font = theme_font(ui->theme, THEME_FONT_REGULAR);
    float text_height = MeasureTextEx(font, log_text, THEME_TEXT_SIZE_SMALL,
                                      THEME_TEXT_SPACING).y;
    float content_height = text_height + 2.0f * PANEL_FOOTER_LOG_TEXT_PADDING;
    float max_scroll = (content_height > view.height) ? content_height - view.height : 0.0f;

    /* Follow new output while the user has not scrolled up to read older lines. */
    if (state->is_log_following) {
        state->log_scroll = max_scroll;
    }
    widgets_update_scroll(view, content_height, &state->log_scroll);
    state->is_log_following = state->log_scroll >= max_scroll - PANEL_FOOTER_FOLLOW_TOLERANCE;

    UiClipScope clip = ui_begin_clip(view);
    Vector2 position = {
        view.x + PANEL_FOOTER_LOG_TEXT_PADDING,
        view.y + PANEL_FOOTER_LOG_TEXT_PADDING - state->log_scroll,
    };
    DrawTextEx(font, log_text, position, THEME_TEXT_SIZE_SMALL, THEME_TEXT_SPACING,
               GetColor(THEME_COLOR_TEXT_SECONDARY));
    ui_end_clip(clip);
    widgets_draw_scrollbar(view, content_height, state->log_scroll);
}

static void panel_footer_draw_log(const UiContext *ui, Rectangle area,
                                  MainScreenState *state, MainScreenActions *actions)
{
    Rectangle content = layout_inset(area, LAYOUT_PADDING);
    Rectangle header = layout_cut_top(&content, PANEL_FOOTER_HEADER_HEIGHT);
    panel_footer_draw_log_header(ui, header, state, actions);
    layout_cut_top(&content, LAYOUT_SPACING);

    widgets_draw_box(content, THEME_COLOR_TITLE_BAR, THEME_COLOR_BORDER);
    panel_footer_draw_log_text(ui, content, state);
}

void panel_footer_draw(UiContext *ui, Rectangle area, MainScreenState *state,
                       MainScreenActions *actions)
{
    if (ui == NULL || state == NULL || actions == NULL) {
        return;
    }
    widgets_draw_box(area, THEME_COLOR_FOOTER, THEME_COLOR_BORDER);
    Rectangle sessions_area = layout_cut_left(&area, PANEL_FOOTER_SESSIONS_WIDTH);
    Rectangle divider = layout_cut_left(&area, PANEL_FOOTER_LINE_WIDTH);
    DrawRectangleRec(divider, GetColor(THEME_COLOR_BORDER));

    panel_footer_draw_sessions(ui, sessions_area, state, actions);
    panel_footer_draw_log(ui, area, state, actions);
}
