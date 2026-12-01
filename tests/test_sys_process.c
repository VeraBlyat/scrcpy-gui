/*
 * test_sys_process.c - tests for sys/process.
 *
 * These tests start a real program: the helper tests/helpers/echo_args.c,
 * which prints its arguments as "[argument]" lines. CMake builds it and gives
 * its full path in the ECHO_ARGS_PROGRAM macro.
 */
#include "test_framework.h"

#include <stdbool.h>
#include <string.h>
#include <time.h>

#include "sys/process.h"
#include "util/string_list.h"
#include "util/text_buffer.h"

/* Most output kept from the helper in one test. */
#define TEST_OUTPUT_MAX_BYTES (64 * 1024)

/* Generous limit for the helper to print a few lines. */
#define TEST_RUN_TIMEOUT_MS 10000

/* The timeout used against "--sleep-seconds 5". */
#define TEST_SHORT_TIMEOUT_MS 500

/* If run_and_capture took this long, the timeout did not stop the helper. */
#define TEST_TIMEOUT_TOO_SLOW_SECONDS 4

/* How long the start/read/is_running loop may take before the test gives up. */
#define TEST_LOOP_LIMIT_SECONDS 10

/* Size of the buffer used with process_read_output(). */
#define TEST_READ_CHUNK_SIZE 256

/* A program name that cannot exist on any system. */
#define MISSING_PROGRAM "scrcpy_gui_test_program_that_does_not_exist"

/*
 * Removes every '\r' from the text in 'buffer'. On Windows the helper's
 * printf writes "\n" as "\r\n" (text mode); removing them lets one expected
 * text work on every system.
 */
static void remove_carriage_returns(TextBuffer *buffer)
{
    if (buffer->text == NULL) {
        return;   /* Nothing was ever appended. */
    }
    size_t write_index = 0;
    for (size_t read_index = 0; read_index < buffer->length; read_index++) {
        if (buffer->text[read_index] != '\r') {
            buffer->text[write_index] = buffer->text[read_index];
            write_index++;
        }
    }
    buffer->length = write_index;
    buffer->text[write_index] = '\0';
}

/*
 * Appends every text of the NULL-terminated 'argument_texts' to 'list_out'.
 */
static bool fill_arguments(StringList *list_out, const char *const *argument_texts)
{
    for (size_t argument_index = 0; argument_texts[argument_index] != NULL; argument_index++) {
        if (!string_list_append(list_out, argument_texts[argument_index])) {
            return false;
        }
    }
    return true;
}

/* Arguments that are easy to break when a command line is built by hand
 * (Windows): spaces, embedded quotes, a trailing backslash, a backslash
 * right before a quote, an empty argument, and plain path backslashes. */
static const char *const TRICKY_ARGUMENTS[] = {
    "plain",
    "with space",
    "say \"hi\"",
    "trailing\\",
    "back\\\"quote",
    "",
    "two\\\\ backslashes\\\\",
    "C:\\path\\to\\file",
    NULL
};

/* What echo_args prints for TRICKY_ARGUMENTS: each one exactly as given. */
static const char *const TRICKY_EXPECTED_OUTPUT =
    "[plain]\n"
    "[with space]\n"
    "[say \"hi\"]\n"
    "[trailing\\]\n"
    "[back\\\"quote]\n"
    "[]\n"
    "[two\\\\ backslashes\\\\]\n"
    "[C:\\path\\to\\file]\n";

static void test_process_round_trips_tricky_arguments(void)
{
    StringList arguments;
    string_list_init(&arguments);
    CHECK(fill_arguments(&arguments, TRICKY_ARGUMENTS));
    TextBuffer output;
    text_buffer_init(&output, TEST_OUTPUT_MAX_BYTES);
    int exit_code = -1;

    ProcessCommand command = {
        .program_path = ECHO_ARGS_PROGRAM,
        .arguments = &arguments,
        .timeout_ms = TEST_RUN_TIMEOUT_MS,
    };
    CHECK(process_run_and_capture(&command, &output, &exit_code));
    CHECK(exit_code == 0);
    remove_carriage_returns(&output);
    CHECK(strcmp(text_buffer_get_text(&output), TRICKY_EXPECTED_OUTPUT) == 0);

    text_buffer_free(&output);
    string_list_free(&arguments);
}

static void test_process_runs_without_arguments(void)
{
    StringList arguments;
    string_list_init(&arguments);
    TextBuffer output;
    text_buffer_init(&output, TEST_OUTPUT_MAX_BYTES);
    int exit_code = -1;

    ProcessCommand command = {
        .program_path = ECHO_ARGS_PROGRAM,
        .arguments = &arguments,
        .timeout_ms = TEST_RUN_TIMEOUT_MS,
    };
    CHECK(process_run_and_capture(&command, &output, &exit_code));
    CHECK(exit_code == 0);
    CHECK(strcmp(text_buffer_get_text(&output), "") == 0);

    text_buffer_free(&output);
}

static void test_process_timeout_stops_program(void)
{
    const char *const argument_texts[] = {"--sleep-seconds", "5", NULL};
    StringList arguments;
    string_list_init(&arguments);
    CHECK(fill_arguments(&arguments, argument_texts));
    TextBuffer output;
    text_buffer_init(&output, TEST_OUTPUT_MAX_BYTES);

    time_t start_time = time(NULL);
    ProcessCommand command = {
        .program_path = ECHO_ARGS_PROGRAM,
        .arguments = &arguments,
        .timeout_ms = TEST_SHORT_TIMEOUT_MS,
    };
    CHECK(!process_run_and_capture(&command, &output, NULL));
    /* time() counts whole seconds, so only a clearly late return is caught. */
    CHECK(difftime(time(NULL), start_time) < TEST_TIMEOUT_TOO_SLOW_SECONDS);

    text_buffer_free(&output);
    string_list_free(&arguments);
}

/*
 * Reads from 'process' until it has ended and its output is drained, or the
 * time limit passes. Returns true if the program ended in time.
 */
static bool read_until_end(Process *process, TextBuffer *output)
{
    char chunk[TEST_READ_CHUNK_SIZE];
    time_t start_time = time(NULL);
    while (difftime(time(NULL), start_time) < TEST_LOOP_LIMIT_SECONDS) {
        bool was_running = process_is_running(process, NULL);
        size_t bytes_read = 0;
        bool can_read = process_read_output(process, chunk, sizeof(chunk), &bytes_read);
        if (bytes_read > 0) {
            CHECK(text_buffer_append(output, chunk, bytes_read));
        }
        /* Done once the program had ended and nothing more came out. */
        if (!was_running && (!can_read || bytes_read == 0)) {
            return true;
        }
    }
    return false;
}

static void test_process_start_read_and_wait_loop(void)
{
    const char *const argument_texts[] = {"one", "two words", NULL};
    StringList arguments;
    string_list_init(&arguments);
    CHECK(fill_arguments(&arguments, argument_texts));
    TextBuffer output;
    text_buffer_init(&output, TEST_OUTPUT_MAX_BYTES);

    Process *process = process_start(ECHO_ARGS_PROGRAM, &arguments);
    CHECK(process != NULL);
    if (process != NULL) {
        CHECK(read_until_end(process, &output));
        int exit_code = -1;
        CHECK(!process_is_running(process, &exit_code));
        CHECK(exit_code == 0);
        process_free(process);
    }

    remove_carriage_returns(&output);
    CHECK(strcmp(text_buffer_get_text(&output), "[one]\n[two words]\n") == 0);
    text_buffer_free(&output);
    string_list_free(&arguments);
}

static void test_process_missing_program_fails(void)
{
    StringList arguments;
    string_list_init(&arguments);
    TextBuffer output;
    text_buffer_init(&output, TEST_OUTPUT_MAX_BYTES);

    CHECK(process_start(MISSING_PROGRAM, &arguments) == NULL);
    ProcessCommand command = {
        .program_path = MISSING_PROGRAM,
        .arguments = &arguments,
        .timeout_ms = TEST_RUN_TIMEOUT_MS,
    };
    CHECK(!process_run_and_capture(&command, &output, NULL));
    text_buffer_free(&output);
}

static void test_process_rejects_null_arguments(void)
{
    StringList arguments;
    string_list_init(&arguments);
    size_t bytes_read = 0;
    char chunk[TEST_READ_CHUNK_SIZE];

    CHECK(process_start(NULL, &arguments) == NULL);
    CHECK(process_start(ECHO_ARGS_PROGRAM, NULL) == NULL);
    CHECK(!process_read_output(NULL, chunk, sizeof(chunk), &bytes_read));
    CHECK(!process_is_running(NULL, NULL));
    process_stop(NULL);
    process_free(NULL);
}

static void test_process_run_and_capture_rejects_invalid_command(void)
{
    StringList arguments;
    string_list_init(&arguments);
    TextBuffer output;
    text_buffer_init(&output, TEST_OUTPUT_MAX_BYTES);
    ProcessCommand command = {
        .program_path = ECHO_ARGS_PROGRAM,
        .arguments = &arguments,
        .timeout_ms = TEST_RUN_TIMEOUT_MS,
    };
    CHECK(!process_run_and_capture(NULL, &output, NULL));
    CHECK(!process_run_and_capture(&command, NULL, NULL));
    command.program_path = NULL;
    CHECK(!process_run_and_capture(&command, &output, NULL));
    command.program_path = ECHO_ARGS_PROGRAM;
    command.arguments = NULL;
    CHECK(!process_run_and_capture(&command, &output, NULL));
    command.arguments = &arguments;
    command.timeout_ms = -1;
    CHECK(!process_run_and_capture(&command, &output, NULL));
    text_buffer_free(&output);
}

int main(void)
{
    RUN_TEST(test_process_round_trips_tricky_arguments);
    RUN_TEST(test_process_runs_without_arguments);
    RUN_TEST(test_process_timeout_stops_program);
    RUN_TEST(test_process_start_read_and_wait_loop);
    RUN_TEST(test_process_missing_program_fails);
    RUN_TEST(test_process_rejects_null_arguments);
    RUN_TEST(test_process_run_and_capture_rejects_invalid_command);
    return test_summary();
}
