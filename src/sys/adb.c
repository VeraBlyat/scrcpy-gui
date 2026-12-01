/*
 * adb.c - lists and connects Android devices through the adb program.
 * See adb.h for the description of each public function.
 *
 * The parsing of "adb devices -l" works on plain text and is split into
 * small steps (split lines -> parse one line -> parse state -> find model)
 * so each step can be read and tested on its own.
 * Running adb goes through sys/process, so this file has no OS code.
 */
#include "sys/adb.h"

#include <string.h>

#include "sys/process.h"
#include "util/string_list.h"
#include "util/text.h"
#include "util/text_buffer.h"

/* Longest line of "adb devices -l" output we look at; longer lines are cut
 * (a real device line is well under 200 characters). */
#define ADB_LINE_MAX 512

/* Most output kept from one adb command. adb's answers are a few lines. */
#define ADB_OUTPUT_MAX_BYTES (64 * 1024)

/* Characters that separate the words of a device line. adb pads the serial
 * with spaces, and some versions use a tab instead. */
#define ADB_WORD_SEPARATORS " \t"

/* ------------------------------------------------------------------------- */
/* Parsing "adb devices -l"                                                    */
/* ------------------------------------------------------------------------- */

/*
 * Copies the next word of 'line', starting at 'position', into 'word_out'
 * (cut short if it does not fit). Leading spaces and tabs are skipped.
 * Returns the position just after the word; 'word_out' is "" when no word is left.
 */
static size_t read_next_word(const char *line, size_t position, char *word_out, size_t word_size)
{
    position += strspn(&line[position], ADB_WORD_SEPARATORS);
    size_t word_length = strcspn(&line[position], ADB_WORD_SEPARATORS);

    /* Cutting a too-long word is fine: it is a serial or a model name,
     * and ADB_SERIAL_MAX / ADB_MODEL_MAX cut them later anyway. */
    size_t bytes_to_copy = word_length < word_size ? word_length : word_size - 1;
    memcpy(word_out, &line[position], bytes_to_copy);
    word_out[bytes_to_copy] = '\0';

    return position + word_length;
}

/*
 * Turns adb's state word into an AdbDeviceState.
 */
static AdbDeviceState parse_device_state(const char *state_word)
{
    if (strcmp(state_word, "device") == 0) {
        return ADB_DEVICE_READY;
    }
    if (strcmp(state_word, "unauthorized") == 0) {
        return ADB_DEVICE_UNAUTHORIZED;
    }
    if (strcmp(state_word, "offline") == 0) {
        return ADB_DEVICE_OFFLINE;
    }
    return ADB_DEVICE_OTHER;
}

/*
 * adb writes spaces in model names as underscores ("Pixel_8"); this puts
 * the spaces back so the name reads naturally in the UI.
 */
static void replace_underscores_with_spaces(char *text)
{
    for (size_t char_index = 0; text[char_index] != '\0'; char_index++) {
        if (text[char_index] == '_') {
            text[char_index] = ' ';
        }
    }
}

/*
 * Looks through the "key:value" words of 'line', from 'position' on, for
 * "model:" and copies its value into 'model_out' ("" if there is none).
 */
static void find_model(const char *line, size_t position, char *model_out, size_t model_size)
{
    const char *model_prefix = "model:";
    size_t prefix_length = strlen(model_prefix);
    char word[ADB_LINE_MAX];

    model_out[0] = '\0';
    position = read_next_word(line, position, word, sizeof(word));
    while (word[0] != '\0') {
        if (text_starts_with(word, model_prefix)) {
            /* A model name longer than ADB_MODEL_MAX is shown cut short. */
            text_copy(model_out, model_size, &word[prefix_length]);
            replace_underscores_with_spaces(model_out);
            return;
        }
        position = read_next_word(line, position, word, sizeof(word));
    }
}

/*
 * Returns true for lines that can never describe a device: blank lines,
 * the "List of devices attached" header and the daemon messages that start
 * with '*' (for example "* daemon not running; starting now at tcp:5037").
 */
static bool is_non_device_line(const char *line)
{
    size_t first_word_start = strspn(line, ADB_WORD_SEPARATORS);
    const char *first_word = &line[first_word_start];
    return first_word[0] == '\0'
        || first_word[0] == '*'
        || text_starts_with(first_word, "List of devices");
}

/*
 * Reads one device line such as
 *   "35211FDH2000BQ   device usb:1-1 product:shiba model:Pixel_8 transport_id:1"
 * into 'device_out'. Returns false if the line is not a device line.
 */
static bool parse_device_line(const char *line, AdbDevice *device_out)
{
    if (is_non_device_line(line)) {
        return false;
    }

    char serial[ADB_LINE_MAX];
    char state_word[ADB_LINE_MAX];
    size_t position = read_next_word(line, 0, serial, sizeof(serial));
    position = read_next_word(line, position, state_word, sizeof(state_word));
    if (state_word[0] == '\0') {
        return false;   /* A lone word is not a device line. */
    }

    /* A serial longer than ADB_SERIAL_MAX would be cut; such serials do not
     * exist in practice, and a cut one still shows which device it is. */
    text_copy(device_out->serial, sizeof(device_out->serial), serial);
    device_out->state = parse_device_state(state_word);
    /* Network devices are named "host:port"; USB serials never hold a ':'. */
    device_out->connection = text_contains_char(serial, ':') ? ADB_CONNECTION_WIFI
                                                             : ADB_CONNECTION_USB;
    find_model(line, position, device_out->model, sizeof(device_out->model));
    return true;
}

/*
 * Copies the line that starts at 'line_start' into 'line_out', without its
 * line break. Windows adb ends lines with "\r\n", so a '\r' before the '\n'
 * is dropped too. Returns the position of the next line.
 */
static size_t read_line(const char *text, size_t line_start, char *line_out, size_t line_size)
{
    size_t line_length = strcspn(&text[line_start], "\n");
    size_t next_line_start = line_start + line_length;
    if (text[next_line_start] == '\n') {
        next_line_start++;
    }

    if (line_length > 0 && text[line_start + line_length - 1] == '\r') {
        line_length--;
    }
    size_t bytes_to_copy = line_length < line_size ? line_length : line_size - 1;
    memcpy(line_out, &text[line_start], bytes_to_copy);
    line_out[bytes_to_copy] = '\0';

    return next_line_start;
}

bool adb_parse_devices_output(const char *output_text, AdbDeviceList *list_out)
{
    if (output_text == NULL || list_out == NULL) {
        return false;
    }

    list_out->count = 0;
    size_t line_start = 0;
    char line[ADB_LINE_MAX];
    while (output_text[line_start] != '\0' && list_out->count < ADB_MAX_DEVICES) {
        line_start = read_line(output_text, line_start, line, sizeof(line));
        AdbDevice *device = &list_out->devices[list_out->count];
        if (parse_device_line(line, device)) {
            list_out->count++;
        }
    }
    return true;
}

/* ------------------------------------------------------------------------- */
/* Running adb                                                                 */
/* ------------------------------------------------------------------------- */

/*
 * Runs adb with the NULL-terminated list 'argument_texts' and collects its
 * output into 'output' (an initialized buffer owned by the caller).
 * Returns true if adb ran and finished within ADB_COMMAND_TIMEOUT_MS.
 */
static bool run_adb(const char *adb_path, const char *const *argument_texts,
                    TextBuffer *output, int *exit_code_out)
{
    StringList arguments;
    string_list_init(&arguments);

    for (size_t argument_index = 0; argument_texts[argument_index] != NULL; argument_index++) {
        if (!string_list_append(&arguments, argument_texts[argument_index])) {
            string_list_free(&arguments);
            return false;
        }
    }

    ProcessCommand command = {
        .program_path = adb_path,
        .arguments = &arguments,
        .timeout_ms = ADB_COMMAND_TIMEOUT_MS,
    };
    bool has_run = process_run_and_capture(&command, output, exit_code_out);
    string_list_free(&arguments);
    return has_run;
}

bool adb_list_devices(const char *adb_path, AdbDeviceList *list_out)
{
    if (adb_path == NULL || list_out == NULL) {
        return false;
    }
    list_out->count = 0;

    const char *const argument_texts[] = {"devices", "-l", NULL};
    TextBuffer output;
    text_buffer_init(&output, ADB_OUTPUT_MAX_BYTES);
    int exit_code = -1;

    bool has_run = run_adb(adb_path, argument_texts, &output, &exit_code);
    bool is_parsed = has_run && exit_code == 0
        && adb_parse_devices_output(text_buffer_get_text(&output), list_out);

    text_buffer_free(&output);
    return is_parsed;
}

/*
 * Copies 'text' into 'destination' without the spaces and line breaks at
 * its start and end. A message too long for the buffer is cut, which is
 * acceptable: it is only shown to the user.
 */
static void copy_trimmed(char *destination, size_t destination_size, const char *text)
{
    const char *blank_characters = " \t\r\n";
    size_t start = strspn(text, blank_characters);
    size_t end = strlen(text);
    while (end > start && strchr(blank_characters, text[end - 1]) != NULL) {
        end--;
    }

    size_t trimmed_length = end - start;
    size_t bytes_to_copy = trimmed_length < destination_size ? trimmed_length
                                                              : destination_size - 1;
    memcpy(destination, &text[start], bytes_to_copy);
    destination[bytes_to_copy] = '\0';
}

bool adb_connect(const char *adb_path, const char *address,
                 char *message_out, size_t message_size)
{
    if (adb_path == NULL || address == NULL || message_out == NULL || message_size == 0) {
        return false;
    }

    const char *const argument_texts[] = {"connect", address, NULL};
    TextBuffer output;
    text_buffer_init(&output, ADB_OUTPUT_MAX_BYTES);

    /* The exit code is not used: older adb versions return 0 even when the
     * connection failed, so only the text tells the truth. "connected to"
     * also matches "already connected to", which is a success too. */
    bool has_run = run_adb(adb_path, argument_texts, &output, NULL);
    const char *output_text = text_buffer_get_text(&output);
    bool is_connected = has_run && strstr(output_text, "connected to") != NULL;

    if (has_run) {
        copy_trimmed(message_out, message_size, output_text);
    } else {
        copy_trimmed(message_out, message_size, "adb could not be run or did not answer.");
    }

    text_buffer_free(&output);
    return is_connected;
}

const char *adb_device_state_name(AdbDeviceState state)
{
    switch (state) {
    case ADB_DEVICE_READY:
        return "ready";
    case ADB_DEVICE_UNAUTHORIZED:
        return "unauthorized";
    case ADB_DEVICE_OFFLINE:
        return "offline";
    case ADB_DEVICE_OTHER:
        return "other";
    default:
        return "unknown";
    }
}
