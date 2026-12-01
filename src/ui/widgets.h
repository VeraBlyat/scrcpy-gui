/*
 * widgets.h - reusable pieces of the scrcpy-gui window, built on raygui.
 *
 * Three groups of functions:
 *
 * - Drawing helpers: text (plain, wrapped, or with a status marker), flat
 *   boxes, section boxes, scroll handling and scroll indicators.
 * - Single controls: widgets_button() (normal, accent or stop colors; pass
 *   GuiIconText(ICON_..., "text") as its text for an icon), text fields,
 *   number fields and dropdowns. Text, number fields and dropdowns use the
 *   "active widget id" of the UiContext for raygui's edit mode (see
 *   ui_context.h), and an open dropdown is drawn last through the overlay
 *   queue (see overlay.h).
 * - Option rows: one row of an option panel, made of a label column
 *   (WIDGETS_LABEL_WIDTH wide) and a control. Each row function starts its
 *   own row in the given Layout, so a panel is just a list of row calls:
 *
 *       bool is_enabled = true;
 *       float bitrate = 8.0f;
 *       SliderSpec bitrate_slider = { &bitrate, 1.0f, 64.0f, "8 Mbps" };
 *       Rectangle content = widgets_section_box(ui, bounds, "Stream");
 *       Layout layout = layout_begin(content, LAYOUT_SPACING);
 *       widgets_checkbox_row(ui, &layout, "Video", &is_enabled);
 *       widgets_slider_row(ui, &layout, "Bitrate", &bitrate_slider);
 *
 * All functions draw immediately and return what the user did this frame.
 */
#ifndef SCRCPY_GUI_UI_WIDGETS_H
#define SCRCPY_GUI_UI_WIDGETS_H

#include <stdbool.h>

#include "raylib.h"
#include "ui/layout.h"
#include "ui/theme.h"
#include "ui/ui_context.h"

/* Sizes shared by every option row, in logical pixels. */
#define WIDGETS_ROW_HEIGHT 28.0f
#define WIDGETS_LABEL_WIDTH 140.0f
#define WIDGETS_SECTION_TITLE_HEIGHT 24.0f

/* How a piece of text is drawn. Colors are THEME_COLOR_* values. */
typedef struct TextStyle {
    ThemeFontWeight weight;
    float size;          /* Text height in logical pixels. */
    unsigned int color;  /* 0xRRGGBBAA. */
    int alignment;       /* raygui TEXT_ALIGN_LEFT, _CENTER or _RIGHT. */
} TextStyle;

/* A small square drawn before a status text ("running", "ready").
 * Drawn as a shape: IBM Plex Mono has no glyphs for U+25A0 / U+25A1. */
typedef enum WidgetMarker {
    WIDGET_MARKER_NONE = 0,  /* No square, text only. */
    WIDGET_MARKER_FILLED,    /* Filled square, like U+25A0. */
    WIDGET_MARKER_EMPTY      /* Outlined square, like U+25A1. */
} WidgetMarker;

/* A status text with its marker. */
typedef struct MarkedText {
    WidgetMarker marker;
    const char *text;
} MarkedText;

/* The color sets a button can use. */
typedef enum WidgetButtonKind {
    WIDGET_BUTTON_NORMAL = 0, /* Grey button. */
    WIDGET_BUTTON_ACCENT,     /* Main action, e.g. "Start mirroring". */
    WIDGET_BUTTON_STOP,       /* Stopping or restarting a running session. */
    WIDGET_BUTTON_KIND_COUNT
} WidgetButtonKind;

/* A single-line text field. */
typedef struct TextField {
    int widget_id;           /* Unique id for the active-widget mechanism. */
    char *text;              /* The edited text, '\0'-terminated. Not owned. */
    int text_size;           /* Size of the 'text' buffer in bytes (raygui takes an int). */
    const char *placeholder; /* Grey hint shown while empty, or NULL. */
} TextField;

/* A dropdown list. Items are separated by ';' ("H.264;H.265;AV1"). */
typedef struct Dropdown {
    int widget_id;           /* Unique id for the active-widget mechanism. */
    const char *items;       /* Copied when the list opens, so a temporary buffer is fine. */
    int *selected_index;     /* The chosen item. Not owned. */
} Dropdown;

/* A whole-number field (raygui value box), for numbers with a wide range. */
typedef struct NumberField {
    int widget_id;           /* Unique id for the active-widget mechanism. */
    int *value;              /* The edited number. Not owned. */
    int min_value;           /* The value is clamped to this range when editing ends. */
    int max_value;
    const char *unit_text;   /* Shown right of the field, e.g. "px". May be NULL. */
} NumberField;

/* A row of toggle buttons where exactly one is chosen. */
typedef struct ToggleGroup {
    const char *items;       /* Item texts separated by ';'. */
    int *selected_index;     /* The chosen item. Not owned. */
} ToggleGroup;

/* A horizontal slider with its value written next to it. */
typedef struct SliderSpec {
    float *value;            /* The current value. Not owned. */
    float min_value;
    float max_value;
    const char *value_text;  /* What to show right of the slider, e.g. "8 Mbps". */
} SliderSpec;

/*
 * Draws 'text' inside 'bounds', vertically centered, with the given style.
 * ui: gives the fonts. Text that does not fit is not cut.
 */
void widgets_draw_text(const UiContext *ui, Rectangle bounds, const char *text,
                       const TextStyle *style);

/*
 * Draws a status line: the marker square (in the text color, sized to the
 * text), then the text. Same placement rules as widgets_draw_text().
 */
void widgets_draw_marked_text(const UiContext *ui, Rectangle bounds, const MarkedText *marked,
                              const TextStyle *style);

/*
 * Draws 'text' from the top-left of 'bounds', breaking lines at spaces so
 * they fit bounds.width. Returns the height of the drawn text.
 */
float widgets_draw_wrapped_text(const UiContext *ui, Rectangle bounds, const char *text,
                                const TextStyle *style);

/*
 * Returns the height 'text' takes when wrapped to 'max_width' (see
 * widgets_draw_wrapped_text()).
 */
float widgets_measure_wrapped_text(const UiContext *ui, float max_width, const char *text,
                                   const TextStyle *style);

/*
 * Returns the width in pixels that 'text' takes when drawn with 'style'.
 */
float widgets_measure_text(const UiContext *ui, const char *text, const TextStyle *style);

/*
 * Draws a flat rectangle filled with 'fill_color' and a 1-pixel border in
 * 'border_color' (both THEME_COLOR_* values).
 */
void widgets_draw_box(Rectangle bounds, unsigned int fill_color, unsigned int border_color);

/*
 * Draws a button with the colors of 'kind'. 'text' may start with a raygui
 * icon code made with GuiIconText(). Returns true when it was clicked.
 */
bool widgets_button(Rectangle bounds, const char *text, WidgetButtonKind kind);

/*
 * Draws a text field. Clicking it starts editing (and ends editing anywhere
 * else); Enter or a click outside ends editing.
 * Returns true on the frame the user pressed Enter in it.
 */
bool widgets_text_field(UiContext *ui, Rectangle bounds, const TextField *field);

/*
 * Draws a number field. Works like widgets_text_field(): click to edit,
 * Enter or a click outside to finish (the value is then clamped).
 */
void widgets_number_field(UiContext *ui, Rectangle bounds, const NumberField *field);

/*
 * Draws a dropdown box. When the user opens it, the list is drawn on top of
 * everything at the end of the frame (see overlay.h) and the chosen index is
 * written to *dropdown->selected_index then.
 */
void widgets_dropdown(UiContext *ui, Rectangle bounds, const Dropdown *dropdown);

/*
 * Scrolls '*scroll' (pixels from the top of the content) with the mouse
 * wheel while the mouse is over 'view', and keeps it in the valid range
 * 0 .. content_height - view.height.
 */
void widgets_update_scroll(Rectangle view, float content_height, float *scroll);

/*
 * Draws a thin scroll indicator on the right edge of 'view' when the
 * content is taller than the view. Nothing is drawn otherwise.
 */
void widgets_draw_scrollbar(Rectangle view, float content_height, float scroll);

/*
 * Draws an option group box (panel color, border, title at the top).
 * Returns the area inside it where rows go.
 */
Rectangle widgets_section_box(const UiContext *ui, Rectangle bounds, const char *title);

/*
 * Returns the height a section box needs to hold 'row_count' option rows.
 */
float widgets_section_height(int row_count);

/*
 * Option row: a checkbox followed by its text.
 * Returns true when the user changed *checked this frame.
 */
bool widgets_checkbox_row(UiContext *ui, Layout *layout, const char *text, bool *checked);

/*
 * Option row: label, slider, then slider->value_text.
 * Returns true when the user moved the slider this frame.
 */
bool widgets_slider_row(UiContext *ui, Layout *layout, const char *label,
                        const SliderSpec *slider);

/*
 * Option row: label, then a group of toggle buttons.
 * Returns true when the user chose another item this frame.
 */
bool widgets_toggle_group_row(UiContext *ui, Layout *layout, const char *label,
                              const ToggleGroup *group);

/*
 * Option row: label, then a dropdown (see widgets_dropdown()).
 */
void widgets_dropdown_row(UiContext *ui, Layout *layout, const char *label,
                          const Dropdown *dropdown);

/*
 * Option row: label, then a text field (see widgets_text_field()).
 * Returns true on the frame the user pressed Enter in the field.
 */
bool widgets_text_field_row(UiContext *ui, Layout *layout, const char *label,
                            const TextField *field);

/*
 * Option row: label, number field, then field->unit_text.
 */
void widgets_number_field_row(UiContext *ui, Layout *layout, const char *label,
                              const NumberField *field);

#endif /* SCRCPY_GUI_UI_WIDGETS_H */
