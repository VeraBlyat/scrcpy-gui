/*
 * sample_view.c - TEMPORARY demo data for screenshots. See sample_view.h.
 */
#include "ui/sample_view.h"

#include "ui/theme.h"
#include "util/text.h"

static const DeviceRowView SAMPLE_VIEW_DEVICES[] = {
    { "Pixel 8", "35211FDH2000BQ", DEVICE_VIEW_USB, DEVICE_VIEW_RUNNING },
    { "Galaxy Tab S9", "192.168.1.42:5555", DEVICE_VIEW_WIFI, DEVICE_VIEW_READY },
    { "Unknown device", "R58M41XYZ", DEVICE_VIEW_USB, DEVICE_VIEW_UNAUTHORIZED },
};
#define SAMPLE_VIEW_DEVICE_COUNT (sizeof(SAMPLE_VIEW_DEVICES) / sizeof(SAMPLE_VIEW_DEVICES[0]))

#define SAMPLE_VIEW_SESSION_STATUS "running " THEME_GLYPH_MIDDLE_DOT " 00:12:43"

static const char SAMPLE_VIEW_LOG[] =
    "INFO: scrcpy 5.0.1 <https://github.com/Genymobile/scrcpy>\n"
    "scrcpy-server: 1 file pushed.\n"
    "[server] INFO: Device: [Google] google Pixel 8 (Android 15)\n"
    "INFO: Renderer: opengl\n"
    "INFO: Texture: 1080x2400";

void sample_view_fill(MainScreenState *state)
{
    if (state == NULL) {
        return;
    }
    for (size_t device_index = 0; device_index < SAMPLE_VIEW_DEVICE_COUNT; device_index++) {
        state->devices[device_index] = SAMPLE_VIEW_DEVICES[device_index];
    }
    state->device_count = SAMPLE_VIEW_DEVICE_COUNT;
    if (state->selected_device_index == MAIN_VIEW_NO_INDEX) {
        state->selected_device_index = 0;
    }

    SessionView *session = &state->sessions[0];
    session->source_index = 0;
    session->device_name = "Pixel 8";
    session->is_running = true;
    /* The fixed sample status always fits the buffer. */
    (void)text_copy(session->status_text, sizeof(session->status_text),
                    SAMPLE_VIEW_SESSION_STATUS);
    state->session_count = 1;

    state->log_text = SAMPLE_VIEW_LOG;
    state->log_device_name = "Pixel 8";
    state->status_message = "";
    state->is_command_visible = false;
    state->is_start_enabled = true;
}
