/*
 * text.c - safe C string helpers. See text.h for the description of each function.
 */
#include "util/text.h"

#include <string.h>

bool text_copy(char *destination, size_t destination_size, const char *source)
{
    if (destination == NULL || destination_size == 0) {
        return false;
    }
    if (source == NULL) {
        destination[0] = '\0';
        return false;
    }

    size_t source_length = strlen(source);
    bool fits = source_length < destination_size;

    /* Copy as much as fits, keeping the last byte free for '\0'. */
    size_t bytes_to_copy = fits ? source_length : destination_size - 1;
    memcpy(destination, source, bytes_to_copy);
    destination[bytes_to_copy] = '\0';

    return fits;
}

bool text_starts_with(const char *text, const char *prefix)
{
    if (text == NULL || prefix == NULL) {
        return false;
    }
    return strncmp(text, prefix, strlen(prefix)) == 0;
}

bool text_contains_char(const char *text, char wanted)
{
    if (text == NULL) {
        return false;
    }
    return strchr(text, wanted) != NULL;
}

bool text_is_empty(const char *text)
{
    return text == NULL || text[0] == '\0';
}
