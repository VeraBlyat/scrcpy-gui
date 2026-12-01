/*
 * echo_args.c - a tiny helper program used by test_sys_process.
 *
 * It prints each of its arguments on its own line, wrapped in brackets
 * ("[hello world]"), so the test can see exactly what arrived: an empty
 * argument shows as "[]" and spaces at the edges stay visible.
 *
 * With "--sleep-seconds N" as the first two arguments it waits N seconds
 * and prints nothing, which lets the test check timeouts.
 */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Exit code when "--sleep-seconds" is not followed by a valid number. */
#define ECHO_ARGS_BAD_USAGE_EXIT_CODE 2

/*
 * Waits 'seconds' seconds.
 *
 * Standard C11 has no sleep function (<threads.h> and its thrd_sleep are
 * optional and missing from some compilers), and this helper must build
 * with plain C on every system. So it loops on time(). That keeps one CPU
 * busy, which is acceptable for a test helper that the test stops early.
 */
static void wait_seconds(long seconds)
{
    time_t start_time = time(NULL);
    while (difftime(time(NULL), start_time) < (double)seconds) {
        /* Busy wait on purpose, see above. */
    }
}

/*
 * Reads 'text' as a whole, non-negative number of seconds.
 * Returns false if it is not one.
 */
static bool parse_seconds(const char *text, long *seconds_out)
{
    char *number_end = NULL;
    long seconds = strtol(text, &number_end, 10);
    if (number_end == text || *number_end != '\0' || seconds < 0) {
        return false;
    }
    *seconds_out = seconds;
    return true;
}

int main(int argument_count, char **argument_values)
{
    if (argument_count >= 2 && strcmp(argument_values[1], "--sleep-seconds") == 0) {
        long seconds = 0;
        if (argument_count != 3 || !parse_seconds(argument_values[2], &seconds)) {
            return ECHO_ARGS_BAD_USAGE_EXIT_CODE;
        }
        wait_seconds(seconds);
        return 0;
    }

    for (int argument_index = 1; argument_index < argument_count; argument_index++) {
        printf("[%s]\n", argument_values[argument_index]);
    }
    return 0;
}
