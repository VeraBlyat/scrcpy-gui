/*
 * overlay.c - open dropdowns and the tooltip, drawn at the end of the frame.
 * See overlay.h for how the queue, GuiLock() and the frame fit together.
 */
#include "ui/overlay.h"

#include "raygui.h"
#include "ui/theme.h"
#include "ui/ui_math.h"
#include "util/text.h"

#define OVERLAY_TOOLTIP_PADDING 8.0f
#define OVERLAY_TOOLTIP_GAP 4.0f
#define OVERLAY_TOOLTIP_BORDER_WIDTH 1.0f

void overlay_clear(OverlayQueue *overlay)
{
    if (overlay == NULL) {
        return;
    }
    overlay->dropdown_count = 0;
    overlay->tooltip_text = NULL;
}

bool overlay_push_dropdown(OverlayQueue *overlay, Rectangle bounds, const char *items,
                           int *selected_index)
{
    if (overlay == NULL || items == NULL || selected_index == NULL) {
        return false;
    }
    if (overlay->dropdown_count >= OVERLAY_MAX_ITEMS) {
        return false;
    }
    OverlayDropdown *dropdown = &overlay->dropdowns[overlay->dropdown_count];
    if (!text_copy(dropdown->items, sizeof(dropdown->items), items)) {
        return false;
    }
    dropdown->bounds = bounds;
    dropdown->selected_index = selected_index;
    overlay->dropdown_count++;
    return true;
}

void overlay_set_tooltip(OverlayQueue *overlay, const char *text, Rectangle anchor)
{
    if (overlay == NULL) {
        return;
    }
    overlay->tooltip_text = text;
    overlay->tooltip_anchor = anchor;
}

static void overlay_draw_tooltip(const OverlayQueue *overlay)
{
    Font font = GuiGetFont();
    Vector2 text_size = MeasureTextEx(font, overlay->tooltip_text, THEME_TEXT_SIZE_SMALL,
                                      THEME_TEXT_SPACING);
    Rectangle box = {
        overlay->tooltip_anchor.x,
        overlay->tooltip_anchor.y + overlay->tooltip_anchor.height + OVERLAY_TOOLTIP_GAP,
        text_size.x + 2.0f * OVERLAY_TOOLTIP_PADDING,
        text_size.y + 2.0f * OVERLAY_TOOLTIP_PADDING,
    };
    /* Keep the whole tooltip inside the window, flipping it above the
     * anchor when there is no room below. */
    box.x = ui_clamp(box.x, 0.0f, (float)GetScreenWidth() - box.width);
    if (box.y + box.height > (float)GetScreenHeight()) {
        box.y = overlay->tooltip_anchor.y - OVERLAY_TOOLTIP_GAP - box.height;
    }
    DrawRectangleRec(box, GetColor(THEME_COLOR_TITLE_BAR));
    DrawRectangleLinesEx(box, OVERLAY_TOOLTIP_BORDER_WIDTH, GetColor(THEME_COLOR_BUTTON_HOVER));
    Vector2 text_position = { box.x + OVERLAY_TOOLTIP_PADDING, box.y + OVERLAY_TOOLTIP_PADDING };
    DrawTextEx(font, overlay->tooltip_text, text_position, THEME_TEXT_SIZE_SMALL,
               THEME_TEXT_SPACING, GetColor(THEME_COLOR_TEXT_PRIMARY));
}

bool overlay_draw(const OverlayQueue *overlay)
{
    if (overlay == NULL) {
        return false;
    }
    bool is_close_requested = false;
    for (size_t dropdown_index = 0; dropdown_index < overlay->dropdown_count; dropdown_index++) {
        const OverlayDropdown *dropdown = &overlay->dropdowns[dropdown_index];
        /* In edit mode raygui returns non-zero when the list should close:
         * an item was picked or the click landed outside the list. */
        if (GuiDropdownBox(dropdown->bounds, dropdown->items, dropdown->selected_index, true)) {
            is_close_requested = true;
        }
    }
    if (overlay->tooltip_text != NULL && overlay->tooltip_text[0] != '\0') {
        overlay_draw_tooltip(overlay);
    }
    return is_close_requested;
}
