/*
 * panel_devices.c - device cards and Wi-Fi connection controls of the
 * sidebar. See panel_devices.h.
 */
#include "ui/panel_devices.h"

#include <stdio.h>

#include "raygui.h"
#include "ui/layout.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#define PANEL_DEVICES_HEADER_HEIGHT 28.0f
#define PANEL_DEVICES_ICON_BUTTON_SIZE 28.0f
#define PANEL_DEVICES_ROW_HEIGHT 28.0f
#define PANEL_DEVICES_LABEL_HEIGHT 20.0f
#define PANEL_DEVICES_CONNECT_BUTTON_WIDTH 84.0f
#define PANEL_DEVICES_SEPARATOR_HEIGHT 1.0f

/* Device card: padding, the gap between its lines, and the line heights. */
#define PANEL_DEVICES_CARD_PADDING 10.0f
#define PANEL_DEVICES_CARD_LINE_GAP 2.0f
#define PANEL_DEVICES_NAME_HEIGHT 20.0f
#define PANEL_DEVICES_INFO_HEIGHT 18.0f
#define PANEL_DEVICES_HINT_HEIGHT 32.0f
#define PANEL_DEVICES_SELECTED_OUTLINE_WIDTH 2.0f
#define PANEL_DEVICES_INFO_TEXT_MAX 128

/* Room for the Wi-Fi controls at the bottom: separator gap, label, two rows. */
#define PANEL_DEVICES_CONNECT_HEIGHT \
    (LAYOUT_PADDING + PANEL_DEVICES_LABEL_HEIGHT \
     + LAYOUT_SPACING + PANEL_DEVICES_ROW_HEIGHT)

#define PANEL_DEVICES_UNAUTHORIZED_HINT "Accept the USB debugging prompt on the phone"
#define PANEL_DEVICES_EMPTY_TEXT \
    "No devices found. Connect a phone with USB debugging on, then press refresh."

/* How each DeviceViewState is written on a card. */
typedef struct DeviceStateLook {
    MarkedText label;
    unsigned int color;
} DeviceStateLook;

static const DeviceStateLook PANEL_DEVICES_STATE_LOOKS[] = {
    [DEVICE_VIEW_READY] = { { WIDGET_MARKER_EMPTY, "ready" }, THEME_COLOR_TEXT_SECONDARY },
    [DEVICE_VIEW_RUNNING] = { { WIDGET_MARKER_FILLED, "running" }, THEME_COLOR_ACCENT },
    [DEVICE_VIEW_UNAUTHORIZED] = {
        { WIDGET_MARKER_NONE, "! unauthorized" }, THEME_COLOR_WARNING
    },
    [DEVICE_VIEW_OFFLINE] = { { WIDGET_MARKER_EMPTY, "offline" }, THEME_COLOR_TEXT_DISABLED },
};

static const TextStyle PANEL_DEVICES_HEADING_STYLE = {
    THEME_FONT_SEMIBOLD, THEME_TEXT_SIZE_SMALL, THEME_COLOR_TEXT_SECONDARY, TEXT_ALIGN_LEFT
};

static const TextStyle PANEL_DEVICES_NAME_STYLE = {
    THEME_FONT_SEMIBOLD, THEME_TEXT_SIZE, THEME_COLOR_TEXT_PRIMARY, TEXT_ALIGN_LEFT
};

static const TextStyle PANEL_DEVICES_SERIAL_STYLE = {
    THEME_FONT_REGULAR, THEME_TEXT_SIZE_SMALL, THEME_COLOR_TEXT_SECONDARY, TEXT_ALIGN_LEFT
};

static const TextStyle PANEL_DEVICES_HINT_STYLE = {
    THEME_FONT_REGULAR, THEME_TEXT_SIZE_SMALL, THEME_COLOR_WARNING_HINT, TEXT_ALIGN_LEFT
};

static const TextStyle PANEL_DEVICES_EMPTY_STYLE = {
    THEME_FONT_REGULAR, THEME_TEXT_SIZE_SMALL, THEME_COLOR_TEXT_SECONDARY, TEXT_ALIGN_LEFT
};

static const TextStyle PANEL_DEVICES_LABEL_STYLE = {
    THEME_FONT_REGULAR, THEME_TEXT_SIZE, THEME_COLOR_TEXT_LABEL, TEXT_ALIGN_LEFT
};

static float panel_devices_card_height(const DeviceRowView *device)
{
    float height = 2.0f * PANEL_DEVICES_CARD_PADDING + PANEL_DEVICES_NAME_HEIGHT
                   + 2.0f * (PANEL_DEVICES_CARD_LINE_GAP + PANEL_DEVICES_INFO_HEIGHT);
    if (device->state == DEVICE_VIEW_UNAUTHORIZED) {
        height += PANEL_DEVICES_CARD_LINE_GAP + PANEL_DEVICES_HINT_HEIGHT;
    }
    return height;
}

static void panel_devices_draw_state_line(const UiContext *ui, Rectangle line,
                                          DeviceViewState state)
{
    /* The state comes from the caller: never index the table out of range. */
    if (state < DEVICE_VIEW_READY || state >= DEVICE_VIEW_STATE_COUNT) {
        state = DEVICE_VIEW_READY;
    }
    TextStyle style = PANEL_DEVICES_SERIAL_STYLE;
    style.color = PANEL_DEVICES_STATE_LOOKS[state].color;
    widgets_draw_marked_text(ui, line, &PANEL_DEVICES_STATE_LOOKS[state].label, &style);
}

static void panel_devices_draw_serial_line(const UiContext *ui, Rectangle line,
                                           const DeviceRowView *device)
{
    const char *connection = (device->connection == DEVICE_VIEW_WIFI) ? "Wi-Fi" : "USB";
    char text[PANEL_DEVICES_INFO_TEXT_MAX];
    int written = snprintf(text, sizeof(text), "%s " THEME_GLYPH_MIDDLE_DOT " %s",
                           device->serial, connection);
    /* The serial alone is still useful if the combined text did not fit. */
    bool is_complete = written >= 0 && (size_t)written < sizeof(text);
    widgets_draw_text(ui, line, is_complete ? text : device->serial,
                      &PANEL_DEVICES_SERIAL_STYLE);
}

static void panel_devices_draw_card(const UiContext *ui, Rectangle card,
                                    const DeviceRowView *device, bool is_selected)
{
    unsigned int fill = ui_is_hovered(card) ? THEME_COLOR_SELECTED : THEME_COLOR_PANEL;
    widgets_draw_box(card, fill, THEME_COLOR_BORDER);
    if (is_selected) {
        DrawRectangleLinesEx(card, PANEL_DEVICES_SELECTED_OUTLINE_WIDTH,
                             GetColor(THEME_COLOR_ACCENT));
    }

    Rectangle inner = layout_inset(card, PANEL_DEVICES_CARD_PADDING);
    Layout layout = layout_begin(inner, PANEL_DEVICES_CARD_LINE_GAP);
    layout_row(&layout, PANEL_DEVICES_NAME_HEIGHT);
    widgets_draw_text(ui, layout_rest(&layout), device->name, &PANEL_DEVICES_NAME_STYLE);
    layout_row(&layout, PANEL_DEVICES_INFO_HEIGHT);
    panel_devices_draw_state_line(ui, layout_rest(&layout), device->state);
    layout_row(&layout, PANEL_DEVICES_INFO_HEIGHT);
    panel_devices_draw_serial_line(ui, layout_rest(&layout), device);
    if (device->state == DEVICE_VIEW_UNAUTHORIZED) {
        layout_row(&layout, PANEL_DEVICES_HINT_HEIGHT);
        widgets_draw_wrapped_text(ui, layout_rest(&layout), PANEL_DEVICES_UNAUTHORIZED_HINT,
                                  &PANEL_DEVICES_HINT_STYLE);
    }
}

static void panel_devices_draw_header(const UiContext *ui, Rectangle header,
                                      MainScreenActions *actions)
{
    Layout layout = layout_begin(header, LAYOUT_SPACING);
    layout_row(&layout, header.height);
    Rectangle refresh_cell = layout_next_right(&layout, PANEL_DEVICES_ICON_BUTTON_SIZE);
    widgets_draw_text(ui, layout_rest(&layout), "DEVICES", &PANEL_DEVICES_HEADING_STYLE);
    if (widgets_button(refresh_cell, GuiIconText(ICON_RESTART, NULL), WIDGET_BUTTON_NORMAL)) {
        actions->is_refresh_clicked = true;
    }
}

/* How many device cards to draw (never more than the view array holds). */
static int panel_devices_shown_count(const MainScreenState *state)
{
    size_t shown_count = state->device_count;
    if (shown_count > MAIN_VIEW_MAX_DEVICES) {
        shown_count = MAIN_VIEW_MAX_DEVICES;
    }
    /* Safe cast: shown_count is at most MAIN_VIEW_MAX_DEVICES. */
    return (int)shown_count;
}

static void panel_devices_draw_list(const UiContext *ui, Rectangle area,
                                    MainScreenState *state, MainScreenActions *actions)
{
    if (state->device_count == 0) {
        widgets_draw_wrapped_text(ui, area, PANEL_DEVICES_EMPTY_TEXT, &PANEL_DEVICES_EMPTY_STYLE);
        return;
    }
    /* In a short window the cards do not all fit: the list scrolls. */
    widgets_update_scroll(area, state->devices_content_height, &state->devices_scroll);
    UiClipScope clip = ui_begin_clip(area);
    float card_top = area.y - state->devices_scroll;
    int device_count = panel_devices_shown_count(state);
    for (int device_index = 0; device_index < device_count; device_index++) {
        const DeviceRowView *device = &state->devices[device_index];
        Rectangle card = { area.x, card_top, area.width, panel_devices_card_height(device) };
        bool is_selected = device_index == state->selected_device_index;
        panel_devices_draw_card(ui, card, device, is_selected);
        if (ui_is_clicked(card)) {
            state->selected_device_index = device_index;
            actions->selected_device_index = device_index;
        }
        card_top += card.height + LAYOUT_SPACING;
    }
    ui_end_clip(clip);
    state->devices_content_height = card_top + state->devices_scroll - area.y;
    widgets_draw_scrollbar(area, state->devices_content_height, state->devices_scroll);
}

static void panel_devices_draw_connect(UiContext *ui, Rectangle area,
                                       MainScreenState *state, MainScreenActions *actions)
{
    Rectangle separator = layout_cut_top(&area, PANEL_DEVICES_SEPARATOR_HEIGHT);
    DrawRectangleRec(separator, GetColor(THEME_COLOR_BORDER));
    layout_cut_top(&area, LAYOUT_PADDING - PANEL_DEVICES_SEPARATOR_HEIGHT);

    Layout layout = layout_begin(area, LAYOUT_SPACING);
    layout_row(&layout, PANEL_DEVICES_LABEL_HEIGHT);
    widgets_draw_text(ui, layout_rest(&layout), "Connect over Wi-Fi", &PANEL_DEVICES_LABEL_STYLE);

    layout_row(&layout, PANEL_DEVICES_ROW_HEIGHT);
    Rectangle connect_cell = layout_next_right(&layout, PANEL_DEVICES_CONNECT_BUTTON_WIDTH);
    TextField address_field = {
        MAIN_WIDGET_WIFI_ADDRESS, state->wifi_address, (int)sizeof(state->wifi_address),
        "192.168.1.x:5555"
    };
    bool is_submitted = widgets_text_field(ui, layout_rest(&layout), &address_field);
    bool is_connect_pressed = widgets_button(connect_cell, "Connect", WIDGET_BUTTON_NORMAL);
    actions->is_connect_clicked = is_submitted || is_connect_pressed;
    /* Pair and USB -> Wi-Fi are added here once they work; until then they
     * are not shown at all, rather than as buttons that do nothing. */
}

void panel_devices_draw(UiContext *ui, Rectangle area, MainScreenState *state,
                        MainScreenActions *actions)
{
    if (ui == NULL || state == NULL || actions == NULL) {
        return;
    }
    widgets_draw_box(area, THEME_COLOR_SIDEBAR, THEME_COLOR_BORDER);

    Rectangle content = layout_inset(area, LAYOUT_PADDING);
    Rectangle header = layout_cut_top(&content, PANEL_DEVICES_HEADER_HEIGHT);
    layout_cut_top(&content, LAYOUT_SPACING);
    Rectangle connect_area = layout_cut_bottom(&content, PANEL_DEVICES_CONNECT_HEIGHT);
    layout_cut_bottom(&content, LAYOUT_SPACING);

    panel_devices_draw_header(ui, header, actions);
    panel_devices_draw_list(ui, content, state, actions);
    panel_devices_draw_connect(ui, connect_area, state, actions);
}
