/*
 * screen_main.h - the main window: devices, option tabs, sessions and log.
 *
 * The screen never talks to adb or scrcpy. It draws plain "view" structs
 * that the caller fills every frame (device list, sessions, log text,
 * messages; see app_bridge.h) and keeps its own UI-only state (chosen tab,
 * field texts, scroll positions) in the same MainScreenState. The option
 * tabs edit the caller's OptionSet directly. What the user did during a
 * frame is written to a MainScreenActions struct that the caller reads
 * after the frame:
 *
 *     screen_main_draw(&ui, &state, &actions);
 *     if (actions.is_start_clicked) { ... start scrcpy ... }
 *
 * The drawing itself is split into panel_devices.c (left sidebar),
 * panel_options.c (tabs, options, start bar), panel_option_list.c (the
 * option rows) and panel_footer.c (sessions and log); this file builds the
 * window frame and ties them together.
 */
#ifndef SCRCPY_GUI_UI_SCREEN_MAIN_H
#define SCRCPY_GUI_UI_SCREEN_MAIN_H

#include <stdbool.h>
#include <stddef.h>

#include "model/options.h"
#include "ui/ui_context.h"

#define MAIN_VIEW_MAX_DEVICES 16
#define MAIN_VIEW_MAX_SESSIONS 8
#define MAIN_VIEW_FIELD_MAX 64
#define MAIN_VIEW_STATUS_TEXT_MAX 64
#define MAIN_VIEW_COMMAND_MAX 2048

/* Index value meaning "no item" in the actions and in the selection. */
#define MAIN_VIEW_NO_INDEX (-1)

/* The editable widgets of the main screen (ids for the active-widget
 * mechanism of ui_context.h). They start at 1 because 0 is UI_WIDGET_NONE.
 * Each option of the option table gets MAIN_WIDGET_OPTION_BASE + its index. */
typedef enum MainWidgetId {
    MAIN_WIDGET_WIFI_ADDRESS = 1,
    MAIN_WIDGET_SEARCH,
    MAIN_WIDGET_OPTION_BASE = 100
} MainWidgetId;

/* What the device list shows about a device's state. */
typedef enum DeviceViewState {
    DEVICE_VIEW_READY = 0,      /* Connected and authorized, not mirrored. */
    DEVICE_VIEW_RUNNING,        /* A scrcpy session is mirroring it. */
    DEVICE_VIEW_UNAUTHORIZED,   /* The phone has not accepted USB debugging yet. */
    DEVICE_VIEW_OFFLINE,        /* Connected but not usable (offline, recovery...). */
    DEVICE_VIEW_STATE_COUNT
} DeviceViewState;

/* How a device is connected. */
typedef enum DeviceViewConnection {
    DEVICE_VIEW_USB = 0,
    DEVICE_VIEW_WIFI
} DeviceViewConnection;

/* One card of the device list. The texts are not owned: they must stay
 * valid while the frame is drawn (they usually point into the App). */
typedef struct DeviceRowView {
    const char *name;           /* e.g. "Pixel 8". */
    const char *serial;         /* adb serial, or ip:port for Wi-Fi. */
    DeviceViewConnection connection;
    DeviceViewState state;
} DeviceRowView;

/* One card of the sessions panel. */
typedef struct SessionView {
    int source_index;                          /* The caller's id, reported in actions. */
    const char *device_name;                   /* Not owned. */
    bool is_running;
    char status_text[MAIN_VIEW_STATUS_TEXT_MAX]; /* "running · 00:12:43", "exited (code 1)". */
} SessionView;

/* Everything the main screen shows, plus its UI-only state. */
typedef struct MainScreenState {
    /* Filled by the caller every frame. Text pointers are not owned. */
    DeviceRowView devices[MAIN_VIEW_MAX_DEVICES];
    size_t device_count;
    int selected_device_index;           /* MAIN_VIEW_NO_INDEX when none. */
    SessionView sessions[MAIN_VIEW_MAX_SESSIONS];
    size_t session_count;
    const char *log_text;                /* Lines separated by '\n', or "". */
    const char *log_device_name;         /* For the "LOG · name" title, or "". */
    const char *status_message;          /* Notice or error for the user, or "". */
    bool is_command_visible;             /* Show command_text above the Start bar. */
    char command_text[MAIN_VIEW_COMMAND_MAX];
    bool is_start_enabled;               /* False when no ready device is selected. */
    OptionSet *options;                  /* Edited by the option tabs. Not owned. */

    /* UI-only state, kept between frames. */
    OptionTab selected_tab;
    char wifi_address[MAIN_VIEW_FIELD_MAX];
    char search_text[MAIN_VIEW_FIELD_MAX];
    float devices_scroll;                /* Pixels scrolled in the device list. */
    float devices_content_height;        /* Measured while drawing, for scrolling. */
    float options_scroll;                /* Pixels scrolled in the option area. */
    float options_content_height;        /* Measured while drawing, for scrolling. */
    float log_scroll;                    /* Pixels scrolled in the log. */
    bool is_log_following;               /* Keep the newest log line visible. */
} MainScreenState;

/* What the user did during one frame. Reset by screen_main_draw(). */
typedef struct MainScreenActions {
    bool is_configuration_clicked;
    bool is_refresh_clicked;
    bool is_connect_clicked;             /* Address is in state->wifi_address. */
    bool is_pair_clicked;
    bool is_usb_to_wifi_clicked;
    bool is_start_clicked;
    bool is_clear_log_clicked;
    bool is_copy_command_clicked;        /* The text is in state->command_text. */
    int selected_device_index;           /* Card clicked, or MAIN_VIEW_NO_INDEX. */
    int restart_session_index;           /* SessionView.source_index, or MAIN_VIEW_NO_INDEX. */
    int stop_session_index;              /* SessionView.source_index, or MAIN_VIEW_NO_INDEX. */
    int remove_session_index;            /* SessionView.source_index, or MAIN_VIEW_NO_INDEX. */
} MainScreenActions;

/*
 * Fills 'state' with an empty screen: no devices, no sessions, first tab.
 *
 * options: the option values the tabs edit; must outlive the state. Not owned.
 */
void screen_main_init(MainScreenState *state, OptionSet *options);

/*
 * Draws the whole main window for this frame and records user actions.
 *
 * ui:      the UI context (fonts, active widget, overlay). Must be between
 *          ui_begin_frame() and ui_end_frame().
 * state:   what to show; its UI-only part and the options are updated.
 * actions: reset, then filled with what the user did this frame.
 */
void screen_main_draw(UiContext *ui, MainScreenState *state, MainScreenActions *actions);

#endif /* SCRCPY_GUI_UI_SCREEN_MAIN_H */
