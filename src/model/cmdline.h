/*
 * cmdline.h - turns the chosen options into scrcpy's command-line arguments.
 *
 * The result is a list of separate arguments (like argv), never one big
 * string: sys/process.c passes them to the operating system as they are, so
 * spaces in paths or window titles can never break the command.
 * cmdline_to_display_string() exists only to show the command to the user.
 *
 * Depends on model/options and util/. Never includes raylib.
 */
#ifndef SCRCPY_GUI_MODEL_CMDLINE_H
#define SCRCPY_GUI_MODEL_CMDLINE_H

#include <stdbool.h>
#include <stddef.h>

#include "model/options.h"
#include "util/string_list.h"

/*
 * Builds the list of scrcpy arguments for the current options.
 *
 * Only options that differ from scrcpy's own defaults are added, so the
 * command line stays short and readable. The program name ("scrcpy") is not
 * included; the list holds only the arguments.
 *
 * option_set:    the values chosen in the UI (read only).
 * device_serial: the device to mirror (added as "--serial=<serial>"), or
 *                NULL / "" to let scrcpy choose.
 * arguments_out: an initialized list; it is cleared first, then filled.
 *                The caller owns it and frees it with string_list_free().
 *
 * Returns true on success, false on a NULL argument, out of memory, or an
 * invalid value (a choice index outside the option's list, which can only
 * come from a damaged settings file).
 */
bool cmdline_build(const OptionSet *option_set, const char *device_serial,
                   StringList *arguments_out);

/*
 * Writes "scrcpy" followed by the arguments, separated by spaces, for display.
 * Arguments containing spaces are wrapped in double quotes.
 *
 * Returns true on success, false on a NULL argument or if the text did not fit
 * (the buffer then holds as much as fit, still '\0'-terminated).
 */
bool cmdline_to_display_string(const StringList *arguments, char *buffer, size_t buffer_size);

#endif /* SCRCPY_GUI_MODEL_CMDLINE_H */
