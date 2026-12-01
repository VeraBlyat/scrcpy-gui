/*
 * adb.h - talks to adb (Android Debug Bridge) to find and connect devices.
 *
 * Parsing adb's text output is kept in separate functions that take plain
 * text, so they can be unit-tested without a phone or adb installed.
 *
 * Depends on sys/process and util/. Never includes raylib.
 */
#ifndef SCRCPY_GUI_SYS_ADB_H
#define SCRCPY_GUI_SYS_ADB_H

#include <stdbool.h>
#include <stddef.h>

#define ADB_MAX_DEVICES 16
#define ADB_SERIAL_MAX 128
#define ADB_MODEL_MAX 128

/* How long an adb command may take before it is stopped, in milliseconds. */
#define ADB_COMMAND_TIMEOUT_MS 10000

typedef enum AdbDeviceState {
    ADB_DEVICE_READY,          /* "device": can be mirrored. */
    ADB_DEVICE_UNAUTHORIZED,   /* The user must accept the USB debugging prompt. */
    ADB_DEVICE_OFFLINE,        /* Connected but not responding. */
    ADB_DEVICE_OTHER           /* Any other state adb reports (recovery, sideload...). */
} AdbDeviceState;

typedef enum AdbConnection {
    ADB_CONNECTION_USB,
    ADB_CONNECTION_WIFI        /* The serial looks like "192.168.1.42:5555". */
} AdbConnection;

typedef struct AdbDevice {
    char serial[ADB_SERIAL_MAX];   /* e.g. "35211FDH2000BQ" or "192.168.1.42:5555". */
    char model[ADB_MODEL_MAX];     /* e.g. "Pixel 8" (underscores turned into spaces),
                                      or "" when adb does not report it. */
    AdbDeviceState state;
    AdbConnection connection;
} AdbDevice;

typedef struct AdbDeviceList {
    AdbDevice devices[ADB_MAX_DEVICES];
    size_t count;
} AdbDeviceList;

/*
 * Reads the text printed by "adb devices -l" and fills 'list_out'.
 * Lines that are not device lines (the header, daemon messages, blank lines)
 * are skipped. Devices past ADB_MAX_DEVICES are ignored.
 *
 * Returns true on success, false if an argument is NULL.
 */
bool adb_parse_devices_output(const char *output_text, AdbDeviceList *list_out);

/*
 * Runs "adb devices -l" and fills 'list_out' with the result.
 *
 * adb_path: path of the adb program, or "adb" to look it up in PATH.
 *
 * Returns true on success, false if adb could not be run or failed.
 */
bool adb_list_devices(const char *adb_path, AdbDeviceList *list_out);

/*
 * Runs "adb connect <address>" (address like "192.168.1.42:5555").
 *
 * message_out / message_size: receives adb's answer, to show to the user.
 *
 * Returns true if adb reports that the device is connected.
 */
bool adb_connect(const char *adb_path, const char *address,
                 char *message_out, size_t message_size);

/*
 * Returns a short text for a state, e.g. "ready" or "unauthorized".
 */
const char *adb_device_state_name(AdbDeviceState state);

#endif /* SCRCPY_GUI_SYS_ADB_H */
