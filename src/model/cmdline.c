/*
 * cmdline.c - turns an OptionSet into scrcpy arguments, and arguments into a
 * readable command for display. See cmdline.h.
 *
 * Every argument uses the "--flag=value" form: it is one argv entry, so it
 * can never be split or misread, even when the value starts with '-'.
 */
#include "model/cmdline.h"

#include <stdio.h>

#include "util/text.h"

/*
 * A bool option adds its flag when its checkbox differs from the state that
 * means "scrcpy's default": checked for flags like --fullscreen, unchecked
 * for inverted flags like --no-audio.
 */
static bool cmdline_append_bool(const OptionDefinition *definition, const OptionValue *value,
                                StringList *arguments)
{
    if (value->bool_value != definition->flag_when_checked) {
        return true;
    }
    return string_list_append(arguments, definition->flag);
}

static bool cmdline_append_int(const OptionDefinition *definition, const OptionValue *value,
                               StringList *arguments)
{
    if (value->int_value == definition->omit_when_int) {
        return true;
    }
    const char *suffix = definition->value_suffix == NULL ? "" : definition->value_suffix;
    return string_list_append_format(arguments, "%s=%d%s", definition->flag,
                                     value->int_value, suffix);
}

/*
 * Returns false for an index outside the choice list: such a value can only
 * come from a corrupted settings file, and guessing a choice would hide it.
 */
static bool cmdline_append_choice(const OptionDefinition *definition, const OptionValue *value,
                                  StringList *arguments)
{
    int choice_index = value->choice_index;
    if (choice_index < 0 || choice_index >= definition->choice_count) {
        return false;
    }
    if (choice_index == definition->default_choice) {
        return true;
    }
    return string_list_append_format(arguments, "%s=%s", definition->flag,
                                     definition->choice_values[choice_index]);
}

static bool cmdline_append_text(const OptionDefinition *definition, const OptionValue *value,
                                StringList *arguments)
{
    if (text_is_empty(value->text_value)) {
        return true;
    }
    return string_list_append_format(arguments, "%s=%s", definition->flag, value->text_value);
}

/* Adds the argument for one option, if its value differs from scrcpy's default. */
static bool cmdline_append_option(const OptionDefinition *definition, const OptionValue *value,
                                  StringList *arguments)
{
    switch (definition->type) {
    case OPTION_TYPE_BOOL:
        return cmdline_append_bool(definition, value, arguments);
    case OPTION_TYPE_INT:
        return cmdline_append_int(definition, value, arguments);
    case OPTION_TYPE_CHOICE:
        return cmdline_append_choice(definition, value, arguments);
    case OPTION_TYPE_TEXT:
        return cmdline_append_text(definition, value, arguments);
    }
    return false;
}

bool cmdline_build(const OptionSet *option_set, const char *device_serial,
                   StringList *arguments_out)
{
    if (option_set == NULL || arguments_out == NULL) {
        return false;
    }
    string_list_clear(arguments_out);

    /* The serial goes first so the user sees at a glance which device is used. */
    bool has_serial = !text_is_empty(device_serial);
    if (has_serial && !string_list_append_format(arguments_out, "--serial=%s", device_serial)) {
        return false;
    }

    for (size_t option_index = 0; option_index < options_count(); option_index++) {
        const OptionDefinition *definition = options_get(option_index);
        const OptionValue *value = &option_set->values[option_index];
        if (!cmdline_append_option(definition, value, arguments_out)) {
            return false;
        }
    }
    return true;
}

/* The text being written by cmdline_to_display_string. */
typedef struct DisplayWriter {
    char *buffer;
    size_t buffer_size;
    size_t used_length;   /* Characters written so far, not counting '\0'. */
} DisplayWriter;

/*
 * Appends one word, preceded by 'separator' and quoted if it contains a space.
 * Returns false if it did not fit; snprintf then leaves the part that fit,
 * still terminated, which is what cmdline.h promises.
 */
static bool display_writer_append(DisplayWriter *writer, const char *separator,
                                  const char *word)
{
    const char *format = text_contains_char(word, ' ') ? "%s\"%s\"" : "%s%s";
    size_t space_left = writer->buffer_size - writer->used_length;
    int written = snprintf(&writer->buffer[writer->used_length], space_left, format,
                           separator, word);
    if (written < 0 || (size_t)written >= space_left) {
        return false;
    }
    writer->used_length += (size_t)written;
    return true;
}

bool cmdline_to_display_string(const StringList *arguments, char *buffer, size_t buffer_size)
{
    if (arguments == NULL || buffer == NULL || buffer_size == 0) {
        return false;
    }

    DisplayWriter writer = { .buffer = buffer, .buffer_size = buffer_size, .used_length = 0 };
    if (!display_writer_append(&writer, "", "scrcpy")) {
        return false;
    }
    for (size_t argument_index = 0; argument_index < arguments->count; argument_index++) {
        const char *argument = string_list_get(arguments, argument_index);
        if (!display_writer_append(&writer, " ", argument)) {
            return false;
        }
    }
    return true;
}
