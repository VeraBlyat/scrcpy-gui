/*
 * test_sys_adb.c - tests for the parsing part of sys/adb.
 *
 * Only adb_parse_devices_output() and adb_device_state_name() are tested
 * here: they work on plain text, so no phone or adb program is needed.
 */
#include "test_framework.h"

#include <stdio.h>
#include <string.h>

#include "sys/adb.h"

/* Real "adb devices -l" output with one device in each common state,
 * started while the adb daemon was not running yet. */
static const char *const SAMPLE_OUTPUT =
    "* daemon not running; starting now at tcp:5037\n"
    "* daemon started successfully\n"
    "List of devices attached\n"
    "35211FDH2000BQ         device usb:1-1 product:shiba model:Pixel_8 device:shiba "
    "transport_id:1\n"
    "192.168.1.42:5555      device product:gts9 model:SM_X710 device:gts9 transport_id:3\n"
    "R58M41XYZ              unauthorized usb:1-2 transport_id:2\n"
    "emulator-5554          offline\n"
    "\n";

/* The same kind of output as printed by adb on Windows, with "\r\n" endings. */
static const char *const WINDOWS_OUTPUT =
    "List of devices attached\r\n"
    "35211FDH2000BQ         device usb:1-1 product:shiba model:Pixel_8 transport_id:1\r\n"
    "emulator-5554          offline\r\n"
    "\r\n";

/* Size of the buffer used to build output with many devices. */
#define MANY_DEVICES_OUTPUT_SIZE 4096

static void test_adb_parse_finds_all_devices_and_skips_other_lines(void)
{
    AdbDeviceList list;
    CHECK(adb_parse_devices_output(SAMPLE_OUTPUT, &list));
    CHECK(list.count == 4);
    CHECK(strcmp(list.devices[0].serial, "35211FDH2000BQ") == 0);
    CHECK(strcmp(list.devices[1].serial, "192.168.1.42:5555") == 0);
    CHECK(strcmp(list.devices[2].serial, "R58M41XYZ") == 0);
    CHECK(strcmp(list.devices[3].serial, "emulator-5554") == 0);
}

static void test_adb_parse_reads_each_state(void)
{
    AdbDeviceList list;
    CHECK(adb_parse_devices_output(SAMPLE_OUTPUT, &list));
    CHECK(list.devices[0].state == ADB_DEVICE_READY);
    CHECK(list.devices[1].state == ADB_DEVICE_READY);
    CHECK(list.devices[2].state == ADB_DEVICE_UNAUTHORIZED);
    CHECK(list.devices[3].state == ADB_DEVICE_OFFLINE);
}

static void test_adb_parse_reports_unknown_state_as_other(void)
{
    AdbDeviceList list;
    CHECK(adb_parse_devices_output("List of devices attached\nABC123 recovery\n", &list));
    CHECK(list.count == 1);
    CHECK(list.devices[0].state == ADB_DEVICE_OTHER);
}

static void test_adb_parse_extracts_model_with_spaces(void)
{
    AdbDeviceList list;
    CHECK(adb_parse_devices_output(SAMPLE_OUTPUT, &list));
    CHECK(strcmp(list.devices[0].model, "Pixel 8") == 0);
    CHECK(strcmp(list.devices[1].model, "SM X710") == 0);
}

static void test_adb_parse_leaves_model_empty_when_missing(void)
{
    AdbDeviceList list;
    CHECK(adb_parse_devices_output(SAMPLE_OUTPUT, &list));
    CHECK(strcmp(list.devices[2].model, "") == 0);
    CHECK(strcmp(list.devices[3].model, "") == 0);
}

static void test_adb_parse_detects_wifi_devices(void)
{
    AdbDeviceList list;
    CHECK(adb_parse_devices_output(SAMPLE_OUTPUT, &list));
    CHECK(list.devices[0].connection == ADB_CONNECTION_USB);
    CHECK(list.devices[1].connection == ADB_CONNECTION_WIFI);
    CHECK(list.devices[2].connection == ADB_CONNECTION_USB);
    CHECK(list.devices[3].connection == ADB_CONNECTION_USB);
}

static void test_adb_parse_handles_windows_line_endings(void)
{
    AdbDeviceList list;
    CHECK(adb_parse_devices_output(WINDOWS_OUTPUT, &list));
    CHECK(list.count == 2);
    CHECK(strcmp(list.devices[0].model, "Pixel 8") == 0);
    /* The last word of a line must not keep the '\r'. */
    CHECK(strcmp(list.devices[1].serial, "emulator-5554") == 0);
    CHECK(list.devices[1].state == ADB_DEVICE_OFFLINE);
}

static void test_adb_parse_accepts_tab_separator(void)
{
    AdbDeviceList list;
    CHECK(adb_parse_devices_output("List of devices attached\nABC123\tdevice\n", &list));
    CHECK(list.count == 1);
    CHECK(strcmp(list.devices[0].serial, "ABC123") == 0);
    CHECK(list.devices[0].state == ADB_DEVICE_READY);
}

static void test_adb_parse_empty_output_gives_no_devices(void)
{
    AdbDeviceList list;
    list.count = 5;
    CHECK(adb_parse_devices_output("", &list));
    CHECK(list.count == 0);
    CHECK(adb_parse_devices_output("List of devices attached\n\n", &list));
    CHECK(list.count == 0);
}

static void test_adb_parse_last_line_without_line_break(void)
{
    AdbDeviceList list;
    CHECK(adb_parse_devices_output("List of devices attached\nABC123 device", &list));
    CHECK(list.count == 1);
    CHECK(strcmp(list.devices[0].serial, "ABC123") == 0);
}

static void test_adb_parse_stops_at_max_devices(void)
{
    char output[MANY_DEVICES_OUTPUT_SIZE];
    size_t used_length = 0;
    for (int device_number = 0; device_number < ADB_MAX_DEVICES + 4; device_number++) {
        int written = snprintf(&output[used_length], sizeof(output) - used_length,
                               "SERIAL%02d device\n", device_number);
        bool fits = written > 0 && (size_t)written < sizeof(output) - used_length;
        CHECK(fits);
        if (!fits) {
            return;   /* Stop before used_length runs past the buffer. */
        }
        used_length += (size_t)written;
    }

    AdbDeviceList list;
    CHECK(adb_parse_devices_output(output, &list));
    CHECK(list.count == ADB_MAX_DEVICES);
    CHECK(strcmp(list.devices[ADB_MAX_DEVICES - 1].serial, "SERIAL15") == 0);
}

static void test_adb_parse_rejects_null_arguments(void)
{
    AdbDeviceList list;
    CHECK(!adb_parse_devices_output(NULL, &list));
    CHECK(!adb_parse_devices_output(SAMPLE_OUTPUT, NULL));
}

static void test_adb_device_state_names(void)
{
    CHECK(strcmp(adb_device_state_name(ADB_DEVICE_READY), "ready") == 0);
    CHECK(strcmp(adb_device_state_name(ADB_DEVICE_UNAUTHORIZED), "unauthorized") == 0);
    CHECK(strcmp(adb_device_state_name(ADB_DEVICE_OFFLINE), "offline") == 0);
    CHECK(strcmp(adb_device_state_name(ADB_DEVICE_OTHER), "other") == 0);
}

static void test_adb_list_and_connect_reject_null_arguments(void)
{
    AdbDeviceList list;
    char message[64];
    CHECK(!adb_list_devices(NULL, &list));
    CHECK(!adb_list_devices("adb", NULL));
    CHECK(!adb_connect(NULL, "192.168.1.42:5555", message, sizeof(message)));
    CHECK(!adb_connect("adb", NULL, message, sizeof(message)));
    CHECK(!adb_connect("adb", "192.168.1.42:5555", NULL, sizeof(message)));
}

int main(void)
{
    RUN_TEST(test_adb_parse_finds_all_devices_and_skips_other_lines);
    RUN_TEST(test_adb_parse_reads_each_state);
    RUN_TEST(test_adb_parse_reports_unknown_state_as_other);
    RUN_TEST(test_adb_parse_extracts_model_with_spaces);
    RUN_TEST(test_adb_parse_leaves_model_empty_when_missing);
    RUN_TEST(test_adb_parse_detects_wifi_devices);
    RUN_TEST(test_adb_parse_handles_windows_line_endings);
    RUN_TEST(test_adb_parse_accepts_tab_separator);
    RUN_TEST(test_adb_parse_empty_output_gives_no_devices);
    RUN_TEST(test_adb_parse_last_line_without_line_break);
    RUN_TEST(test_adb_parse_stops_at_max_devices);
    RUN_TEST(test_adb_parse_rejects_null_arguments);
    RUN_TEST(test_adb_device_state_names);
    RUN_TEST(test_adb_list_and_connect_reject_null_arguments);
    return test_summary();
}
