/*
 * theme.h - colors, fonts and text sizes of the scrcpy-gui window.
 *
 * The look is dark and flat: no rounded corners, thin 1-pixel borders and the
 * IBM Plex Mono font. Every color used by the UI is named here, so screens
 * never write a raw color value. theme_apply() copies the palette into
 * raygui's style table, so raygui's own controls (buttons, text boxes,
 * sliders...) follow the same look as the parts the UI draws itself.
 *
 * Colors are written as 0xRRGGBBAA values, the format raylib's GetColor()
 * takes, so they can be used both with raygui's style table and for drawing.
 */
#ifndef SCRCPY_GUI_UI_THEME_H
#define SCRCPY_GUI_UI_THEME_H

#include <stdbool.h>

#include "raylib.h"

/* --- Surfaces (backgrounds), from darkest to lightest. --- */
#define THEME_COLOR_TITLE_BAR       0x1a1a1aff  /* Top bar and log background. */
#define THEME_COLOR_INPUT           0x1e1e1eff  /* Text fields, slider track, button groups. */
#define THEME_COLOR_FOOTER          0x222222ff  /* Footer panel (sessions and log). */
#define THEME_COLOR_SIDEBAR         0x262626ff  /* Device sidebar and tab bar. */
#define THEME_COLOR_BODY            0x2d2d2dff  /* Window body and the active tab. */
#define THEME_COLOR_PANEL           0x323232ff  /* Option group boxes and cards. */
#define THEME_COLOR_SELECTED        0x3a3a3aff  /* Selected item and hover. */
#define THEME_COLOR_BORDER          0x444444ff  /* Borders and divider lines. */
#define THEME_COLOR_BUTTON          0x4b4b4bff  /* Button fill and input outlines. */
#define THEME_COLOR_BUTTON_HOVER    0x5a5a5aff  /* Button under the mouse. */
#define THEME_COLOR_CHECKBOX        0x7a7a7aff  /* Checkbox outline. */

/* --- Text, from strongest to weakest. --- */
#define THEME_COLOR_TEXT_STRONG     0xffffffff  /* Titles and selected items. */
#define THEME_COLOR_TEXT_PRIMARY    0xe6e6e6ff  /* Normal text and values. */
#define THEME_COLOR_TEXT_LABEL      0xc8c8c8ff  /* Option labels. */
#define THEME_COLOR_TEXT_TAB        0xc2c2c2ff  /* Inactive tabs. */
#define THEME_COLOR_TEXT_SECONDARY  0xb5b5b5ff  /* Headings, serial numbers, log text. */
#define THEME_COLOR_TEXT_DISABLED   0xa0a0a0ff  /* Disabled controls and placeholders. */

/* --- Accent and status colors. --- */
#define THEME_COLOR_ACCENT          0x5cc98bff  /* Start button, checks, slider fill, "running". */
#define THEME_COLOR_ACCENT_HOVER    0x74d6a0ff  /* Accent button under the mouse (lighter). */
#define THEME_COLOR_ACCENT_PRESSED  0x4aae75ff  /* Accent button being pressed (darker). */
#define THEME_COLOR_ON_ACCENT       0x0f2418ff  /* Text drawn on top of the accent color. */
#define THEME_COLOR_WARNING         0xf0b35aff  /* "unauthorized" device state. */
#define THEME_COLOR_WARNING_HINT    0xd9c39aff  /* Help text under a warning. */
#define THEME_COLOR_STOP            0x5a2a2aff  /* Stop/Restart button fill. */
#define THEME_COLOR_STOP_HOVER      0x6e3333ff  /* Stop/Restart button under the mouse. */
#define THEME_COLOR_STOP_BORDER     0x8a3d3dff  /* Stop/Restart button border. */
#define THEME_COLOR_STOP_TEXT       0xffd9d9ff  /* Stop/Restart button text. */

/* --- Text sizes in pixels (logical pixels: HiDPI scaling is done by raylib). --- */
#define THEME_TEXT_SIZE             15  /* Default size used by every raygui control. */
#define THEME_TEXT_SIZE_SMALL       13  /* Headings, secondary lines and the log. */
#define THEME_TEXT_SIZE_TITLE       16  /* Application title in the top bar. */
#define THEME_TEXT_SPACING          0   /* Extra space between letters (mono font). */
#define THEME_TEXT_LINE_SPACING     4   /* Extra space between lines of multi-line text. */

/* --- Text pieces outside ASCII, written as UTF-8 bytes so the source stays
 *     plain ASCII (MSVC misreads UTF-8 source files on some code pages). --- */
/* U+25A0 and U+25A1 (the running/ready squares) are requested when the font
 * is loaded, but IBM Plex Mono has no glyph for them, so the UI draws them
 * as shapes instead (see widgets_draw_marked_text()). */
#define THEME_GLYPH_ARROW           "\xE2\x86\x92"  /* U+2192, as in "USB -> Wi-Fi". */
#define THEME_GLYPH_ELLIPSIS        "\xE2\x80\xA6"  /* U+2026, placeholders. */
#define THEME_GLYPH_MIDDLE_DOT      "\xC2\xB7"      /* U+00B7, separates facts. */
#define THEME_GLYPH_DEGREE          "\xC2\xB0"      /* U+00B0, rotation angles. */

/* Which of the two loaded fonts to draw with. */
typedef enum ThemeFontWeight {
    THEME_FONT_REGULAR = 0,
    THEME_FONT_SEMIBOLD
} ThemeFontWeight;

/* The fonts used by the UI. Owned by the Theme; freed with theme_unload(). */
typedef struct Theme {
    Font regular_font;     /* Body text; also given to raygui. */
    Font semibold_font;    /* Titles and headings. */
    bool has_custom_fonts; /* False when the font files could not be loaded. */
} Theme;

/*
 * Loads the IBM Plex Mono fonts from the "assets/fonts" folder next to the
 * program. Must be called after InitWindow() (fonts are GPU textures).
 *
 * theme: receives the fonts. Free them with theme_unload().
 *
 * Returns true when both fonts were loaded. On failure raylib's built-in
 * font is used instead, so the UI still works, and false is returned so the
 * caller can report the problem.
 */
bool theme_load(Theme *theme);

/*
 * Copies the palette, the text sizes and the regular font into raygui's
 * global style, so every raygui control drawn afterwards uses this theme.
 *
 * theme: the loaded fonts (read only).
 */
void theme_apply(const Theme *theme);

/*
 * Returns the font for the given weight. Falls back to the regular font,
 * and to raylib's built-in font when no custom font was loaded.
 */
Font theme_font(const Theme *theme, ThemeFontWeight weight);

/*
 * Frees the fonts loaded by theme_load(). The theme is left empty.
 * Must be called before CloseWindow().
 */
void theme_unload(Theme *theme);

#endif /* SCRCPY_GUI_UI_THEME_H */
