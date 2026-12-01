/*
 * app.c - the application state: devices, options and scrcpy sessions.
 * See app.h for what each function does and how the parts fit together.
 */
#include "app.h"

#include <string.h>

#include "model/cmdline.h"
#include "util/string_list.h"
#include "util/text.h"

/* How many bytes are read from a scrcpy pipe at a time. */
#define APP_READ_CHUNK_SIZE 4096

/* Upper limit of reads per session per frame, so a very talkative scrcpy
 * cannot freeze the window: whatever is left is read on the next frame. */
#define APP_MAX_READS_PER_FRAME 16

/* Shown when the user presses Start without a device selected. */
#define APP_NO_DEVICE_MESSAGE "No device selected. Connect a phone and press refresh."

/*
 * Writes a message for the user into status_message.
 * A message that is too long is cut short; that is acceptable for a status line.
 */
static void app_set_status(App *app, const char *message)
{
    text_copy(app->status_message, sizeof(app->status_message), message);
}

void app_init(App *app)
{
    if (app == NULL) {
        return;
    }
    memset(app, 0, sizeof(*app));
    text_copy(app->settings.scrcpy_path, sizeof(app->settings.scrcpy_path), "scrcpy");
    text_copy(app->settings.adb_path, sizeof(app->settings.adb_path), "adb");
    app->settings.show_command_line = false;
    app->selected_device_index = -1;
    options_reset_to_defaults(&app->options);

    for (size_t session_index = 0; session_index < APP_MAX_SESSIONS; session_index++) {
        text_buffer_init(&app->sessions[session_index].log, APP_LOG_MAX_LENGTH);
    }
}

/*
 * Returns the index of the device with 'serial' in the list, or -1 if absent.
 */
static int find_device_by_serial(const AdbDeviceList *devices, const char *serial)
{
    for (size_t device_index = 0; device_index < devices->count; device_index++) {
        if (strcmp(devices->devices[device_index].serial, serial) == 0) {
            return (int)device_index;
        }
    }
    return -1;
}

/*
 * Returns the index of the first device that can be mirrored, or -1 if none.
 */
static int find_first_ready_device(const AdbDeviceList *devices)
{
    for (size_t device_index = 0; device_index < devices->count; device_index++) {
        if (devices->devices[device_index].state == ADB_DEVICE_READY) {
            return (int)device_index;
        }
    }
    return -1;
}

bool app_refresh_devices(App *app)
{
    if (app == NULL) {
        return false;
    }

    /* Remember the selection by serial: the device order may change between
     * two calls to adb, so the old index could point at another phone. */
    char selected_serial[ADB_SERIAL_MAX] = "";
    const AdbDevice *selected_device = app_selected_device(app);
    if (selected_device != NULL) {
        text_copy(selected_serial, sizeof(selected_serial), selected_device->serial);
    }

    if (!adb_list_devices(app->settings.adb_path, &app->devices)) {
        app->devices.count = 0;
        app->selected_device_index = -1;
        app_set_status(app, "Could not run adb. Check its path in Configuration.");
        return false;
    }

    app->selected_device_index = find_device_by_serial(&app->devices, selected_serial);
    if (app->selected_device_index < 0) {
        app->selected_device_index = find_first_ready_device(&app->devices);
    }
    app_set_status(app, "");
    return true;
}

const AdbDevice *app_selected_device(const App *app)
{
    if (app == NULL || app->selected_device_index < 0) {
        return NULL;
    }
    if ((size_t)app->selected_device_index >= app->devices.count) {
        return NULL;
    }
    return &app->devices.devices[app->selected_device_index];
}

/*
 * Returns the index of a session slot that is free (never used or finished
 * and removed), or -1 when every slot holds a session.
 */
static int find_free_session_slot(const App *app)
{
    for (size_t session_index = 0; session_index < APP_MAX_SESSIONS; session_index++) {
        if (app->sessions[session_index].process == NULL) {
            return (int)session_index;
        }
    }
    return -1;
}

/*
 * Fills a free session slot for a process that has just started.
 */
static void session_begin(Session *session, Process *process, const AdbDevice *device,
                          double now_seconds)
{
    session->process = process;
    session->is_running = true;
    session->exit_code = 0;
    session->start_time_seconds = now_seconds;
    text_copy(session->device_serial, sizeof(session->device_serial), device->serial);

    /* adb does not always report a model (e.g. unauthorized devices), and an
     * empty name would leave a blank session card, so fall back to the serial. */
    const char *display_name = text_is_empty(device->model) ? device->serial : device->model;
    text_copy(session->device_name, sizeof(session->device_name), display_name);
    text_buffer_clear(&session->log);
}

/*
 * Starts scrcpy for 'device' with the app's options.
 * Returns the new process, or NULL (with status_message set) on failure.
 */
static Process *start_scrcpy_for_device(App *app, const AdbDevice *device)
{
    StringList arguments;
    string_list_init(&arguments);
    if (!cmdline_build(&app->options, device->serial, &arguments)) {
        app_set_status(app, "Could not build the scrcpy command (out of memory).");
        string_list_free(&arguments);
        return NULL;
    }

    Process *process = process_start(app->settings.scrcpy_path, &arguments);
    string_list_free(&arguments);
    if (process == NULL) {
        app_set_status(app, "Could not start scrcpy. Check its path in Configuration.");
    }
    return process;
}

bool app_start_session(App *app, double now_seconds)
{
    if (app == NULL) {
        return false;
    }
    const AdbDevice *device = app_selected_device(app);
    if (device == NULL) {
        app_set_status(app, APP_NO_DEVICE_MESSAGE);
        return false;
    }
    /* scrcpy would start and fail at once on an unauthorized or offline
     * device; saying why here is clearer than an exit code in the log. */
    if (device->state != ADB_DEVICE_READY) {
        app_set_status(app, "This device is not ready. Accept the USB debugging prompt "
                            "on the phone, then press refresh.");
        return false;
    }
    int slot_index = find_free_session_slot(app);
    if (slot_index < 0) {
        app_set_status(app, "Too many sessions. Stop or remove one first.");
        return false;
    }

    Process *process = start_scrcpy_for_device(app, device);
    if (process == NULL) {
        return false;
    }
    session_begin(&app->sessions[slot_index], process, device, now_seconds);
    app_set_status(app, "");
    return true;
}

void app_stop_session(App *app, size_t session_index)
{
    if (app == NULL || session_index >= APP_MAX_SESSIONS) {
        return;
    }
    Session *session = &app->sessions[session_index];
    if (session->process != NULL && session->is_running) {
        process_stop(session->process);
    }
}

void app_remove_session(App *app, size_t session_index)
{
    if (app == NULL || session_index >= APP_MAX_SESSIONS) {
        return;
    }
    Session *session = &app->sessions[session_index];
    if (session->process == NULL || session->is_running) {
        return;
    }
    process_free(session->process);
    session->process = NULL;
    text_buffer_clear(&session->log);
}

bool app_restart_session(App *app, size_t session_index, double now_seconds)
{
    if (app == NULL || session_index >= APP_MAX_SESSIONS) {
        return false;
    }
    Session *session = &app->sessions[session_index];
    if (session->process == NULL || session->is_running) {
        return false;
    }

    /* The device list may have changed since the session started, so the
     * device is looked up again by serial instead of trusting an old index. */
    int device_index = find_device_by_serial(&app->devices, session->device_serial);
    if (device_index < 0) {
        app_set_status(app, "That device is no longer connected.");
        return false;
    }

    const AdbDevice *device = &app->devices.devices[device_index];
    Process *process = start_scrcpy_for_device(app, device);
    if (process == NULL) {
        return false;
    }
    process_free(session->process);
    session_begin(session, process, device, now_seconds);
    return true;
}

bool app_connect_wifi(App *app, const char *address)
{
    if (app == NULL || text_is_empty(address)) {
        return false;
    }
    char adb_message[APP_MESSAGE_MAX];
    bool is_connected = adb_connect(app->settings.adb_path, address,
                                    adb_message, sizeof(adb_message));
    if (is_connected) {
        app_refresh_devices(app);
    }
    /* Set after the refresh, which clears the status: the user should see
     * adb's own answer ("connected to ...", "failed to connect ..."). */
    app_set_status(app, adb_message);
    return is_connected;
}

/*
 * Returns true if 'session' is in use and belongs to 'device'.
 */
static bool session_belongs_to(const Session *session, const AdbDevice *device)
{
    return session->process != NULL && device != NULL
           && strcmp(session->device_serial, device->serial) == 0;
}

/*
 * Returns the index of the most recently started session, or -1 if none.
 */
static int find_newest_session(const App *app)
{
    int newest_index = -1;
    for (size_t session_index = 0; session_index < APP_MAX_SESSIONS; session_index++) {
        const Session *session = &app->sessions[session_index];
        if (session->process == NULL) {
            continue;
        }
        if (newest_index < 0) {
            newest_index = (int)session_index;
            continue;
        }
        const Session *newest = &app->sessions[newest_index];
        if (session->start_time_seconds > newest->start_time_seconds) {
            newest_index = (int)session_index;
        }
    }
    return newest_index;
}

int app_log_session_index(const App *app)
{
    if (app == NULL) {
        return -1;
    }
    const AdbDevice *device = app_selected_device(app);
    for (size_t session_index = 0; session_index < APP_MAX_SESSIONS; session_index++) {
        if (session_belongs_to(&app->sessions[session_index], device)) {
            return (int)session_index;
        }
    }
    return find_newest_session(app);
}

/*
 * Moves whatever output scrcpy has produced into the session's log.
 */
static void session_collect_output(Session *session)
{
    char chunk[APP_READ_CHUNK_SIZE];
    for (int read_count = 0; read_count < APP_MAX_READS_PER_FRAME; read_count++) {
        size_t bytes_read = 0;
        bool can_read = process_read_output(session->process, chunk, sizeof(chunk), &bytes_read);
        if (!can_read || bytes_read == 0) {
            return;
        }
        /* If memory runs out, the log just misses this piece of text; that
         * is better than stopping a mirroring session over a log line. */
        text_buffer_append(&session->log, chunk, bytes_read);
    }
}

/*
 * Reads new output and checks whether scrcpy has exited.
 */
static void session_update(Session *session)
{
    if (session->process == NULL || !session->is_running) {
        return;
    }
    session_collect_output(session);

    int exit_code = 0;
    if (!process_is_running(session->process, &exit_code)) {
        /* Read once more: scrcpy often prints its last error just before
         * exiting, and that text would otherwise never reach the log. */
        session_collect_output(session);
        session->is_running = false;
        session->exit_code = exit_code;
    }
}

void app_update_sessions(App *app)
{
    if (app == NULL) {
        return;
    }
    for (size_t session_index = 0; session_index < APP_MAX_SESSIONS; session_index++) {
        session_update(&app->sessions[session_index]);
    }
}

bool app_build_command_preview(const App *app, char *buffer, size_t buffer_size)
{
    if (app == NULL || buffer == NULL) {
        return false;
    }
    const AdbDevice *device = app_selected_device(app);
    const char *serial = device != NULL ? device->serial : NULL;

    StringList arguments;
    string_list_init(&arguments);
    bool built = cmdline_build(&app->options, serial, &arguments)
                 && cmdline_to_display_string(&arguments, buffer, buffer_size);
    string_list_free(&arguments);
    return built;
}

void app_free(App *app)
{
    if (app == NULL) {
        return;
    }
    for (size_t session_index = 0; session_index < APP_MAX_SESSIONS; session_index++) {
        Session *session = &app->sessions[session_index];
        /* process_free() stops a scrcpy that is still running, so no mirroring
         * window is left behind when scrcpy-gui closes. */
        process_free(session->process);
        session->process = NULL;
        text_buffer_free(&session->log);
    }
}
