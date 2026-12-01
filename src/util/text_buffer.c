/*
 * text_buffer.c - growing text with a size limit. See text_buffer.h.
 */
#include "util/text_buffer.h"

#include <stdlib.h>
#include <string.h>

/* First allocation size; the buffer doubles from here when it needs more room. */
#define TEXT_BUFFER_FIRST_CAPACITY 256

/*
 * Makes sure 'text' can hold 'needed_length' characters plus the '\0'.
 * Returns false if memory ran out (the buffer is unchanged in that case).
 */
static bool text_buffer_reserve(TextBuffer *buffer, size_t needed_length)
{
    size_t needed_capacity = needed_length + 1;
    if (needed_capacity <= buffer->capacity) {
        return true;
    }

    /* Grow by doubling so that many small appends do not each cause a realloc. */
    size_t new_capacity = buffer->capacity == 0 ? TEXT_BUFFER_FIRST_CAPACITY : buffer->capacity;
    while (new_capacity < needed_capacity) {
        new_capacity *= 2;
    }

    char *new_text = realloc(buffer->text, new_capacity * sizeof(*new_text));
    if (new_text == NULL) {
        return false;
    }

    buffer->text = new_text;
    buffer->capacity = new_capacity;
    return true;
}

/*
 * Returns how many bytes to remove from the start so the text fits in
 * max_length again. The cut is moved forward to just after a '\n' so the
 * log never starts with half a line.
 */
static size_t count_bytes_to_drop(const TextBuffer *buffer)
{
    size_t excess = buffer->length - buffer->max_length;
    const char *line_end = memchr(buffer->text + excess, '\n', buffer->length - excess);
    if (line_end == NULL) {
        return excess;   /* No line break left: cut exactly at the limit. */
    }
    return (size_t)(line_end - buffer->text) + 1;
}

/*
 * Removes the oldest lines if the text is longer than max_length.
 */
static void text_buffer_trim(TextBuffer *buffer)
{
    if (buffer->length <= buffer->max_length) {
        return;
    }

    size_t bytes_to_drop = count_bytes_to_drop(buffer);
    size_t bytes_to_keep = buffer->length - bytes_to_drop;

    /* memmove (not memcpy) because the source and destination overlap. */
    memmove(buffer->text, buffer->text + bytes_to_drop, bytes_to_keep);
    buffer->length = bytes_to_keep;
    buffer->text[buffer->length] = '\0';
}

void text_buffer_init(TextBuffer *buffer, size_t max_length)
{
    if (buffer == NULL) {
        return;
    }
    buffer->text = NULL;
    buffer->length = 0;
    buffer->capacity = 0;
    buffer->max_length = max_length;
}

bool text_buffer_append(TextBuffer *buffer, const char *bytes, size_t byte_count)
{
    if (buffer == NULL || bytes == NULL) {
        return false;
    }
    if (!text_buffer_reserve(buffer, buffer->length + byte_count)) {
        return false;
    }

    memcpy(buffer->text + buffer->length, bytes, byte_count);
    buffer->length += byte_count;
    buffer->text[buffer->length] = '\0';

    text_buffer_trim(buffer);
    return true;
}

const char *text_buffer_get_text(const TextBuffer *buffer)
{
    if (buffer == NULL || buffer->text == NULL) {
        return "";
    }
    return buffer->text;
}

void text_buffer_clear(TextBuffer *buffer)
{
    if (buffer == NULL) {
        return;
    }
    buffer->length = 0;
    if (buffer->text != NULL) {
        buffer->text[0] = '\0';
    }
}

void text_buffer_free(TextBuffer *buffer)
{
    if (buffer == NULL) {
        return;
    }
    free(buffer->text);
    buffer->text = NULL;
    buffer->length = 0;
    buffer->capacity = 0;
}
