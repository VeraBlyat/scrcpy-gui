/*
 * ui_context.c - active widget tracking, GUI locking and clipping.
 * See ui_context.h for the description of each public function.
 */
#include "ui/ui_context.h"

#include <stddef.h>

#include "raygui.h"

/* How long the mouse must rest on an area before its tooltip appears. */
#define UI_TOOLTIP_DELAY_SECONDS 0.6

static bool ui_is_mouse_in_use(void)
{
    return IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
}

void ui_context_init(UiContext *ui, const Theme *theme)
{
    if (ui == NULL) {
        return;
    }
    *ui = (UiContext){ 0 };
    ui->theme = theme;
    ui->active_widget_id = UI_WIDGET_NONE;
}

void ui_begin_frame(UiContext *ui)
{
    if (ui == NULL) {
        return;
    }
    overlay_clear(&ui->overlay);
    ui->offered_tooltip = NULL;

    /* A dropdown closes on mouse press, but raygui buttons fire on release.
     * Without this wait, the release of the click that closed the list
     * would press whatever button lies under the mouse. */
    if (ui->is_waiting_for_release && !ui_is_mouse_in_use()) {
        ui->is_waiting_for_release = false;
    }
    if (ui->is_popup_open || ui->is_waiting_for_release) {
        GuiLock();
    }
}

/* Shows the offered tooltip once the same text has been hovered long enough. */
static void ui_update_tooltip(UiContext *ui)
{
    double now = GetTime();
    if (ui->offered_tooltip != ui->hovered_tooltip) {
        ui->hovered_tooltip = ui->offered_tooltip;
        ui->hover_start_seconds = now;
        return;
    }
    bool has_waited = (now - ui->hover_start_seconds) >= UI_TOOLTIP_DELAY_SECONDS;
    if (ui->offered_tooltip != NULL && has_waited) {
        overlay_set_tooltip(&ui->overlay, ui->offered_tooltip, ui->offered_tooltip_area);
    }
}

static void ui_close_popup(UiContext *ui)
{
    ui->active_widget_id = UI_WIDGET_NONE;
    ui->is_popup_open = false;
    ui->is_waiting_for_release = true;
}

void ui_end_frame(UiContext *ui)
{
    if (ui == NULL) {
        return;
    }
    ui_update_tooltip(ui);
    bool is_close_requested = overlay_draw(&ui->overlay);

    /* A dropdown that was not drawn this frame (its screen was hidden) can
     * never be closed by the user, so close it here instead of leaving the
     * whole UI locked. */
    bool is_popup_lost = ui->is_popup_open && ui->overlay.dropdown_count == 0;
    if (is_close_requested || is_popup_lost) {
        ui_close_popup(ui);
    }
    GuiUnlock();
}

bool ui_is_active(const UiContext *ui, int widget_id)
{
    if (ui == NULL || widget_id == UI_WIDGET_NONE) {
        return false;
    }
    return ui->active_widget_id == widget_id;
}

void ui_activate(UiContext *ui, int widget_id, bool is_popup)
{
    if (ui == NULL) {
        return;
    }
    ui->active_widget_id = widget_id;
    ui->is_popup_open = is_popup;
}

void ui_deactivate(UiContext *ui, int widget_id)
{
    if (ui == NULL || ui->active_widget_id != widget_id) {
        return;
    }
    ui->active_widget_id = UI_WIDGET_NONE;
    ui->is_popup_open = false;
}

bool ui_is_hovered(Rectangle area)
{
    return !GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), area);
}

bool ui_is_clicked(Rectangle area)
{
    return ui_is_hovered(area) && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
}

void ui_offer_tooltip(UiContext *ui, Rectangle area, const char *text)
{
    if (ui == NULL || text == NULL || !ui_is_hovered(area)) {
        return;
    }
    ui->offered_tooltip = text;
    ui->offered_tooltip_area = area;
}

UiClipScope ui_begin_clip(Rectangle view)
{
    UiClipScope scope = { 0 };
    bool is_mouse_outside = !CheckCollisionPointRec(GetMousePosition(), view);
    if (is_mouse_outside && ui_is_mouse_in_use() && !GuiIsLocked()) {
        GuiLock();
        scope.did_lock = true;
    }
    /* Scissor coordinates are whole pixels; raylib scales them for HiDPI. */
    BeginScissorMode((int)view.x, (int)view.y, (int)view.width, (int)view.height);
    return scope;
}

void ui_end_clip(UiClipScope scope)
{
    EndScissorMode();
    if (scope.did_lock) {
        GuiUnlock();
    }
}
