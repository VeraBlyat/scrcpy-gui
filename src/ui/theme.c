/*
 * theme.c - loads the fonts and copies the palette into raygui's style table.
 * See theme.h for the description of each public function.
 */
#include "ui/theme.h"

#include <stdio.h>

#include "raygui.h"

/* The fonts are rasterized at twice the largest text size: on a HiDPI screen
 * (200% scaling) each logical pixel is two real pixels, so the glyphs stay
 * sharp. On normal screens the bilinear filter shrinks them cleanly. */
#define THEME_FONT_LOAD_SIZE 32

#define THEME_FONT_PATH_MAX 1024
#define THEME_FONT_FOLDER "assets/fonts/"
#define THEME_FONT_REGULAR_FILE "IBMPlexMono-Regular.ttf"
#define THEME_FONT_SEMIBOLD_FILE "IBMPlexMono-SemiBold.ttf"

/* Printable ASCII: space (32) to tilde (126). */
#define THEME_FIRST_ASCII_CODEPOINT 32
#define THEME_LAST_ASCII_CODEPOINT 126
#define THEME_ASCII_CODEPOINT_COUNT \
    (THEME_LAST_ASCII_CODEPOINT - THEME_FIRST_ASCII_CODEPOINT + 1)

/* The non-ASCII characters the UI prints (see THEME_GLYPH_* in theme.h).
 * A font only contains the glyphs it was loaded with, so any character
 * missing here would be drawn as '?'. */
static const int THEME_EXTRA_CODEPOINTS[] = {
    0x25A0, /* filled square */
    0x25A1, /* empty square */
    0x2192, /* right arrow */
    0x2026, /* ellipsis */
    0x00B7, /* middle dot */
    0x00B0, /* degree sign */
};
#define THEME_EXTRA_CODEPOINT_COUNT \
    (sizeof(THEME_EXTRA_CODEPOINTS) / sizeof(THEME_EXTRA_CODEPOINTS[0]))
#define THEME_CODEPOINT_COUNT (THEME_ASCII_CODEPOINT_COUNT + THEME_EXTRA_CODEPOINT_COUNT)

/* raygui numbers its color properties 0 to 8 in this order:
 * border, base (fill) and text, for the normal, focused and pressed states. */
#define THEME_STATE_COLOR_COUNT 9

/* The colors of one raygui control in its normal, focused and pressed states. */
typedef struct ThemeControlColors {
    int control;                                    /* raygui control, e.g. BUTTON. */
    unsigned int colors[THEME_STATE_COLOR_COUNT];   /* In raygui's property order. */
} ThemeControlColors;

/* DEFAULT comes first: raygui copies DEFAULT colors into every control, so the
 * per-control rows after it only override what differs. */
static const ThemeControlColors THEME_CONTROL_COLORS[] = {
    { DEFAULT, {
        THEME_COLOR_BORDER, THEME_COLOR_BODY, THEME_COLOR_TEXT_PRIMARY,
        THEME_COLOR_BUTTON_HOVER, THEME_COLOR_SELECTED, THEME_COLOR_TEXT_STRONG,
        THEME_COLOR_ACCENT, THEME_COLOR_SELECTED, THEME_COLOR_TEXT_STRONG } },
    /* Label colors are also used for checkbox and slider side texts. */
    { LABEL, {
        THEME_COLOR_BORDER, THEME_COLOR_BODY, THEME_COLOR_TEXT_LABEL,
        THEME_COLOR_BORDER, THEME_COLOR_BODY, THEME_COLOR_TEXT_STRONG,
        THEME_COLOR_BORDER, THEME_COLOR_BODY, THEME_COLOR_TEXT_STRONG } },
    { BUTTON, {
        THEME_COLOR_BUTTON, THEME_COLOR_BUTTON, THEME_COLOR_TEXT_PRIMARY,
        THEME_COLOR_BUTTON_HOVER, THEME_COLOR_BUTTON_HOVER, THEME_COLOR_TEXT_STRONG,
        THEME_COLOR_BUTTON_HOVER, THEME_COLOR_SELECTED, THEME_COLOR_TEXT_STRONG } },
    /* Toggles form the button groups: the "pressed" colors mark the chosen item. */
    { TOGGLE, {
        THEME_COLOR_BUTTON, THEME_COLOR_INPUT, THEME_COLOR_TEXT_SECONDARY,
        THEME_COLOR_BUTTON_HOVER, THEME_COLOR_BODY, THEME_COLOR_TEXT_PRIMARY,
        THEME_COLOR_CHECKBOX, THEME_COLOR_SELECTED, THEME_COLOR_TEXT_STRONG } },
    /* Slider bar: base = track, pressed base and texts = the filled part. */
    { SLIDER, {
        THEME_COLOR_INPUT, THEME_COLOR_INPUT, THEME_COLOR_TEXT_LABEL,
        THEME_COLOR_INPUT, THEME_COLOR_INPUT, THEME_COLOR_ACCENT,
        THEME_COLOR_INPUT, THEME_COLOR_ACCENT, THEME_COLOR_ACCENT } },
    /* The checkbox fills its check mark with its text color. */
    { CHECKBOX, {
        THEME_COLOR_CHECKBOX, THEME_COLOR_INPUT, THEME_COLOR_ACCENT,
        THEME_COLOR_TEXT_PRIMARY, THEME_COLOR_INPUT, THEME_COLOR_ACCENT,
        THEME_COLOR_ACCENT, THEME_COLOR_INPUT, THEME_COLOR_ACCENT } },
    { DROPDOWNBOX, {
        THEME_COLOR_BUTTON, THEME_COLOR_INPUT, THEME_COLOR_TEXT_PRIMARY,
        THEME_COLOR_BUTTON_HOVER, THEME_COLOR_SELECTED, THEME_COLOR_TEXT_STRONG,
        THEME_COLOR_ACCENT, THEME_COLOR_SELECTED, THEME_COLOR_TEXT_STRONG } },
    { TEXTBOX, {
        THEME_COLOR_BUTTON, THEME_COLOR_INPUT, THEME_COLOR_TEXT_PRIMARY,
        THEME_COLOR_BUTTON_HOVER, THEME_COLOR_INPUT, THEME_COLOR_TEXT_PRIMARY,
        THEME_COLOR_ACCENT, THEME_COLOR_INPUT, THEME_COLOR_TEXT_STRONG } },
    /* Number fields look exactly like text fields. */
    { VALUEBOX, {
        THEME_COLOR_BUTTON, THEME_COLOR_INPUT, THEME_COLOR_TEXT_PRIMARY,
        THEME_COLOR_BUTTON_HOVER, THEME_COLOR_INPUT, THEME_COLOR_TEXT_PRIMARY,
        THEME_COLOR_ACCENT, THEME_COLOR_INPUT, THEME_COLOR_TEXT_STRONG } },
};
#define THEME_CONTROL_COLORS_COUNT \
    (sizeof(THEME_CONTROL_COLORS) / sizeof(THEME_CONTROL_COLORS[0]))

/* Spacing inside controls, in logical pixels. */
#define THEME_BORDER_WIDTH 1
#define THEME_INPUT_TEXT_PADDING 8
#define THEME_CHECKBOX_TEXT_PADDING 8
#define THEME_CHECK_MARK_PADDING 3
#define THEME_DROPDOWN_ARROW_PADDING 18
#define THEME_ICON_SCALE 1

static void theme_set_color(int control, int property, unsigned int rgba)
{
    /* raygui stores colors as ints in the same 0xRRGGBBAA layout. */
    GuiSetStyle(control, property, ColorToInt(GetColor(rgba)));
}

static void theme_apply_control_colors(const ThemeControlColors *control_colors)
{
    for (int property = 0; property < THEME_STATE_COLOR_COUNT; property++) {
        theme_set_color(control_colors->control, property, control_colors->colors[property]);
    }
}

static void theme_apply_default_properties(void)
{
    GuiSetStyle(DEFAULT, BORDER_WIDTH, THEME_BORDER_WIDTH);
    GuiSetStyle(DEFAULT, TEXT_SIZE, THEME_TEXT_SIZE);
    GuiSetStyle(DEFAULT, TEXT_SPACING, THEME_TEXT_SPACING);
    GuiSetStyle(DEFAULT, TEXT_LINE_SPACING, THEME_TEXT_LINE_SPACING);
    GuiSetStyle(DEFAULT, TEXT_ALIGNMENT_VERTICAL, TEXT_ALIGN_MIDDLE);
    theme_set_color(DEFAULT, LINE_COLOR, THEME_COLOR_BORDER);
    theme_set_color(DEFAULT, BACKGROUND_COLOR, THEME_COLOR_BODY);
    theme_set_color(DEFAULT, BORDER_COLOR_DISABLED, THEME_COLOR_BORDER);
    theme_set_color(DEFAULT, BASE_COLOR_DISABLED, THEME_COLOR_BODY);
    theme_set_color(DEFAULT, TEXT_COLOR_DISABLED, THEME_COLOR_TEXT_DISABLED);
}

static void theme_apply_control_properties(void)
{
    GuiSetStyle(TEXTBOX, TEXT_PADDING, THEME_INPUT_TEXT_PADDING);
    GuiSetStyle(TEXTBOX, TEXT_ALIGNMENT, TEXT_ALIGN_LEFT);
    GuiSetStyle(DROPDOWNBOX, TEXT_PADDING, THEME_INPUT_TEXT_PADDING);
    GuiSetStyle(DROPDOWNBOX, TEXT_ALIGNMENT, TEXT_ALIGN_LEFT);
    GuiSetStyle(DROPDOWNBOX, ARROW_PADDING, THEME_DROPDOWN_ARROW_PADDING);
    GuiSetStyle(DROPDOWNBOX, DROPDOWN_ITEMS_SPACING, 0);
    GuiSetStyle(CHECKBOX, TEXT_PADDING, THEME_CHECKBOX_TEXT_PADDING);
    GuiSetStyle(CHECKBOX, CHECK_PADDING, THEME_CHECK_MARK_PADDING);
    /* A slider width of 0 draws a filled bar instead of a small handle. */
    GuiSetStyle(SLIDER, SLIDER_WIDTH, 0);
    GuiSetStyle(SLIDER, SLIDER_PADDING, 0);
    GuiSetStyle(TOGGLE, GROUP_PADDING, 0);
    GuiSetStyle(TOGGLE, GROUP_WIDTH_FULL, 0);
    GuiSetIconScale(THEME_ICON_SCALE);
}

static bool theme_build_font_path(char *path, size_t path_size, const char *file_name)
{
    /* GetApplicationDirectory() ends with a path separator, and CMake copies
     * "assets" next to the program, so the fonts are found from any working
     * directory. */
    int written = snprintf(path, path_size, "%s%s%s",
                           GetApplicationDirectory(), THEME_FONT_FOLDER, file_name);
    return written >= 0 && (size_t)written < path_size;
}

static bool theme_load_font(const char *file_name, Font *font_out)
{
    char path[THEME_FONT_PATH_MAX];
    if (!theme_build_font_path(path, sizeof(path), file_name)) {
        return false;
    }

    int codepoints[THEME_CODEPOINT_COUNT];
    for (int ascii_index = 0; ascii_index < THEME_ASCII_CODEPOINT_COUNT; ascii_index++) {
        codepoints[ascii_index] = THEME_FIRST_ASCII_CODEPOINT + ascii_index;
    }
    for (int extra_index = 0; extra_index < THEME_EXTRA_CODEPOINT_COUNT; extra_index++) {
        codepoints[THEME_ASCII_CODEPOINT_COUNT + extra_index] = THEME_EXTRA_CODEPOINTS[extra_index];
    }

    Font font = LoadFontEx(path, THEME_FONT_LOAD_SIZE, codepoints, THEME_CODEPOINT_COUNT);
    /* LoadFontEx() returns an empty font (texture id 0) when the file is missing. */
    if (font.texture.id == 0 || !IsFontValid(font)) {
        return false;
    }
    /* The glyphs are drawn smaller than they were rasterized, which needs
     * bilinear filtering to avoid jagged letters. */
    SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
    *font_out = font;
    return true;
}

bool theme_load(Theme *theme)
{
    if (theme == NULL) {
        return false;
    }
    *theme = (Theme){ 0 };

    Font regular_font = { 0 };
    Font semibold_font = { 0 };
    if (!theme_load_font(THEME_FONT_REGULAR_FILE, &regular_font)) {
        return false;
    }
    if (!theme_load_font(THEME_FONT_SEMIBOLD_FILE, &semibold_font)) {
        UnloadFont(regular_font);
        return false;
    }

    theme->regular_font = regular_font;
    theme->semibold_font = semibold_font;
    theme->has_custom_fonts = true;
    return true;
}

void theme_apply(const Theme *theme)
{
    if (theme == NULL) {
        return;
    }
    for (size_t row_index = 0; row_index < THEME_CONTROL_COLORS_COUNT; row_index++) {
        theme_apply_control_colors(&THEME_CONTROL_COLORS[row_index]);
    }
    theme_apply_default_properties();
    theme_apply_control_properties();
    GuiSetFont(theme_font(theme, THEME_FONT_REGULAR));
    /* raylib's own multi-line text (the log, wrapped hints) uses the same
     * line spacing as raygui, so measured and drawn heights agree. */
    SetTextLineSpacing(THEME_TEXT_LINE_SPACING);
}

Font theme_font(const Theme *theme, ThemeFontWeight weight)
{
    if (theme == NULL || !theme->has_custom_fonts) {
        return GetFontDefault();
    }
    if (weight == THEME_FONT_SEMIBOLD) {
        return theme->semibold_font;
    }
    return theme->regular_font;
}

void theme_unload(Theme *theme)
{
    if (theme == NULL || !theme->has_custom_fonts) {
        return;
    }
    UnloadFont(theme->regular_font);
    UnloadFont(theme->semibold_font);
    *theme = (Theme){ 0 };
}
