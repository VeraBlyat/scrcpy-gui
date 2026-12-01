/*
 * string_list.c - a growable list of owned strings. See string_list.h.
 */
#include "util/string_list.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The list starts with room for this many strings and doubles when full. */
#define STRING_LIST_FIRST_CAPACITY 8

/*
 * Makes sure there is room for at least one more string.
 * Returns false if memory ran out (the list is unchanged in that case).
 */
static bool string_list_reserve_one_more(StringList *list)
{
    if (list->count < list->capacity) {
        return true;
    }

    size_t new_capacity = list->capacity == 0 ? STRING_LIST_FIRST_CAPACITY : list->capacity * 2;

    /* realloc's result goes into a temporary pointer: if it fails, it returns
     * NULL but the old block is still valid and must not be lost. */
    char **new_items = realloc(list->items, new_capacity * sizeof(*new_items));
    if (new_items == NULL) {
        return false;
    }

    list->items = new_items;
    list->capacity = new_capacity;
    return true;
}

/*
 * Returns a newly allocated copy of 'text', or NULL if memory ran out.
 * (strdup is not part of standard C11, so we write our own.)
 */
static char *copy_string(const char *text)
{
    size_t size_with_terminator = strlen(text) + 1;
    char *copy = malloc(size_with_terminator * sizeof(*copy));
    if (copy == NULL) {
        return NULL;
    }
    memcpy(copy, text, size_with_terminator);
    return copy;
}

void string_list_init(StringList *list)
{
    if (list == NULL) {
        return;
    }
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
}

bool string_list_append(StringList *list, const char *text)
{
    if (list == NULL || text == NULL) {
        return false;
    }
    if (!string_list_reserve_one_more(list)) {
        return false;
    }

    char *copy = copy_string(text);
    if (copy == NULL) {
        return false;
    }

    list->items[list->count] = copy;
    list->count++;
    return true;
}

/*
 * Formats the text into a newly allocated string of exactly the right size.
 * Returns NULL on a formatting error or when memory ran out.
 */
static char *format_to_new_string(const char *format, va_list arguments)
{
    /* vsnprintf consumes the va_list, so measure with a copy and keep the
     * original for the real write. */
    va_list arguments_for_measuring;
    va_copy(arguments_for_measuring, arguments);
    int needed_length = vsnprintf(NULL, 0, format, arguments_for_measuring);
    va_end(arguments_for_measuring);

    if (needed_length < 0) {
        return NULL;
    }

    size_t buffer_size = (size_t)needed_length + 1;
    char *buffer = malloc(buffer_size * sizeof(*buffer));
    if (buffer == NULL) {
        return NULL;
    }

    vsnprintf(buffer, buffer_size, format, arguments);
    return buffer;
}

bool string_list_append_format(StringList *list, const char *format, ...)
{
    if (list == NULL || format == NULL) {
        return false;
    }

    va_list arguments;
    va_start(arguments, format);
    char *formatted_text = format_to_new_string(format, arguments);
    va_end(arguments);

    if (formatted_text == NULL) {
        return false;
    }

    bool appended = string_list_append(list, formatted_text);
    free(formatted_text);
    return appended;
}

const char *string_list_get(const StringList *list, size_t item_index)
{
    if (list == NULL || item_index >= list->count) {
        return NULL;
    }
    return list->items[item_index];
}

void string_list_clear(StringList *list)
{
    if (list == NULL) {
        return;
    }
    for (size_t item_index = 0; item_index < list->count; item_index++) {
        free(list->items[item_index]);
        list->items[item_index] = NULL;
    }
    list->count = 0;
}

void string_list_free(StringList *list)
{
    if (list == NULL) {
        return;
    }
    string_list_clear(list);
    free(list->items);
    list->items = NULL;
    list->capacity = 0;
}
