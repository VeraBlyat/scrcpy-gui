/*
 * app.h - the application state: devices, chosen options and scrcpy sessions.
 *
 * App is the single place where the parts of the program meet:
 *   - sys/adb finds the devices,
 *   - model/options and model/cmdline turn the user's choices into arguments,
 *   - sys/process runs scrcpy and collects its output.
 * The UI reads this state to draw the window and calls these functions when
 * the user clicks something. App itself never draws anything and never
 * includes raylib, so it can be reasoned about and tested on its own
 * (tests/test_app.c).
 */
#ifndef SCRCPY_GUI_APP_H
#define SCRCPY_GUI_APP_H

#include <stdbool.h>
#include <stddef.h>

#include "model/options.h"
#include "sys/adb.h"
#include "sys/process.h"
#include "util/text_buffer.h"

/* How many scrcpy windows can run at the same time. */
#define APP_MAX_SESSIONS 4

/* Each session keeps at most this much log text (older lines are dropped). */
#define APP_LOG_MAX_LENGTH (64 * 1024)

/* Longest program path, including '\0'. */
#define APP_PATH_MAX 512

/* Longest status message shown to the user, including '\0'. */
#define APP_MESSAGE_MAX 256

/* One run of scrcpy for one device. */
typedef struct Session {
    Process *process;                    /* NULL once the slot is unused. Owned. */
    char device_serial[ADB_SERIAL_MAX];
    char device_name[ADB_MODEL_MAX];     /* Model name, or the serial if adb gave none. */
    double start_time_seconds;           /* Program clock when the session started. */
    bool is_running;
    int exit_code;                       /* Valid once is_running is false. */
    TextBuffer log;                      /* scrcpy's output. Owned. */
} Session;

/* Settings for scrcpy-gui itself (the Configuration screen). */
typedef struct AppSettings {
    char scrcpy_path[APP_PATH_MAX];   /* "scrcpy" means: look it up in PATH. */
    char adb_path[APP_PATH_MAX];      /* "adb" means: look it up in PATH. */
    bool show_command_line;           /* Show the command above the Start button. */
} AppSettings;

typedef struct App {
    AppSettings settings;
    AdbDeviceList devices;
    int selected_device_index;        /* Index into devices, or -1 when none is selected. */
    OptionSet options;
    Session sessions[APP_MAX_SESSIONS];
    char status_message[APP_MESSAGE_MAX];   /* Last error or notice for the user, or "". */
} App;

/*
 * Prepares the app with default settings and default option values.
 * Does not run any program (call app_refresh_devices() for that).
 */
void app_init(App *app);

/*
 * Asks adb for the list of devices and keeps the current selection when the
 * same device is still connected. If nothing was selected, selects the first
 * ready device.
 *
 * Returns true on success. On failure the device list is emptied and
 * status_message explains what went wrong.
 */
bool app_refresh_devices(App *app);

/*
 * Returns the selected device, or NULL when no device is selected.
 */
const AdbDevice *app_selected_device(const App *app);

/*
 * Starts scrcpy for the selected device with the current options.
 *
 * now_seconds: the program clock (used to show how long a session has run).
 *
 * Returns true on success. On failure status_message explains why (no device
 * selected, all session slots busy, scrcpy could not be started...).
 */
bool app_start_session(App *app, double now_seconds);

/*
 * Asks the scrcpy of session 'session_index' to stop. The session stays in the
 * list (shown as stopped) until app_remove_session() is called.
 */
void app_stop_session(App *app, size_t session_index);

/*
 * Frees a finished session's slot. Does nothing for a running session.
 */
void app_remove_session(App *app, size_t session_index);

/*
 * Starts a finished session again for the same device, with the current
 * options. Does nothing (returns false) while the session is still running.
 * On failure status_message explains why.
 */
bool app_restart_session(App *app, size_t session_index, double now_seconds);

/*
 * Connects to a device over Wi-Fi ("adb connect <address>", e.g.
 * "192.168.1.42:5555") and refreshes the device list.
 * adb's answer is put in status_message either way.
 *
 * Returns true if adb reports the device as connected.
 */
bool app_connect_wifi(App *app, const char *address);

/*
 * Returns the index of the session to show in the log panel: the session of
 * the selected device if there is one, otherwise the most recently started
 * session. Returns -1 when there are no sessions.
 */
int app_log_session_index(const App *app);

/*
 * Collects new output from every running scrcpy and notices the ones that
 * ended. Call it once per frame.
 */
void app_update_sessions(App *app);

/*
 * Writes the scrcpy command for the current options and selected device,
 * for display (see cmdline_to_display_string). Returns false if it did not fit.
 */
bool app_build_command_preview(const App *app, char *buffer, size_t buffer_size);

/*
 * Stops every running scrcpy and frees all memory owned by the app.
 */
void app_free(App *app);

#endif /* SCRCPY_GUI_APP_H */
