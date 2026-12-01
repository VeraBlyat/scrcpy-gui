/*
 * app_bridge.c - App state to views, and screen actions to App calls.
 * See app_bridge.h.
 */
#include "ui/app_bridge.h"

#include <stdio.h>
#include <string.h>

#include "raylib.h"
#include "ui/theme.h"
#include "util/text.h"
#include "util/text_buffer.h"

#define APP_BRIDGE_SECONDS_PER_MINUTE 60L
#define APP_BRIDGE_SECONDS_PER_HOUR 3600L
#define APP_BRIDGE_NO_ADDRESS_MESSAGE "Type the device address first, e.g. 192.168.1.42:5555."
#define APP_BRIDGE_COMMAND_TOO_LONG "(the command is too long to show)"

static void app_bridge_set_message(App *app, const char *message)
{
    /* text_copy() always terminates the text; a cut message is still worth showing. */
    (void)text_copy(app->status_message, sizeof(app->status_message), message);
}

static bool app_bridge_has_running_session(const App *app, const char *serial)
{
    for (size_t session_index = 0; session_index < APP_MAX_SESSIONS; session_index++) {
        const Session *session = &app->sessions[session_index];
        if (session->process != NULL && session->is_running
            && strcmp(session->device_serial, serial) == 0) {
            return true;
        }
    }
    return false;
}

static DeviceViewState app_bridge_device_state(const App *app, const AdbDevice *device)
{
    switch (device->state) {
    case ADB_DEVICE_READY:
        return app_bridge_has_running_session(app, device->serial) ? DEVICE_VIEW_RUNNING
                                                                   : DEVICE_VIEW_READY;
    case ADB_DEVICE_UNAUTHORIZED:
        return DEVICE_VIEW_UNAUTHORIZED;
    default:
        return DEVICE_VIEW_OFFLINE;
    }
}

static void app_bridge_fill_devices(const App *app, MainScreenState *state)
{
    size_t device_count = app->devices.count;
    if (device_count > MAIN_VIEW_MAX_DEVICES) {
        device_count = MAIN_VIEW_MAX_DEVICES;
    }
    for (size_t device_index = 0; device_index < device_count; device_index++) {
        const AdbDevice *device = &app->devices.devices[device_index];
        DeviceRowView *view = &state->devices[device_index];
        /* adb does not always report a model name; the serial still identifies it. */
        view->name = text_is_empty(device->model) ? device->serial : device->model;
        view->serial = device->serial;
        view->connection = (device->connection == ADB_CONNECTION_WIFI) ? DEVICE_VIEW_WIFI
                                                                        : DEVICE_VIEW_USB;
        view->state = app_bridge_device_state(app, device);
    }
    state->device_count = device_count;
    bool is_selection_shown = app->selected_device_index >= 0
                              && (size_t)app->selected_device_index < device_count;
    state->selected_device_index = is_selection_shown ? app->selected_device_index
                                                      : MAIN_VIEW_NO_INDEX;
}

static void app_bridge_format_status(const Session *session, double now_seconds,
                                     char *text, size_t text_size)
{
    int written = 0;
    if (session->is_running) {
        double elapsed_seconds = now_seconds - session->start_time_seconds;
        long total_seconds = (elapsed_seconds > 0.0) ? (long)elapsed_seconds : 0L;
        written = snprintf(text, text_size, "running " THEME_GLYPH_MIDDLE_DOT " %02ld:%02ld:%02ld",
                           total_seconds / APP_BRIDGE_SECONDS_PER_HOUR,
                           (total_seconds / APP_BRIDGE_SECONDS_PER_MINUTE)
                               % APP_BRIDGE_SECONDS_PER_MINUTE,
                           total_seconds % APP_BRIDGE_SECONDS_PER_MINUTE);
    } else {
        written = snprintf(text, text_size, "exited (code %d)", session->exit_code);
    }
    if (written < 0 || (size_t)written >= text_size) {
        text[0] = '\0';
    }
}

static void app_bridge_fill_sessions(const App *app, double now_seconds, MainScreenState *state)
{
    size_t view_count = 0;
    for (size_t session_index = 0; session_index < APP_MAX_SESSIONS; session_index++) {
        const Session *session = &app->sessions[session_index];
        /* A slot without a process is unused. */
        if (session->process == NULL || view_count >= MAIN_VIEW_MAX_SESSIONS) {
            continue;
        }
        SessionView *view = &state->sessions[view_count];
        /* Safe cast: session_index is below APP_MAX_SESSIONS. */
        view->source_index = (int)session_index;
        view->device_name = session->device_name;
        view->is_running = session->is_running;
        app_bridge_format_status(session, now_seconds, view->status_text,
                                 sizeof(view->status_text));
        view_count++;
    }
    state->session_count = view_count;
}

static void app_bridge_fill_log(const App *app, MainScreenState *state)
{
    int session_index = app_log_session_index(app);
    if (session_index < 0 || session_index >= APP_MAX_SESSIONS) {
        state->log_text = "";
        state->log_device_name = "";
        return;
    }
    const Session *session = &app->sessions[session_index];
    state->log_text = text_buffer_get_text(&session->log);
    state->log_device_name = session->device_name;
}

static void app_bridge_fill_command(const App *app, MainScreenState *state)
{
    state->is_command_visible = app->settings.show_command_line;
    if (!state->is_command_visible) {
        return;
    }
    if (!app_build_command_preview(app, state->command_text, sizeof(state->command_text))) {
        /* The fixed notice always fits the command buffer. */
        (void)text_copy(state->command_text, sizeof(state->command_text),
                        APP_BRIDGE_COMMAND_TOO_LONG);
    }
}

void app_bridge_fill_view(const App *app, double now_seconds, MainScreenState *state)
{
    if (app == NULL || state == NULL) {
        return;
    }
    app_bridge_fill_devices(app, state);
    app_bridge_fill_sessions(app, now_seconds, state);
    app_bridge_fill_log(app, state);
    app_bridge_fill_command(app, state);
    state->status_message = app->status_message;

    const AdbDevice *selected_device = app_selected_device(app);
    state->is_start_enabled = selected_device != NULL
                              && selected_device->state == ADB_DEVICE_READY;
}

static void app_bridge_apply_device_actions(App *app, const MainScreenState *state,
                                            const MainScreenActions *actions)
{
    if (actions->selected_device_index != MAIN_VIEW_NO_INDEX) {
        app->selected_device_index = actions->selected_device_index;
    }
    /* On failure App writes the reason to status_message, which the window
     * shows, so the results below need no further handling here. */
    if (actions->is_refresh_clicked) {
        (void)app_refresh_devices(app);
    }
    if (!actions->is_connect_clicked) {
        return;
    }
    if (text_is_empty(state->wifi_address)) {
        app_bridge_set_message(app, APP_BRIDGE_NO_ADDRESS_MESSAGE);
        return;
    }
    (void)app_connect_wifi(app, state->wifi_address);
}

static void app_bridge_apply_session_actions(App *app, const MainScreenState *state,
                                             const MainScreenActions *actions,
                                             double now_seconds)
{
    /* As above: failures are reported through status_message by App. */
    if (actions->is_start_clicked && state->is_start_enabled) {
        (void)app_start_session(app, now_seconds);
    }
    if (actions->stop_session_index >= 0) {
        app_stop_session(app, (size_t)actions->stop_session_index);
    }
    if (actions->restart_session_index >= 0) {
        (void)app_restart_session(app, (size_t)actions->restart_session_index, now_seconds);
    }
    if (actions->remove_session_index >= 0) {
        app_remove_session(app, (size_t)actions->remove_session_index);
    }
}

static void app_bridge_apply_other_actions(App *app, const MainScreenState *state,
                                           const MainScreenActions *actions)
{
    if (actions->is_clear_log_clicked) {
        int session_index = app_log_session_index(app);
        if (session_index >= 0 && session_index < APP_MAX_SESSIONS) {
            text_buffer_clear(&app->sessions[session_index].log);
        }
    }
    if (actions->is_copy_command_clicked && state->is_command_visible) {
        SetClipboardText(state->command_text);
    }
}

void app_bridge_apply_actions(App *app, const MainScreenState *state,
                              const MainScreenActions *actions, double now_seconds)
{
    if (app == NULL || state == NULL || actions == NULL) {
        return;
    }
    app_bridge_apply_device_actions(app, state, actions);
    app_bridge_apply_session_actions(app, state, actions, now_seconds);
    app_bridge_apply_other_actions(app, state, actions);
}
