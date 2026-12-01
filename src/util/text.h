/*
 * text.h - small, safe helpers for C strings.
 *
 * The C standard library makes it easy to overflow a buffer (strcpy, strcat,
 * sprintf). These helpers always receive the buffer size, always leave a
 * terminating '\0', and tell the caller when the text did not fit.
 *
 * Used by every other module. Depends only on the C standard library.
 */
#ifndef SCRCPY_GUI_UTIL_TEXT_H
#define SCRCPY_GUI_UTIL_TEXT_H

#include <stdbool.h>
#include <stddef.h>

/*
 * Copies 'source' into 'destination'.
 *
 * destination:      the buffer to write into.
 * destination_size: the size of that buffer in bytes (including room for '\0').
 * source:           the text to copy.
 *
 * The result is always terminated with '\0', even when the text is cut short.
 * Returns true if the whole text fit, false if it was truncated or an
 * argument was invalid (NULL pointer or zero size).
 */
bool text_copy(char *destination, size_t destination_size, const char *source);

/*
 * Returns true if 'text' begins with 'prefix'.
 * Returns false if either argument is NULL.
 */
bool text_starts_with(const char *text, const char *prefix);

/*
 * Returns true if 'text' contains the character 'wanted'.
 * Returns false if 'text' is NULL.
 */
bool text_contains_char(const char *text, char wanted);

/*
 * Returns true if 'text' is NULL or has no characters.
 */
bool text_is_empty(const char *text);

#endif /* SCRCPY_GUI_UTIL_TEXT_H */
