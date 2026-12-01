/*
 * process.h - starts other programs (scrcpy, adb) and reads their output.
 *
 * The same functions work on every system. The code behind them lives in
 * process_win32.c (CreateProcess and pipes) and process_posix.c (fork, exec
 * and pipes); CMake builds only the file for the current system.
 *
 * Arguments are always passed as a list, never through a shell, so no text
 * typed by the user can be run as a command.
 *
 * Depends only on util/. Never includes raylib.
 */
#ifndef SCRCPY_GUI_SYS_PROCESS_H
#define SCRCPY_GUI_SYS_PROCESS_H

#include <stdbool.h>
#include <stddef.h>

#include "util/string_list.h"
#include "util/text_buffer.h"

/* A running (or finished) program. The struct is defined in the system-specific
 * .c file, so other code can only use it through these functions. */
typedef struct Process Process;

/*
 * Starts 'program_path' with 'arguments'. Its standard output and standard
 * error are merged and can be read with process_read_output().
 * No console window is opened on Windows.
 *
 * program_path: full path of the program, or a bare name to look up in PATH.
 * arguments:    the arguments, without the program name. May be empty.
 *
 * Returns a new Process, or NULL if the program could not be started.
 * The caller owns it and must release it with process_free().
 */
Process *process_start(const char *program_path, const StringList *arguments);

/*
 * Reads whatever output is available right now, without waiting.
 *
 * buffer / buffer_size: where to put the bytes (not '\0'-terminated).
 * bytes_read_out:       receives how many bytes were written (0 if none were ready).
 *
 * Returns true on success (even when 0 bytes were ready), false on invalid
 * arguments or when the output can no longer be read (the program ended and
 * all output was already read).
 */
bool process_read_output(Process *process, char *buffer, size_t buffer_size,
                         size_t *bytes_read_out);

/*
 * Checks whether the program is still running, without waiting.
 *
 * exit_code_out: if the program has ended, receives its exit code. May be NULL.
 *
 * Returns true while it runs, false once it has ended (or if 'process' is NULL).
 */
bool process_is_running(Process *process, int *exit_code_out);

/*
 * Asks the program to stop (TerminateProcess on Windows, SIGTERM elsewhere).
 * Does nothing if it already ended. Does not free the Process.
 */
void process_stop(Process *process);

/*
 * Releases the Process. If the program is still running it is stopped first.
 * Accepts NULL.
 */
void process_free(Process *process);

/* A short command to run to completion with process_run_and_capture(). */
typedef struct ProcessCommand {
    const char *program_path;      /* Full path, or a bare name to look up in PATH. */
    const StringList *arguments;   /* Without the program name. May be empty. */
    int timeout_ms;                /* The program is stopped if it runs longer than this. */
} ProcessCommand;

/*
 * Runs a program to completion and collects all of its output.
 * Meant for short commands such as "adb devices -l" or "scrcpy --version".
 *
 * command:       what to run (read only).
 * output:        the combined standard output and error is APPENDED to it
 *                (it is not cleared first).
 * exit_code_out: receives the exit code. May be NULL.
 *
 * Returns true if the program ran and finished in time, false if it could
 * not be started, timed out, or an argument was invalid.
 */
bool process_run_and_capture(const ProcessCommand *command, TextBuffer *output,
                             int *exit_code_out);

#endif /* SCRCPY_GUI_SYS_PROCESS_H */
