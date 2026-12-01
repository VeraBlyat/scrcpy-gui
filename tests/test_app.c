/*
 * test_app.c - tests for app.c that need no phone, adb or scrcpy.
 *
 * The device list is filled by hand (as adb would fill it), so the tests can
 * check the app's decisions: what is selected, when Start is refused, and
 * which session the log panel shows.
 */
#include "test_framework.h"

#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "util/text.h"

/* A path that cannot exist, so no real program is ever started by a test. */
#define TEST_MISSING_PROGRAM "Z:/no/such/folder/scrcpy-missing.exe"

/*
 * Adds a device to the app's list the way adb_list_devices() would.
 */
static void add_device(App *app, const char *serial, AdbDeviceState state)
{
    AdbDevice *device = &app->devices.devices[app->devices.count];
    text_copy(device->serial, sizeof(device->serial), serial);
    text_copy(device->model, sizeof(device->model), "Test phone");
    device->state = state;
    device->connection = ADB_CONNECTION_USB;
    app->devices.count++;
}

/*
 * App is large (it holds every option value), so tests keep it on the heap
 * like main.c does.
 */
static App *create_test_app(void)
{
    App *app = malloc(sizeof(*app));
    if (app != NULL) {
        app_init(app);
        text_copy(app->settings.scrcpy_path, sizeof(app->settings.scrcpy_path),
                  TEST_MISSING_PROGRAM);
    }
    return app;
}

static void destroy_test_app(App *app)
{
    app_free(app);
    free(app);
}

static void test_app_init_has_no_selection_and_default_paths(void)
{
    App *app = create_test_app();
    CHECK(app != NULL);
    CHECK(app_selected_device(app) == NULL);
    CHECK(strcmp(app->settings.adb_path, "adb") == 0);
    CHECK(!app->settings.show_command_line);
    CHECK(app_log_session_index(app) == -1);
    destroy_test_app(app);
}

static void test_app_start_without_device_is_refused(void)
{
    App *app = create_test_app();
    CHECK(!app_start_session(app, 0.0));
    CHECK(!text_is_empty(app->status_message));
    destroy_test_app(app);
}

static void test_app_start_on_unauthorized_device_is_refused(void)
{
    App *app = create_test_app();
    add_device(app, "R58M41XYZ", ADB_DEVICE_UNAUTHORIZED);
    app->selected_device_index = 0;
    CHECK(!app_start_session(app, 0.0));
    CHECK(strstr(app->status_message, "not ready") != NULL);
    destroy_test_app(app);
}

static void test_app_start_with_missing_scrcpy_reports_it(void)
{
    App *app = create_test_app();
    add_device(app, "35211FDH2000BQ", ADB_DEVICE_READY);
    app->selected_device_index = 0;
    CHECK(!app_start_session(app, 0.0));
    CHECK(strstr(app->status_message, "Could not start scrcpy") != NULL);
    CHECK(app_log_session_index(app) == -1);
    destroy_test_app(app);
}

static void test_app_selected_device_rejects_stale_index(void)
{
    App *app = create_test_app();
    add_device(app, "35211FDH2000BQ", ADB_DEVICE_READY);
    app->selected_device_index = 5;   /* Left over from a longer device list. */
    CHECK(app_selected_device(app) == NULL);
    destroy_test_app(app);
}

static void test_app_command_preview_includes_serial(void)
{
    App *app = create_test_app();
    add_device(app, "35211FDH2000BQ", ADB_DEVICE_READY);
    app->selected_device_index = 0;
    char preview[256];
    CHECK(app_build_command_preview(app, preview, sizeof(preview)));
    CHECK(strcmp(preview, "scrcpy --serial=35211FDH2000BQ") == 0);
    destroy_test_app(app);
}

int main(void)
{
    RUN_TEST(test_app_init_has_no_selection_and_default_paths);
    RUN_TEST(test_app_start_without_device_is_refused);
    RUN_TEST(test_app_start_on_unauthorized_device_is_refused);
    RUN_TEST(test_app_start_with_missing_scrcpy_reports_it);
    RUN_TEST(test_app_selected_device_rejects_stale_index);
    RUN_TEST(test_app_command_preview_includes_serial);
    return test_summary();
}
