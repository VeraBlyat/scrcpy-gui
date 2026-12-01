/*
 * widgets.c - buttons, text fields, dropdowns and option rows.
 * See widgets.h for the description of each public function.
 */
#include "ui/widgets.h"

#include <stddef.h>
#include <string.h>

#include "raygui.h"
#include "ui/ui_math.h"
#include "util/text.h"

/* raygui numbers a control's colors 0 to 8: border, base (fill) and text,
 * for the normal, focused (hover) and pressed states. */
#define WIDGETS_STATE_COLOR_COUNT 9

#define WIDGETS_BORDER_WIDTH 1.0f
#define WIDGETS_CHECKBOX_SIZE 16.0f
#define WIDGETS_SLIDER_HEIGHT 10.0f
#define WIDGETS_SLIDER_VALUE_WIDTH 96.0f
#define WIDGETS_TOGGLE_ITEM_WIDTH 92.0f
#define WIDGETS_CONTROL_MAX_WIDTH 260.0f
#define WIDGETS_PLACEHOLDER_PADDING 8.0f
#define WIDGETS_NUMBER_FIELD_WIDTH 120.0f
#define WIDGETS_WRAP_TEXT_MAX 512
#define WIDGETS_SCROLL_STEP 40.0f
/* Marker squares are a bit smaller than the text, like the glyph they replace. */
#define WIDGETS_MARKER_SIZE_RATIO 0.6f
#define WIDGETS_MARKER_GAP 6.0f
#define WIDGETS_SCROLLBAR_WIDTH 4.0f
#define WIDGETS_SCROLLBAR_MIN_LENGTH 24.0f

/* Button colors per WidgetButtonKind, in raygui's property order. */
static const unsigned int WIDGETS_BUTTON_COLORS[WIDGET_BUTTON_KIND_COUNT]
                                               [WIDGETS_STATE_COLOR_COUNT] = {
    [WIDGET_BUTTON_NORMAL] = {
        THEME_COLOR_BUTTON, THEME_COLOR_BUTTON, THEME_COLOR_TEXT_PRIMARY,
        THEME_COLOR_BUTTON_HOVER, THEME_COLOR_BUTTON_HOVER, THEME_COLOR_TEXT_STRONG,
        THEME_COLOR_BUTTON_HOVER, THEME_COLOR_SELECTED, THEME_COLOR_TEXT_STRONG },
    [WIDGET_BUTTON_ACCENT] = {
        THEME_COLOR_ACCENT, THEME_COLOR_ACCENT, THEME_COLOR_ON_ACCENT,
        THEME_COLOR_ACCENT_HOVER, THEME_COLOR_ACCENT_HOVER, THEME_COLOR_ON_ACCENT,
        THEME_COLOR_ACCENT_PRESSED, THEME_COLOR_ACCENT_PRESSED, THEME_COLOR_ON_ACCENT },
    [WIDGET_BUTTON_STOP] = {
        THEME_COLOR_STOP_BORDER, THEME_COLOR_STOP, THEME_COLOR_STOP_TEXT,
        THEME_COLOR_STOP_BORDER, THEME_COLOR_STOP_HOVER, THEME_COLOR_STOP_TEXT,
        THEME_COLOR_STOP_BORDER, THEME_COLOR_STOP, THEME_COLOR_STOP_TEXT },
};

/* Labels of option rows. */
static const TextStyle WIDGETS_LABEL_STYLE = {
    THEME_FONT_REGULAR, THEME_TEXT_SIZE, THEME_COLOR_TEXT_LABEL, TEXT_ALIGN_LEFT
};

/* Values shown next to sliders. */
static const TextStyle WIDGETS_VALUE_STYLE = {
    THEME_FONT_REGULAR, THEME_TEXT_SIZE, THEME_COLOR_TEXT_PRIMARY, TEXT_ALIGN_LEFT
};

/* Titles of section boxes. */
static const TextStyle WIDGETS_SECTION_TITLE_STYLE = {
    THEME_FONT_SEMIBOLD, THEME_TEXT_SIZE, THEME_COLOR_TEXT_STRONG, TEXT_ALIGN_LEFT
};

/* Hint text inside empty text fields. */
static const TextStyle WIDGETS_PLACEHOLDER_STYLE = {
    THEME_FONT_REGULAR, THEME_TEXT_SIZE, THEME_COLOR_TEXT_DISABLED, TEXT_ALIGN_LEFT
};

void widgets_draw_text(const UiContext *ui, Rectangle bounds, const char *text,
                       const TextStyle *style)
{
    if (ui == NULL || text == NULL || style == NULL) {
        return;
    }
    Font font = theme_font(ui->theme, style->weight);
    Vector2 size = MeasureTextEx(font, text, style->size, THEME_TEXT_SPACING);
    Vector2 position = { bounds.x, bounds.y + (bounds.height - size.y) / 2.0f };
    if (style->alignment == TEXT_ALIGN_CENTER) {
        position.x = bounds.x + (bounds.width - size.x) / 2.0f;
    } else if (style->alignment == TEXT_ALIGN_RIGHT) {
        position.x = bounds.x + bounds.width - size.x;
    }
    /* Whole-pixel positions keep the scaled glyphs from looking blurry. */
    position.x = (float)(int)position.x;
    position.y = (float)(int)position.y;
    DrawTextEx(font, text, position, style->size, THEME_TEXT_SPACING, GetColor(style->color));
}

void widgets_draw_marked_text(const UiContext *ui, Rectangle bounds, const MarkedText *marked,
                              const TextStyle *style)
{
    if (marked == NULL || style == NULL) {
        return;
    }
    if (marked->marker == WIDGET_MARKER_NONE) {
        widgets_draw_text(ui, bounds, marked->text, style);
        return;
    }
    /* Whole pixels keep the square's 1-pixel outline sharp. */
    float marker_size = (float)(int)(style->size * WIDGETS_MARKER_SIZE_RATIO);
    Rectangle marker = {
        bounds.x,
        (float)(int)(bounds.y + (bounds.height - marker_size) / 2.0f),
        marker_size,
        marker_size,
    };
    if (marked->marker == WIDGET_MARKER_FILLED) {
        DrawRectangleRec(marker, GetColor(style->color));
    } else {
        DrawRectangleLinesEx(marker, WIDGETS_BORDER_WIDTH, GetColor(style->color));
    }
    Rectangle text_bounds = bounds;
    layout_cut_left(&text_bounds, marker_size + WIDGETS_MARKER_GAP);
    widgets_draw_text(ui, text_bounds, marked->text, style);
}

/* The working state of one text wrap: the text is copied into 'buffer' and
 * spaces are turned into line breaks where lines must break. */
typedef struct WrapJob {
    Font font;
    float font_size;
    float max_width;
    char buffer[WIDGETS_WRAP_TEXT_MAX];
} WrapJob;

static bool widgets_is_segment_too_wide(WrapJob *job, size_t line_start, size_t line_end)
{
    /* Measure buffer[line_start .. line_end) by ending the string there for
     * a moment; the character is put back right after. */
    char saved = job->buffer[line_end];
    job->buffer[line_end] = '\0';
    float width = MeasureTextEx(job->font, &job->buffer[line_start], job->font_size,
                                THEME_TEXT_SPACING).x;
    job->buffer[line_end] = saved;
    return width > job->max_width;
}

static void widgets_wrap_in_place(WrapJob *job)
{
    size_t line_start = 0;
    size_t last_space = 0;
    bool has_break_point = false;
    /* The loop ends at the terminating '\0' (the return below). */
    for (size_t char_index = 0;; char_index++) {
        char current = job->buffer[char_index];
        if (current == '\n') {
            line_start = char_index + 1;
            has_break_point = false;
            continue;
        }
        if (current != ' ' && current != '\0') {
            continue;
        }
        /* The word that ends here does not fit: break at the previous space. */
        if (has_break_point && widgets_is_segment_too_wide(job, line_start, char_index)) {
            job->buffer[last_space] = '\n';
            line_start = last_space + 1;
        }
        if (current == '\0') {
            return;
        }
        last_space = char_index;
        has_break_point = true;
    }
}

/* Wraps 'text' into job->buffer. Returns false when the text is too long to wrap. */
static bool widgets_wrap(const UiContext *ui, const TextStyle *style, const char *text,
                         WrapJob *job)
{
    job->font = theme_font(ui->theme, style->weight);
    job->font_size = style->size;
    if (!text_copy(job->buffer, sizeof(job->buffer), text)) {
        return false;
    }
    widgets_wrap_in_place(job);
    return true;
}

float widgets_measure_wrapped_text(const UiContext *ui, float max_width, const char *text,
                                   const TextStyle *style)
{
    if (ui == NULL || text == NULL || style == NULL) {
        return 0.0f;
    }
    WrapJob job = { 0 };
    job.max_width = max_width;
    const char *measured = widgets_wrap(ui, style, text, &job) ? job.buffer : text;
    return MeasureTextEx(job.font, measured, style->size, THEME_TEXT_SPACING).y;
}

float widgets_draw_wrapped_text(const UiContext *ui, Rectangle bounds, const char *text,
                                const TextStyle *style)
{
    if (ui == NULL || text == NULL || style == NULL) {
        return 0.0f;
    }
    WrapJob job = { 0 };
    job.max_width = bounds.width;
    /* Text too long for the wrap buffer is drawn on one line rather than lost. */
    const char *drawn = widgets_wrap(ui, style, text, &job) ? job.buffer : text;
    Vector2 size = MeasureTextEx(job.font, drawn, style->size, THEME_TEXT_SPACING);
    Vector2 position = { (float)(int)bounds.x, (float)(int)bounds.y };
    DrawTextEx(job.font, drawn, position, style->size, THEME_TEXT_SPACING, GetColor(style->color));
    return size.y;
}

float widgets_measure_text(const UiContext *ui, const char *text, const TextStyle *style)
{
    if (ui == NULL || text == NULL || style == NULL) {
        return 0.0f;
    }
    Font font = theme_font(ui->theme, style->weight);
    return MeasureTextEx(font, text, style->size, THEME_TEXT_SPACING).x;
}

void widgets_draw_box(Rectangle bounds, unsigned int fill_color, unsigned int border_color)
{
    DrawRectangleRec(bounds, GetColor(fill_color));
    DrawRectangleLinesEx(bounds, WIDGETS_BORDER_WIDTH, GetColor(border_color));
}

bool widgets_button(Rectangle bounds, const char *text, WidgetButtonKind kind)
{
    if (kind < 0 || kind >= WIDGET_BUTTON_KIND_COUNT) {
        kind = WIDGET_BUTTON_NORMAL;
    }
    /* raygui has one global button style. Other colors are set just for this
     * call and the theme's colors are put back right after. */
    int saved_colors[WIDGETS_STATE_COLOR_COUNT];
    for (int property = 0; property < WIDGETS_STATE_COLOR_COUNT; property++) {
        saved_colors[property] = GuiGetStyle(BUTTON, property);
        Color color = GetColor(WIDGETS_BUTTON_COLORS[kind][property]);
        GuiSetStyle(BUTTON, property, ColorToInt(color));
    }

    bool is_clicked = GuiButton(bounds, text) != 0;

    for (int property = 0; property < WIDGETS_STATE_COLOR_COUNT; property++) {
        GuiSetStyle(BUTTON, property, saved_colors[property]);
    }
    return is_clicked;
}

static void widgets_draw_placeholder(const UiContext *ui, Rectangle bounds,
                                     const TextField *field)
{
    if (field->placeholder == NULL || field->text[0] != '\0') {
        return;
    }
    Rectangle text_bounds = bounds;
    text_bounds.x += WIDGETS_PLACEHOLDER_PADDING;
    widgets_draw_text(ui, text_bounds, field->placeholder, &WIDGETS_PLACEHOLDER_STYLE);
}

bool widgets_text_field(UiContext *ui, Rectangle bounds, const TextField *field)
{
    if (ui == NULL || field == NULL || field->text == NULL) {
        return false;
    }
    bool is_editing = ui_is_active(ui, field->widget_id);
    /* raygui returns non-zero when edit mode should flip: a click on the
     * field while idle, or Enter / a click outside while editing. */
    bool should_toggle = GuiTextBox(bounds, field->text, field->text_size, is_editing) != 0;
    if (!is_editing) {
        widgets_draw_placeholder(ui, bounds, field);
    }
    if (!should_toggle) {
        return false;
    }
    if (is_editing) {
        ui_deactivate(ui, field->widget_id);
        return IsKeyPressed(KEY_ENTER);
    }
    ui_activate(ui, field->widget_id, false);
    return false;
}

void widgets_number_field(UiContext *ui, Rectangle bounds, const NumberField *field)
{
    if (ui == NULL || field == NULL || field->value == NULL) {
        return;
    }
    bool is_editing = ui_is_active(ui, field->widget_id);
    /* Same edit-mode protocol as GuiTextBox(): non-zero means "flip". */
    bool should_toggle = GuiValueBox(bounds, NULL, field->value, field->min_value,
                                     field->max_value, is_editing) != 0;
    if (!should_toggle) {
        return;
    }
    if (is_editing) {
        ui_deactivate(ui, field->widget_id);
    } else {
        ui_activate(ui, field->widget_id, false);
    }
}

void widgets_dropdown(UiContext *ui, Rectangle bounds, const Dropdown *dropdown)
{
    if (ui == NULL || dropdown == NULL || dropdown->selected_index == NULL) {
        return;
    }
    if (ui_is_active(ui, dropdown->widget_id)) {
        /* Open: drawn by the overlay at the end of the frame, on top. */
        if (!overlay_push_dropdown(&ui->overlay, bounds, dropdown->items,
                                   dropdown->selected_index)) {
            ui_deactivate(ui, dropdown->widget_id);
        }
        return;
    }
    /* Closed: raygui returns non-zero when the box is clicked. The list
     * opens from the next frame on, through the overlay. */
    if (GuiDropdownBox(bounds, dropdown->items, dropdown->selected_index, false)) {
        ui_activate(ui, dropdown->widget_id, true);
    }
}

void widgets_update_scroll(Rectangle view, float content_height, float *scroll)
{
    if (scroll == NULL) {
        return;
    }
    /* ui_is_hovered() is false while a dropdown is open, so the content
     * under an open list does not scroll away from it. */
    if (ui_is_hovered(view)) {
        *scroll -= GetMouseWheelMove() * WIDGETS_SCROLL_STEP;
    }
    float max_scroll = ui_max(content_height - view.height, 0.0f);
    *scroll = ui_min(ui_max(*scroll, 0.0f), max_scroll);
}

void widgets_draw_scrollbar(Rectangle view, float content_height, float scroll)
{
    if (content_height <= view.height || view.height <= 0.0f) {
        return;
    }
    float visible_ratio = view.height / content_height;
    float thumb_length = ui_max(view.height * visible_ratio, WIDGETS_SCROLLBAR_MIN_LENGTH);
    float scroll_ratio = scroll / (content_height - view.height);
    Rectangle thumb = {
        view.x + view.width - WIDGETS_SCROLLBAR_WIDTH,
        view.y + scroll_ratio * (view.height - thumb_length),
        WIDGETS_SCROLLBAR_WIDTH,
        thumb_length,
    };
    DrawRectangleRec(thumb, GetColor(THEME_COLOR_BUTTON_HOVER));
}

Rectangle widgets_section_box(const UiContext *ui, Rectangle bounds, const char *title)
{
    widgets_draw_box(bounds, THEME_COLOR_PANEL, THEME_COLOR_BORDER);
    Rectangle content = layout_inset(bounds, LAYOUT_PADDING);
    Rectangle title_strip = layout_cut_top(&content, WIDGETS_SECTION_TITLE_HEIGHT);
    widgets_draw_text(ui, title_strip, title, &WIDGETS_SECTION_TITLE_STYLE);
    layout_cut_top(&content, LAYOUT_SPACING);
    return content;
}

float widgets_section_height(int row_count)
{
    float rows_height = 0.0f;
    if (row_count > 0) {
        rows_height = (float)row_count * WIDGETS_ROW_HEIGHT
                      + (float)(row_count - 1) * LAYOUT_SPACING;
    }
    return 2.0f * LAYOUT_PADDING + WIDGETS_SECTION_TITLE_HEIGHT + LAYOUT_SPACING + rows_height;
}

/* Starts an option row, draws its label and returns the room for the control. */
static Rectangle widgets_begin_labeled_row(const UiContext *ui, Layout *layout,
                                           const char *label)
{
    layout_row(layout, WIDGETS_ROW_HEIGHT);
    Rectangle label_cell = layout_next(layout, WIDGETS_LABEL_WIDTH);
    widgets_draw_text(ui, label_cell, label, &WIDGETS_LABEL_STYLE);
    return layout_rest(layout);
}

/* Controls that would look stretched in a wide panel are kept to a fixed width. */
static Rectangle widgets_limit_width(Rectangle cell, float max_width)
{
    cell.width = ui_min(cell.width, max_width);
    return cell;
}

bool widgets_checkbox_row(UiContext *ui, Layout *layout, const char *text, bool *checked)
{
    if (ui == NULL || layout == NULL || checked == NULL) {
        return false;
    }
    layout_row(layout, WIDGETS_ROW_HEIGHT);
    Rectangle row = layout_rest(layout);
    Rectangle box = {
        row.x,
        row.y + (row.height - WIDGETS_CHECKBOX_SIZE) / 2.0f,
        WIDGETS_CHECKBOX_SIZE,
        WIDGETS_CHECKBOX_SIZE,
    };
    return GuiCheckBox(box, text, checked) != 0;
}

bool widgets_slider_row(UiContext *ui, Layout *layout, const char *label,
                        const SliderSpec *slider)
{
    if (ui == NULL || layout == NULL || slider == NULL || slider->value == NULL) {
        return false;
    }
    Rectangle control = widgets_begin_labeled_row(ui, layout, label);
    Rectangle value_cell = layout_cut_right(&control, WIDGETS_SLIDER_VALUE_WIDTH);
    layout_cut_right(&control, LAYOUT_SPACING);
    Rectangle track = layout_center(control, control.width, WIDGETS_SLIDER_HEIGHT);

    float old_value = *slider->value;
    GuiSliderBar(track, NULL, NULL, slider->value, slider->min_value, slider->max_value);
    widgets_draw_text(ui, value_cell, slider->value_text, &WIDGETS_VALUE_STYLE);
    return *slider->value != old_value;
}

static int widgets_count_items(const char *items)
{
    int item_count = 1;
    for (size_t char_index = 0; items[char_index] != '\0'; char_index++) {
        if (items[char_index] == ';') {
            item_count++;
        }
    }
    return item_count;
}

bool widgets_toggle_group_row(UiContext *ui, Layout *layout, const char *label,
                              const ToggleGroup *group)
{
    if (ui == NULL || layout == NULL || group == NULL || group->items == NULL) {
        return false;
    }
    Rectangle control = widgets_begin_labeled_row(ui, layout, label);
    int item_count = widgets_count_items(group->items);
    float item_width = ui_min(WIDGETS_TOGGLE_ITEM_WIDTH, control.width / (float)item_count);

    /* raygui's toggle group takes the rectangle of the FIRST item and places
     * the others to its right. */
    Rectangle first_item = control;
    first_item.width = item_width;
    return GuiToggleGroup(first_item, group->items, group->selected_index) != 0;
}

void widgets_dropdown_row(UiContext *ui, Layout *layout, const char *label,
                          const Dropdown *dropdown)
{
    if (ui == NULL || layout == NULL) {
        return;
    }
    Rectangle control = widgets_begin_labeled_row(ui, layout, label);
    widgets_dropdown(ui, widgets_limit_width(control, WIDGETS_CONTROL_MAX_WIDTH), dropdown);
}

void widgets_number_field_row(UiContext *ui, Layout *layout, const char *label,
                              const NumberField *field)
{
    if (ui == NULL || layout == NULL || field == NULL) {
        return;
    }
    Rectangle control = widgets_begin_labeled_row(ui, layout, label);
    Rectangle field_cell = layout_cut_left(&control, WIDGETS_NUMBER_FIELD_WIDTH);
    layout_cut_left(&control, LAYOUT_SPACING);
    widgets_number_field(ui, field_cell, field);
    if (field->unit_text != NULL) {
        widgets_draw_text(ui, control, field->unit_text, &WIDGETS_VALUE_STYLE);
    }
}

bool widgets_text_field_row(UiContext *ui, Layout *layout, const char *label,
                            const TextField *field)
{
    if (ui == NULL || layout == NULL) {
        return false;
    }
    Rectangle control = widgets_begin_labeled_row(ui, layout, label);
    return widgets_text_field(ui, widgets_limit_width(control, WIDGETS_CONTROL_MAX_WIDTH), field);
}
