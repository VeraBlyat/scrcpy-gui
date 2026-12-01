/*
 * text_buffer.h - a growing block of text with a size limit.
 *
 * Used to collect the output of scrcpy and adb for the log panel. When the
 * text grows past its limit, the oldest whole lines are dropped, so a session
 * that runs for hours never uses more than 'max_length' bytes of memory.
 */
#ifndef SCRCPY_GUI_UTIL_TEXT_BUFFER_H
#define SCRCPY_GUI_UTIL_TEXT_BUFFER_H

#include <stdbool.h>
#include <stddef.h>

typedef struct TextBuffer {
    char *text;          /* The text, always '\0'-terminated once allocated. Owned. */
    size_t length;       /* Number of characters in 'text' (without the '\0'). */
    size_t capacity;     /* Bytes allocated for 'text'. */
    size_t max_length;   /* The text is trimmed to stay at or below this length. */
} TextBuffer;

/*
 * Prepares an empty buffer that will keep at most 'max_length' characters.
 * Does not allocate memory.
 */
void text_buffer_init(TextBuffer *buffer, size_t max_length);

/*
 * Adds 'byte_count' bytes from 'bytes' to the end of the text.
 * The bytes do not need to be '\0'-terminated. If the text becomes longer
 * than max_length, the oldest lines are removed.
 *
 * Returns true on success, false on invalid arguments or out of memory
 * (the buffer is unchanged in that case).
 */
bool text_buffer_append(TextBuffer *buffer, const char *bytes, size_t byte_count);

/*
 * Returns the current text. Never returns NULL (an empty buffer gives "").
 * The text belongs to the buffer and changes on the next append or clear.
 */
const char *text_buffer_get_text(const TextBuffer *buffer);

/*
 * Removes all text but keeps the buffer usable.
 */
void text_buffer_clear(TextBuffer *buffer);

/*
 * Frees the buffer's memory. The buffer is left empty and still usable.
 */
void text_buffer_free(TextBuffer *buffer);

#endif /* SCRCPY_GUI_UTIL_TEXT_BUFFER_H */
