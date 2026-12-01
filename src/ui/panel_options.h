/*
 * panel_options.h - the main area of the main window: the tab bar with the
 * search field, the scrollable option area of the chosen tab, and the bar
 * at the bottom with the target device and the "Start mirroring" button.
 *
 * Part of screen_main; only screen_main.c calls it.
 */
#ifndef SCRCPY_GUI_UI_PANEL_OPTIONS_H
#define SCRCPY_GUI_UI_PANEL_OPTIONS_H

#include "raylib.h"
#include "ui/screen_main.h"
#include "ui/ui_context.h"

/*
 * Draws the main area inside 'area'.
 *
 * ui:      the UI context of the frame.
 * area:    the space right of the sidebar and above the footer.
 * state:   chosen tab, search text, option values and scroll position are
 *          read and updated; the selected device is shown as the target.
 * actions: receives the "Start mirroring" click.
 */
void panel_options_draw(UiContext *ui, Rectangle area, MainScreenState *state,
                        MainScreenActions *actions);

#endif /* SCRCPY_GUI_UI_PANEL_OPTIONS_H */
