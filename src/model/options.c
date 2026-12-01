/*
 * options.c - the constant table of scrcpy options and the functions that read it.
 *
 * Each row describes one scrcpy flag: where the UI shows it, what kind of
 * widget it uses and which value is scrcpy's own default. cmdline.c reads the
 * same rows to build the command line, so a value equal to scrcpy's default
 * never produces an argument.
 *
 * Flags, value formats and defaults were checked against scrcpy's
 * app/src/cli.c and doc/*.md. See options.h for the description of each
 * public function.
 */
#include "model/options.h"

#include <stdio.h>
#include <string.h>

/*
 * Choice lists. Every array ends with a NULL entry that is NOT counted in
 * choice_count: it lets the tests prove that each array really holds
 * choice_count entries, which a plain literal count could not guarantee.
 *
 * The value of a row's default choice is never sent to scrcpy, so it may be
 * "" when scrcpy has no word for "let scrcpy decide".
 */

static const char *const MAX_SIZE_VALUES[] = {
    "0", "2560", "1920", "1600", "1280", "1024", "800", NULL
};
static const char *const MAX_SIZE_LABELS[] = {
    "No limit", "2560", "1920", "1600", "1280", "1024", "800", NULL
};

static const char *const VIDEO_CODEC_VALUES[] = { "h264", "h265", "av1", NULL };
static const char *const VIDEO_CODEC_LABELS[] = { "H.264", "H.265", "AV1", NULL };

static const char *const VIDEO_SOURCE_VALUES[] = { "display", "camera", NULL };
static const char *const VIDEO_SOURCE_LABELS[] = { "Display", "Camera", NULL };

/* Used by --capture-orientation and --display-orientation, which accept the
 * same values. "flip" applies a horizontal flip before the rotation. */
static const char *const ORIENTATION_VALUES[] = {
    "0", "90", "180", "270", "flip0", "flip90", "flip180", "flip270", NULL
};
static const char *const ORIENTATION_LABELS[] = {
    "0°", "90°", "180°", "270°", "Flip", "Flip 90°", "Flip 180°", "Flip 270°", NULL
};

/* --record-orientation accepts only plain rotations, no flips. */
static const char *const RECORD_ORIENTATION_VALUES[] = { "0", "90", "180", "270", NULL };
static const char *const RECORD_ORIENTATION_LABELS[] = { "0°", "90°", "180°", "270°", NULL };

/* scrcpy's default ("auto") picks "output", or "playback" when --audio-dup
 * is set. Keeping "auto" as the default avoids breaking --audio-dup. */
static const char *const AUDIO_SOURCE_VALUES[] = {
    "", "output", "playback", "mic", "mic-unprocessed", "mic-camcorder",
    "mic-voice-recognition", "mic-voice-communication", "voice-call",
    "voice-call-uplink", "voice-call-downlink", "voice-performance", NULL
};
static const char *const AUDIO_SOURCE_LABELS[] = {
    "Auto", "Output", "Playback", "Microphone", "Mic (unprocessed)", "Mic (camcorder)",
    "Mic (voice recognition)", "Mic (voice communication)", "Voice call",
    "Voice call (uplink)", "Voice call (downlink)", "Voice performance", NULL
};

static const char *const AUDIO_CODEC_VALUES[] = { "opus", "aac", "flac", "raw", NULL };
static const char *const AUDIO_CODEC_LABELS[] = { "Opus", "AAC", "FLAC", "Raw", NULL };

static const char *const KEYBOARD_MODE_VALUES[] = { "sdk", "uhid", "aoa", "disabled", NULL };
static const char *const KEYBOARD_MODE_LABELS[] = { "SDK", "UHID", "AOA", "Disabled", NULL };

static const char *const GAMEPAD_MODE_VALUES[] = { "disabled", "uhid", "aoa", NULL };
static const char *const GAMEPAD_MODE_LABELS[] = { "Disabled", "UHID", "AOA", NULL };

static const char *const SHORTCUT_MOD_VALUES[] = {
    "lalt,lsuper", "lctrl", "rctrl", "lalt", "ralt", "lsuper", "rsuper", NULL
};
static const char *const SHORTCUT_MOD_LABELS[] = {
    "LAlt or LSuper", "LCtrl", "RCtrl", "LAlt", "RAlt", "LSuper", "RSuper", NULL
};

static const char *const RECORD_FORMAT_VALUES[] = {
    "", "mp4", "mkv", "m4a", "mka", "opus", "aac", "flac", "wav", NULL
};
static const char *const RECORD_FORMAT_LABELS[] = {
    "Auto (from file name)", "MP4", "MKV", "M4A", "MKA", "Opus", "AAC", "FLAC", "WAV", NULL
};

static const OptionDefinition OPTION_TABLE[] = {
    /* ----- Video: Stream ----- */
    {
        .id = "video_enabled", .label = "Video", .group = "Stream",
        .help = "Mirror the device screen; uncheck to stream audio only.",
        .flag = "--no-video", .tab = OPTION_TAB_VIDEO, .type = OPTION_TYPE_BOOL,
        .default_bool = true, .flag_when_checked = false,
    },
    {
        .id = "max_size", .label = "Max size", .group = "Stream",
        .help = "Limit the larger side of the video, in pixels, to save bandwidth.",
        .flag = "--max-size", .tab = OPTION_TAB_VIDEO, .type = OPTION_TYPE_CHOICE,
        .choice_values = MAX_SIZE_VALUES, .choice_labels = MAX_SIZE_LABELS,
        .choice_count = 7, .default_choice = 0,
    },
    {
        .id = "video_bit_rate", .label = "Bitrate", .group = "Stream",
        .help = "Video encoding bit rate; higher looks better but needs more bandwidth.",
        .flag = "--video-bit-rate", .tab = OPTION_TAB_VIDEO, .type = OPTION_TYPE_INT,
        .default_int = 8, .min_int = 1, .max_int = 64, .step_int = 1,
        .unit_label = "Mbps", .value_suffix = "M", .omit_when_int = 8,
    },
    {
        .id = "max_fps", .label = "Max FPS", .group = "Stream",
        .help = "Limit the frame rate of the capture (0 means no limit).",
        .flag = "--max-fps", .tab = OPTION_TAB_VIDEO, .type = OPTION_TYPE_INT,
        .default_int = 0, .min_int = 0, .max_int = 240, .step_int = 1,
        .unit_label = "fps", .omit_when_int = 0,
    },
    {
        .id = "video_codec", .label = "Codec", .group = "Stream",
        .help = "Video codec used by the device encoder.",
        .flag = "--video-codec", .tab = OPTION_TAB_VIDEO, .type = OPTION_TYPE_CHOICE,
        .choice_values = VIDEO_CODEC_VALUES, .choice_labels = VIDEO_CODEC_LABELS,
        .choice_count = 3, .default_choice = 0,
    },
    {
        .id = "video_source", .label = "Source", .group = "Stream",
        .help = "Mirror the device display or one of its cameras (Android 12+).",
        .flag = "--video-source", .tab = OPTION_TAB_VIDEO, .type = OPTION_TYPE_CHOICE,
        .choice_values = VIDEO_SOURCE_VALUES, .choice_labels = VIDEO_SOURCE_LABELS,
        .choice_count = 2, .default_choice = 0,
    },
    {
        .id = "capture_orientation", .label = "Orientation", .group = "Stream",
        .help = "Rotate the captured picture clockwise, which also affects recordings.",
        .flag = "--capture-orientation", .tab = OPTION_TAB_VIDEO, .type = OPTION_TYPE_CHOICE,
        .choice_values = ORIENTATION_VALUES, .choice_labels = ORIENTATION_LABELS,
        .choice_count = 8, .default_choice = 0,
    },
    /* ----- Video: Device behaviour ----- */
    {
        .id = "turn_screen_off", .label = "Turn screen off", .group = "Device behaviour",
        .help = "Turn the device screen off as soon as mirroring starts.",
        .flag = "--turn-screen-off", .tab = OPTION_TAB_VIDEO, .type = OPTION_TYPE_BOOL,
        .default_bool = false, .flag_when_checked = true,
    },
    {
        .id = "stay_awake", .label = "Stay awake", .group = "Device behaviour",
        .help = "Keep the device awake while scrcpy runs and the device is plugged in.",
        .flag = "--stay-awake", .tab = OPTION_TAB_VIDEO, .type = OPTION_TYPE_BOOL,
        .default_bool = false, .flag_when_checked = true,
    },
    {
        .id = "show_touches", .label = "Show touches", .group = "Device behaviour",
        .help = "Show physical touches on the device screen while mirroring.",
        .flag = "--show-touches", .tab = OPTION_TAB_VIDEO, .type = OPTION_TYPE_BOOL,
        .default_bool = false, .flag_when_checked = true,
    },
    {
        .id = "power_off_on_close", .label = "Power off on close", .group = "Device behaviour",
        .help = "Turn the device screen off when scrcpy closes.",
        .flag = "--power-off-on-close", .tab = OPTION_TAB_VIDEO, .type = OPTION_TYPE_BOOL,
        .default_bool = false, .flag_when_checked = true,
    },
    {
        .id = "no_control", .label = "Read-only (no control)", .group = "Device behaviour",
        .help = "Mirror the device without sending any keyboard or mouse input to it.",
        .flag = "--no-control", .tab = OPTION_TAB_VIDEO, .type = OPTION_TYPE_BOOL,
        .default_bool = false, .flag_when_checked = true,
    },
    /* ----- Audio: Stream ----- */
    {
        .id = "audio_enabled", .label = "Audio", .group = "Stream",
        .help = "Forward the device audio to the computer (Android 11+).",
        .flag = "--no-audio", .tab = OPTION_TAB_AUDIO, .type = OPTION_TYPE_BOOL,
        .default_bool = true, .flag_when_checked = false,
    },
    {
        .id = "audio_source", .label = "Source", .group = "Stream",
        .help = "Which sound to capture; Auto uses the device output.",
        .flag = "--audio-source", .tab = OPTION_TAB_AUDIO, .type = OPTION_TYPE_CHOICE,
        .choice_values = AUDIO_SOURCE_VALUES, .choice_labels = AUDIO_SOURCE_LABELS,
        .choice_count = 12, .default_choice = 0,
    },
    {
        .id = "audio_codec", .label = "Codec", .group = "Stream",
        .help = "Audio codec used by the device encoder.",
        .flag = "--audio-codec", .tab = OPTION_TAB_AUDIO, .type = OPTION_TYPE_CHOICE,
        .choice_values = AUDIO_CODEC_VALUES, .choice_labels = AUDIO_CODEC_LABELS,
        .choice_count = 4, .default_choice = 0,
    },
    {
        .id = "audio_bit_rate", .label = "Bitrate", .group = "Stream",
        .help = "Audio encoding bit rate; ignored by the FLAC and Raw codecs.",
        .flag = "--audio-bit-rate", .tab = OPTION_TAB_AUDIO, .type = OPTION_TYPE_INT,
        .default_int = 128, .min_int = 16, .max_int = 512, .step_int = 16,
        .unit_label = "Kbps", .value_suffix = "K", .omit_when_int = 128,
    },
    {
        .id = "audio_buffer", .label = "Buffer", .group = "Stream",
        .help = "Audio buffering delay; lower means less latency but more glitches.",
        .flag = "--audio-buffer", .tab = OPTION_TAB_AUDIO, .type = OPTION_TYPE_INT,
        .default_int = 50, .min_int = 0, .max_int = 1000, .step_int = 10,
        .unit_label = "ms", .omit_when_int = 50,
    },
    /* ----- Audio: Playback ----- */
    {
        .id = "audio_dup", .label = "Keep audio on device", .group = "Playback",
        .help = "Keep playing the sound on the device while it is forwarded.",
        .flag = "--audio-dup", .tab = OPTION_TAB_AUDIO, .type = OPTION_TYPE_BOOL,
        .default_bool = false, .flag_when_checked = true,
    },
    {
        .id = "no_audio_playback", .label = "No playback on computer", .group = "Playback",
        .help = "Capture the audio without playing it on the computer, e.g. to record it.",
        .flag = "--no-audio-playback", .tab = OPTION_TAB_AUDIO, .type = OPTION_TYPE_BOOL,
        .default_bool = false, .flag_when_checked = true,
    },
    {
        .id = "require_audio", .label = "Require audio", .group = "Playback",
        .help = "Stop scrcpy if audio capture fails instead of mirroring video only.",
        .flag = "--require-audio", .tab = OPTION_TAB_AUDIO, .type = OPTION_TYPE_BOOL,
        .default_bool = false, .flag_when_checked = true,
    },
    /* ----- Control: Input devices ----- */
    {
        .id = "keyboard_mode", .label = "Keyboard", .group = "Input devices",
        .help = "How keyboard input is sent to the device.",
        .flag = "--keyboard", .tab = OPTION_TAB_CONTROL, .type = OPTION_TYPE_CHOICE,
        .choice_values = KEYBOARD_MODE_VALUES, .choice_labels = KEYBOARD_MODE_LABELS,
        .choice_count = 4, .default_choice = 0,
    },
    {
        /* Mouse modes are the same words as keyboard modes, so the lists are shared. */
        .id = "mouse_mode", .label = "Mouse", .group = "Input devices",
        .help = "How mouse input is sent to the device.",
        .flag = "--mouse", .tab = OPTION_TAB_CONTROL, .type = OPTION_TYPE_CHOICE,
        .choice_values = KEYBOARD_MODE_VALUES, .choice_labels = KEYBOARD_MODE_LABELS,
        .choice_count = 4, .default_choice = 0,
    },
    {
        .id = "gamepad_mode", .label = "Gamepad", .group = "Input devices",
        .help = "How gamepads connected to the computer are sent to the device.",
        .flag = "--gamepad", .tab = OPTION_TAB_CONTROL, .type = OPTION_TYPE_CHOICE,
        .choice_values = GAMEPAD_MODE_VALUES, .choice_labels = GAMEPAD_MODE_LABELS,
        .choice_count = 3, .default_choice = 0,
    },
    {
        .id = "shortcut_mod", .label = "Shortcut key", .group = "Input devices",
        .help = "Modifier key that starts scrcpy keyboard shortcuts.",
        .flag = "--shortcut-mod", .tab = OPTION_TAB_CONTROL, .type = OPTION_TYPE_CHOICE,
        .choice_values = SHORTCUT_MOD_VALUES, .choice_labels = SHORTCUT_MOD_LABELS,
        .choice_count = 7, .default_choice = 0,
    },
    {
        .id = "mouse_hover", .label = "Mouse hover", .group = "Input devices",
        .help = "Forward mouse movements without clicks to the device.",
        .flag = "--no-mouse-hover", .tab = OPTION_TAB_CONTROL, .type = OPTION_TYPE_BOOL,
        .default_bool = true, .flag_when_checked = false,
    },
    /* ----- Control: Keyboard & clipboard ----- */
    {
        .id = "prefer_text", .label = "Prefer text", .group = "Keyboard & clipboard",
        .help = "Send letters as text, which helps with accents but breaks game keys.",
        .flag = "--prefer-text", .tab = OPTION_TAB_CONTROL, .type = OPTION_TYPE_BOOL,
        .default_bool = false, .flag_when_checked = true,
    },
    {
        .id = "raw_key_events", .label = "Raw key events", .group = "Keyboard & clipboard",
        .help = "Send every key as a key event and never as text.",
        .flag = "--raw-key-events", .tab = OPTION_TAB_CONTROL, .type = OPTION_TYPE_BOOL,
        .default_bool = false, .flag_when_checked = true,
    },
    {
        .id = "no_key_repeat", .label = "No key repeat", .group = "Keyboard & clipboard",
        .help = "Do not send repeated key events while a key is held down.",
        .flag = "--no-key-repeat", .tab = OPTION_TAB_CONTROL, .type = OPTION_TYPE_BOOL,
        .default_bool = false, .flag_when_checked = true,
    },
    {
        .id = "clipboard_autosync", .label = "Clipboard sync", .group = "Keyboard & clipboard",
        .help = "Keep the computer and device clipboards in sync automatically.",
        .flag = "--no-clipboard-autosync", .tab = OPTION_TAB_CONTROL, .type = OPTION_TYPE_BOOL,
        .default_bool = true, .flag_when_checked = false,
    },
    {
        .id = "legacy_paste", .label = "Legacy paste", .group = "Keyboard & clipboard",
        .help = "Paste by typing the text as key events, for devices where Ctrl+V fails.",
        .flag = "--legacy-paste", .tab = OPTION_TAB_CONTROL, .type = OPTION_TYPE_BOOL,
        .default_bool = false, .flag_when_checked = true,
    },
    /* ----- Window: Placement ----- */
    {
        .id = "window_title", .label = "Title", .group = "Placement",
        .help = "Custom title of the scrcpy window (empty uses the device name).",
        .flag = "--window-title", .tab = OPTION_TAB_WINDOW, .type = OPTION_TYPE_TEXT,
    },
    {
        /* scrcpy's default position is "auto", which has no number. 0 stands
         * for "auto" here, so an exact position of 0 cannot be requested. */
        .id = "window_x", .label = "X", .group = "Placement",
        .help = "Initial horizontal position of the window (0 lets the system choose).",
        .flag = "--window-x", .tab = OPTION_TAB_WINDOW, .type = OPTION_TYPE_INT,
        .default_int = 0, .min_int = -3840, .max_int = 7680, .step_int = 10,
        .unit_label = "px", .omit_when_int = 0,
    },
    {
        .id = "window_y", .label = "Y", .group = "Placement",
        .help = "Initial vertical position of the window (0 lets the system choose).",
        .flag = "--window-y", .tab = OPTION_TAB_WINDOW, .type = OPTION_TYPE_INT,
        .default_int = 0, .min_int = -3840, .max_int = 7680, .step_int = 10,
        .unit_label = "px", .omit_when_int = 0,
    },
    {
        .id = "window_width", .label = "Width", .group = "Placement",
        .help = "Initial width of the window (0 fits it to the video).",
        .flag = "--window-width", .tab = OPTION_TAB_WINDOW, .type = OPTION_TYPE_INT,
        .default_int = 0, .min_int = 0, .max_int = 7680, .step_int = 10,
        .unit_label = "px", .omit_when_int = 0,
    },
    {
        .id = "window_height", .label = "Height", .group = "Placement",
        .help = "Initial height of the window (0 fits it to the video).",
        .flag = "--window-height", .tab = OPTION_TAB_WINDOW, .type = OPTION_TYPE_INT,
        .default_int = 0, .min_int = 0, .max_int = 7680, .step_int = 10,
        .unit_label = "px", .omit_when_int = 0,
    },
    {
        .id = "display_orientation", .label = "Rotation", .group = "Placement",
        .help = "Rotate the picture shown in the window clockwise, without affecting recordings.",
        .flag = "--display-orientation", .tab = OPTION_TAB_WINDOW, .type = OPTION_TYPE_CHOICE,
        .choice_values = ORIENTATION_VALUES, .choice_labels = ORIENTATION_LABELS,
        .choice_count = 8, .default_choice = 0,
    },
    /* ----- Window: Appearance ----- */
    {
        .id = "fullscreen", .label = "Fullscreen", .group = "Appearance",
        .help = "Start with the window in fullscreen.",
        .flag = "--fullscreen", .tab = OPTION_TAB_WINDOW, .type = OPTION_TYPE_BOOL,
        .default_bool = false, .flag_when_checked = true,
    },
    {
        .id = "always_on_top", .label = "Always on top", .group = "Appearance",
        .help = "Keep the scrcpy window above other windows.",
        .flag = "--always-on-top", .tab = OPTION_TAB_WINDOW, .type = OPTION_TYPE_BOOL,
        .default_bool = false, .flag_when_checked = true,
    },
    {
        .id = "window_borderless", .label = "Borderless", .group = "Appearance",
        .help = "Show the window without a title bar or borders.",
        .flag = "--window-borderless", .tab = OPTION_TAB_WINDOW, .type = OPTION_TYPE_BOOL,
        .default_bool = false, .flag_when_checked = true,
    },
    {
        .id = "disable_screensaver", .label = "Disable screensaver", .group = "Appearance",
        .help = "Prevent the computer screensaver from starting while scrcpy runs.",
        .flag = "--disable-screensaver", .tab = OPTION_TAB_WINDOW, .type = OPTION_TYPE_BOOL,
        .default_bool = false, .flag_when_checked = true,
    },
    {
        .id = "no_window", .label = "No window", .group = "Appearance",
        .help = "Run without a window, for example to only record or forward audio.",
        .flag = "--no-window", .tab = OPTION_TAB_WINDOW, .type = OPTION_TYPE_BOOL,
        .default_bool = false, .flag_when_checked = true,
    },
    /* ----- Recording: Record to file ----- */
    {
        .id = "record_file", .label = "File", .group = "Record to file",
        .help = "Record the stream to this file while mirroring (empty means no recording).",
        .flag = "--record", .tab = OPTION_TAB_RECORDING, .type = OPTION_TYPE_TEXT,
    },
    {
        .id = "record_format", .label = "Format", .group = "Record to file",
        .help = "Container format of the recording, normally taken from the file name.",
        .flag = "--record-format", .tab = OPTION_TAB_RECORDING, .type = OPTION_TYPE_CHOICE,
        .choice_values = RECORD_FORMAT_VALUES, .choice_labels = RECORD_FORMAT_LABELS,
        .choice_count = 9, .default_choice = 0,
    },
    {
        .id = "record_orientation", .label = "Orientation", .group = "Record to file",
        .help = "Rotate the recorded video clockwise.",
        .flag = "--record-orientation", .tab = OPTION_TAB_RECORDING, .type = OPTION_TYPE_CHOICE,
        .choice_values = RECORD_ORIENTATION_VALUES, .choice_labels = RECORD_ORIENTATION_LABELS,
        .choice_count = 4, .default_choice = 0,
    },
    {
        .id = "time_limit", .label = "Time limit", .group = "Record to file",
        .help = "Stop mirroring and recording after this many seconds (0 means no limit).",
        .flag = "--time-limit", .tab = OPTION_TAB_RECORDING, .type = OPTION_TYPE_INT,
        .default_int = 0, .min_int = 0, .max_int = 7200, .step_int = 10,
        .unit_label = "s", .omit_when_int = 0,
    },
    /* ----- Recording: While recording ----- */
    {
        .id = "no_video_playback", .label = "No video playback", .group = "While recording",
        .help = "Record without showing the video on the computer.",
        .flag = "--no-video-playback", .tab = OPTION_TAB_RECORDING, .type = OPTION_TYPE_BOOL,
        .default_bool = false, .flag_when_checked = true,
    },
};

_Static_assert(sizeof(OPTION_TABLE) / sizeof(OPTION_TABLE[0]) <= OPTIONS_MAX_COUNT,
               "The option table has more rows than an OptionSet can hold.");

/* Indexed by OptionTab, so the order must match the enum in options.h. */
static const char *const TAB_NAMES[OPTION_TAB_COUNT] = {
    "Video", "Audio", "Control", "Window", "Recording", "Camera", "Virtual display", "Advanced"
};

size_t options_count(void)
{
    return sizeof(OPTION_TABLE) / sizeof(OPTION_TABLE[0]);
}

const OptionDefinition *options_get(size_t option_index)
{
    if (option_index >= options_count()) {
        return NULL;
    }
    return &OPTION_TABLE[option_index];
}

bool options_find(const char *id, size_t *option_index_out)
{
    if (id == NULL || option_index_out == NULL) {
        return false;
    }
    for (size_t option_index = 0; option_index < options_count(); option_index++) {
        if (strcmp(OPTION_TABLE[option_index].id, id) == 0) {
            *option_index_out = option_index;
            return true;
        }
    }
    return false;
}

void options_reset_to_defaults(OptionSet *option_set)
{
    if (option_set == NULL) {
        return;
    }

    /* Clearing everything first also empties the text values and the unused
     * slots past the end of the table. */
    memset(option_set, 0, sizeof(*option_set));

    for (size_t option_index = 0; option_index < options_count(); option_index++) {
        const OptionDefinition *definition = &OPTION_TABLE[option_index];
        OptionValue *value = &option_set->values[option_index];
        value->bool_value = definition->default_bool;
        value->int_value = definition->default_int;
        value->choice_index = definition->default_choice;
    }
}

const char *options_tab_name(OptionTab tab)
{
    /* The enum may hold any int, so check both ends before indexing. */
    if ((int)tab < 0 || tab >= OPTION_TAB_COUNT) {
        return "";
    }
    return TAB_NAMES[tab];
}

bool options_join_choice_labels(const OptionDefinition *definition,
                                char *buffer, size_t buffer_size)
{
    if (definition == NULL || buffer == NULL || buffer_size == 0) {
        return false;
    }
    buffer[0] = '\0';
    if (definition->type != OPTION_TYPE_CHOICE) {
        return false;
    }

    size_t used_length = 0;
    for (int choice_index = 0; choice_index < definition->choice_count; choice_index++) {
        /* raygui separates the items with ';', so none goes before the first. */
        const char *separator = choice_index == 0 ? "" : ";";
        int written = snprintf(&buffer[used_length], buffer_size - used_length, "%s%s",
                               separator, definition->choice_labels[choice_index]);
        if (written < 0 || (size_t)written >= buffer_size - used_length) {
            return false;
        }
        used_length += (size_t)written;
    }
    return true;
}
