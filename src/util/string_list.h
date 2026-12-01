/*
 * string_list.h - a growable list of strings.
 *
 * Used to hold the arguments passed to scrcpy and adb (the "argv" list), and
 * any other list of lines. The list owns copies of the strings it holds, so
 * the caller can free or reuse its own text right after adding it.
 *
 * Typical use:
 *
 *     StringList arguments;
 *     string_list_init(&arguments);
 *     if (!string_list_append(&arguments, "--max-fps=60")) {
 *         ... out of memory ...
 *     }
 *     ... use arguments.items[0 .. arguments.count - 1] ...
 *     string_list_free(&arguments);
 */
#ifndef SCRCPY_GUI_UTIL_STRING_LIST_H
#define SCRCPY_GUI_UTIL_STRING_LIST_H

#include <stdbool.h>
#include <stddef.h>

typedef struct StringList {
    char **items;      /* The strings. Owned by the list. */
    size_t count;      /* How many strings are in the list. */
    size_t capacity;   /* How many strings fit before the list must grow. */
} StringList;

/*
 * Prepares an empty list. Call this before any other function on the list.
 * Does not allocate memory.
 */
void string_list_init(StringList *list);

/*
 * Adds a copy of 'text' to the end of the list.
 *
 * Returns true on success, false if 'list' or 'text' is NULL or memory ran out.
 * On failure the list is left unchanged.
 */
bool string_list_append(StringList *list, const char *text);

/*
 * Adds a copy of the text built from 'format' (printf style) to the end of the list.
 *
 * Returns true on success, false on invalid arguments, a formatting error,
 * or out of memory. On failure the list is left unchanged.
 */
bool string_list_append_format(StringList *list, const char *format, ...);

/*
 * Returns the string at 'item_index', or NULL if the index is out of range.
 * The returned string still belongs to the list.
 */
const char *string_list_get(const StringList *list, size_t item_index);

/*
 * Removes all strings but keeps the list usable (it stays initialized).
 */
void string_list_clear(StringList *list);

/*
 * Frees every string and the list's own memory. The list is left empty and
 * can be used again without calling string_list_init().
 */
void string_list_free(StringList *list);

#endif /* SCRCPY_GUI_UTIL_STRING_LIST_H */
