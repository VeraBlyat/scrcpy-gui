/*
 * options.h - the table of scrcpy options shown in the GUI, and their values.
 *
 * Every scrcpy option the GUI offers is described once, in a constant table
 * in options.c (an OptionDefinition per option). The UI draws its widgets
 * from this table and cmdline.c turns the chosen values into scrcpy
 * arguments, so adding support for a new scrcpy flag means adding one row.
 *
 * The values the user picks are stored separately, in an OptionSet, at the
 * same index as their definition.
 *
 * Depends only on util/. Never includes raylib.
 */
#ifndef SCRCPY_GUI_MODEL_OPTIONS_H
#define SCRCPY_GUI_MODEL_OPTIONS_H

#include <stdbool.h>
#include <stddef.h>

/* Upper limit for the number of rows in the option table. */
#define OPTIONS_MAX_COUNT 128

/* Longest text value an option can hold (paths, window titles...), including '\0'. */
#define OPTION_TEXT_MAX 512

/* The tabs of the main window, in the order they appear. */
typedef enum OptionTab {
    OPTION_TAB_VIDEO,
    OPTION_TAB_AUDIO,
    OPTION_TAB_CONTROL,
    OPTION_TAB_WINDOW,
    OPTION_TAB_RECORDING,
    OPTION_TAB_CAMERA,
    OPTION_TAB_VIRTUAL_DISPLAY,
    OPTION_TAB_ADVANCED,
    OPTION_TAB_COUNT
} OptionTab;

/* What kind of value an option holds, which also decides its widget. */
typedef enum OptionType {
    OPTION_TYPE_BOOL,     /* Checkbox. */
    OPTION_TYPE_INT,      /* Slider or number box. */
    OPTION_TYPE_CHOICE,   /* Button group or dropdown: one of a fixed list. */
    OPTION_TYPE_TEXT      /* Text field (paths, titles, package names...). */
} OptionType;

/*
 * Describes one scrcpy option. Instances live only in the constant table in
 * options.c; nothing else creates them.
 */
typedef struct OptionDefinition {
    const char *id;         /* Stable key for the settings file, e.g. "video_bit_rate". */
    const char *label;      /* Text shown in the UI, e.g. "Bitrate". */
    const char *group;      /* Box the option is shown in, e.g. "Stream". */
    const char *help;       /* One sentence shown as a tooltip. */
    const char *flag;       /* scrcpy flag, e.g. "--video-bit-rate". */
    OptionTab tab;
    OptionType type;

    /* OPTION_TYPE_BOOL */
    bool default_bool;      /* Initial value of the checkbox. */
    bool flag_when_checked; /* true: add 'flag' when checked (e.g. --turn-screen-off).
                               false: add 'flag' when NOT checked (e.g. --no-audio). */

    /* OPTION_TYPE_INT */
    int default_int;
    int min_int;
    int max_int;
    int step_int;           /* Slider step. */
    const char *unit_label; /* Shown after the value in the UI, e.g. "Mbps". May be NULL. */
    const char *value_suffix; /* Added after the number in the argument, e.g. "M"
                                 gives "--video-bit-rate=8M". May be NULL. */
    int omit_when_int;      /* No argument is added when the value equals this
                               (scrcpy's own default, e.g. 0 = "no limit"). */

    /* OPTION_TYPE_CHOICE */
    const char *const *choice_values; /* Values passed to scrcpy, e.g. "h264". The
                                         default choice may be "" when it means
                                         "let scrcpy decide" (it is never sent). */
    const char *const *choice_labels; /* Matching texts for the UI, e.g. "H.264". */
    int choice_count;
    int default_choice;     /* Index of the initial choice. No argument is added
                               while this choice is selected. */

    /* OPTION_TYPE_TEXT: no extra fields. Empty text means "no argument". */
} OptionDefinition;

/* The value the user picked for one option. Only the field matching the
 * option's type is used. */
typedef struct OptionValue {
    bool bool_value;
    int int_value;
    int choice_index;
    char text_value[OPTION_TEXT_MAX];
} OptionValue;

/* The values for every option, at the same index as in the option table. */
typedef struct OptionSet {
    OptionValue values[OPTIONS_MAX_COUNT];
} OptionSet;

/*
 * Returns how many options are in the table.
 */
size_t options_count(void);

/*
 * Returns the definition at 'option_index', or NULL if the index is out of range.
 * The definition is constant and lives for the whole program.
 */
const OptionDefinition *options_get(size_t option_index);

/*
 * Finds an option by its id.
 * Returns true and writes its index to 'option_index_out' if found,
 * false if no option has that id (or an argument is NULL).
 */
bool options_find(const char *id, size_t *option_index_out);

/*
 * Sets every value in 'option_set' to its option's default.
 */
void options_reset_to_defaults(OptionSet *option_set);

/*
 * Returns the name of a tab as shown in the tab bar, e.g. "Virtual display".
 * Returns "" for an invalid tab.
 */
const char *options_tab_name(OptionTab tab);

/*
 * Writes the labels of a CHOICE option joined with ';' (e.g. "H.264;H.265;AV1"),
 * the format raygui's button groups and dropdowns expect.
 *
 * Returns true on success, false if the option is not a CHOICE option, an
 * argument is NULL, or the text did not fit in 'buffer'.
 */
bool options_join_choice_labels(const OptionDefinition *definition,
                                char *buffer, size_t buffer_size);

#endif /* SCRCPY_GUI_MODEL_OPTIONS_H */
