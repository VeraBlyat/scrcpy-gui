/*
 * panel_devices.h - the left sidebar of the main window: the device list
 * (one card per device) and the "Connect over Wi-Fi" controls below it.
 *
 * Part of screen_main; only screen_main.c calls it.
 */
#ifndef SCRCPY_GUI_UI_PANEL_DEVICES_H
#define SCRCPY_GUI_UI_PANEL_DEVICES_H

#include "raylib.h"
#include "ui/screen_main.h"
#include "ui/ui_context.h"

/*
 * Draws the sidebar inside 'area'.
 *
 * ui:      the UI context of the frame.
 * area:    where to draw (the full sidebar strip).
 * state:   the devices to show; selected_device_index and wifi_address are
 *          updated by the user's clicks and typing.
 * actions: receives clicks on refresh, device cards and the Wi-Fi buttons.
 */
void panel_devices_draw(UiContext *ui, Rectangle area, MainScreenState *state,
                        MainScreenActions *actions);

#endif /* SCRCPY_GUI_UI_PANEL_DEVICES_H */
