/*
 * panel_footer.h - the footer of the main window, across its full width:
 * the "SESSIONS" panel (one card per scrcpy session, with Restart and Stop)
 * and the "LOG" panel (scrollable output of the selected session).
 *
 * Part of screen_main; only screen_main.c calls it.
 */
#ifndef SCRCPY_GUI_UI_PANEL_FOOTER_H
#define SCRCPY_GUI_UI_PANEL_FOOTER_H

#include "raylib.h"
#include "ui/screen_main.h"
#include "ui/ui_context.h"

/*
 * Draws the footer inside 'area'.
 *
 * ui:      the UI context of the frame.
 * area:    the footer strip at the bottom of the window.
 * state:   the sessions and log text to show; the log scroll position is
 *          updated.
 * actions: receives Restart, Stop and Clear clicks.
 */
void panel_footer_draw(UiContext *ui, Rectangle area, MainScreenState *state,
                       MainScreenActions *actions);

#endif /* SCRCPY_GUI_UI_PANEL_FOOTER_H */
