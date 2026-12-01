/*
 * app_bridge.h - connects the main screen to the application state.
 *
 * The screen (screen_main.h) only knows plain view structs and reports
 * clicks as actions; App (app.h) only knows devices, options and sessions.
 * This module translates in both directions, once per frame:
 *
 *     app_update_sessions(app);
 *     app_bridge_fill_view(app, GetTime(), &state);      App -> views
 *     screen_main_draw(&ui, &state, &actions);
 *     app_bridge_apply_actions(app, &state, &actions, GetTime());  actions -> App
 *
 * The views point into the App (names, serials, log text), so they are only
 * valid until the App changes: always fill them again before drawing.
 * Like the rest of ui/, this never calls sys/ directly; only App does.
 */
#ifndef SCRCPY_GUI_UI_APP_BRIDGE_H
#define SCRCPY_GUI_UI_APP_BRIDGE_H

#include "app.h"
#include "ui/screen_main.h"

/*
 * Fills the "filled by the caller" part of 'state' from 'app': devices,
 * selection, sessions (with their running time), log, status message,
 * command preview and whether Start is possible.
 *
 * app:         read only.
 * now_seconds: the program clock (raylib's GetTime()), for session times.
 * state:       its UI-only part is left unchanged.
 */
void app_bridge_fill_view(const App *app, double now_seconds, MainScreenState *state);

/*
 * Carries out what the user did this frame: selects devices, refreshes,
 * connects, starts/stops/restarts/removes sessions, clears the log, copies
 * the command line to the clipboard. Errors end up in app->status_message,
 * which the next frame shows.
 *
 * app:         changed by the actions.
 * state:       the views and texts of this frame (Wi-Fi address, command).
 * actions:     what screen_main_draw() recorded.
 * now_seconds: the program clock, for starting sessions.
 */
void app_bridge_apply_actions(App *app, const MainScreenState *state,
                              const MainScreenActions *actions, double now_seconds);

#endif /* SCRCPY_GUI_UI_APP_BRIDGE_H */
