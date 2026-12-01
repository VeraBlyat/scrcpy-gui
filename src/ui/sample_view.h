/*
 * sample_view.h - TEMPORARY demo data for the main screen (the devices,
 * session and log of the design mockup).
 *
 * Used by "scrcpy-gui --sample" so the look can be reviewed on a machine
 * without phones: it fills the views directly instead of app_bridge.c doing
 * it from a real App (a running session cannot be faked inside App, because
 * it needs a real scrcpy process). Remove once screenshots can be made with
 * real devices.
 */
#ifndef SCRCPY_GUI_UI_SAMPLE_VIEW_H
#define SCRCPY_GUI_UI_SAMPLE_VIEW_H

#include "ui/screen_main.h"

/*
 * Fills the "filled by the caller" part of 'state' with the sample devices,
 * one running session and its log. Keeps the user's device selection;
 * selects the first device when nothing is selected.
 */
void sample_view_fill(MainScreenState *state);

#endif /* SCRCPY_GUI_UI_SAMPLE_VIEW_H */
