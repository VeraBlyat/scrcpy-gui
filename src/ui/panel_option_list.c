/*
 * panel_option_list.c - option rows generated from the option table.
 * See panel_option_list.h.
 */
#include "ui/panel_option_list.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "ui/layout.h"
#include "ui/overlay.h"
#include "ui/screen_main.h"
#include "ui/theme.h"
#include "ui/ui_math.h"
#include "ui/widgets.h"
#include "util/text.h"

#define OPTION_LIST_MAX_SECTIONS 32
#define OPTION_LIST_TITLE_MAX 128
#define OPTION_LIST_VALUE_TEXT_MAX 48
#define OPTION_LIST_BOX_MIN_WIDTH 360.0f
#define OPTION_LIST_BOX_MAX_WIDTH 520.0f
#define OPTION_LIST_COLUMN_COUNT 2

/* A slider over more than this many values is too coarse to aim with the
 * mouse (one pixel would jump several units), so a number field is used. */
#define OPTION_LIST_SLIDER_MAX_RANGE 500

/* Up to this many choices fit as a button group; more need a dropdown. */
#define OPTION_LIST_MAX_TOGGLE_CHOICES 4

/* Adding 0.5 before the cast rounds to the nearest whole step. */
#define OPTION_LIST_ROUNDING_OFFSET 0.5f

/* One section box: the options of one (tab, group) pair. */
typedef struct OptionSection {
    OptionTab tab;
    const char *group;   /* Points into the option table. */
    int row_count;
} OptionSection;

/* The sections to draw, in order of first appearance in the table. */
typedef struct OptionSectionList {
    OptionSection sections[OPTION_LIST_MAX_SECTIONS];
    size_t count;
} OptionSectionList;

/* What every row needs while drawing. */
typedef struct OptionDrawContext {
    UiContext *ui;
    const OptionListRequest *request;
    Rectangle view;      /* Visible area, to keep tooltips to visible rows. */
} OptionDrawContext;

static bool option_list_starts_with_ignoring_case(const char *text, const char *prefix)
{
    for (size_t char_index = 0; prefix[char_index] != '\0'; char_index++) {
        /* tolower() needs unsigned char values: plain char may be negative. */
        int text_char = tolower((unsigned char)text[char_index]);
        int prefix_char = tolower((unsigned char)prefix[char_index]);
        if (text_char != prefix_char) {
            return false;
        }
    }
    return true;
}

static bool option_list_contains_ignoring_case(const char *text, const char *needle)
{
    if (text == NULL) {
        return false;
    }
    for (size_t start_index = 0; text[start_index] != '\0'; start_index++) {
        if (option_list_starts_with_ignoring_case(&text[start_index], needle)) {
            return true;
        }
    }
    return false;
}

static bool option_list_is_searching(const OptionListRequest *request)
{
    return !text_is_empty(request->search_text);
}

static bool option_list_matches(const OptionDefinition *definition,
                                const OptionListRequest *request)
{
    if (!option_list_is_searching(request)) {
        return definition->tab == request->tab;
    }
    return option_list_contains_ignoring_case(definition->label, request->search_text)
           || option_list_contains_ignoring_case(definition->help, request->search_text);
}

static bool option_list_is_in_section(const OptionSection *section,
                                      const OptionDefinition *definition)
{
    return section->tab == definition->tab && strcmp(section->group, definition->group) == 0;
}

/* Returns the index of the section holding 'definition', or list->count if none. */
static size_t option_list_find_section(const OptionSectionList *list,
                                       const OptionDefinition *definition)
{
    for (size_t section_index = 0; section_index < list->count; section_index++) {
        if (option_list_is_in_section(&list->sections[section_index], definition)) {
            return section_index;
        }
    }
    return list->count;
}

static void option_list_add_to_sections(OptionSectionList *list,
                                        const OptionDefinition *definition)
{
    size_t section_index = option_list_find_section(list, definition);
    if (section_index == list->count) {
        /* More groups than slots would be a table bug; extra groups are not shown. */
        if (list->count >= OPTION_LIST_MAX_SECTIONS) {
            return;
        }
        list->sections[section_index] = (OptionSection){ definition->tab, definition->group, 0 };
        list->count++;
    }
    list->sections[section_index].row_count++;
}

static void option_list_collect_sections(const OptionListRequest *request,
                                         OptionSectionList *list)
{
    list->count = 0;
    size_t option_count = options_count();
    for (size_t option_index = 0; option_index < option_count; option_index++) {
        const OptionDefinition *definition = options_get(option_index);
        if (definition != NULL && option_list_matches(definition, request)) {
            option_list_add_to_sections(list, definition);
        }
    }
}

size_t panel_option_list_count(const OptionListRequest *request)
{
    if (request == NULL) {
        return 0;
    }
    size_t match_count = 0;
    size_t option_count = options_count();
    for (size_t option_index = 0; option_index < option_count; option_index++) {
        const OptionDefinition *definition = options_get(option_index);
        if (definition != NULL && option_list_matches(definition, request)) {
            match_count++;
        }
    }
    return match_count;
}

static int option_list_widget_id(size_t option_index)
{
    /* Safe cast: option_index is below OPTIONS_MAX_COUNT (128). */
    return MAIN_WIDGET_OPTION_BASE + (int)option_index;
}

/* Value shown next to an INT option: "8 Mbps", or "auto" for scrcpy's
 * "no value" default of 0 (e.g. no frame-rate limit). */
static void option_list_format_int(const OptionDefinition *definition, int value,
                                   char *text, size_t text_size)
{
    int written = 0;
    if (value == definition->omit_when_int && definition->omit_when_int == 0) {
        written = snprintf(text, text_size, "auto");
    } else if (definition->unit_label != NULL) {
        written = snprintf(text, text_size, "%d %s", value, definition->unit_label);
    } else {
        written = snprintf(text, text_size, "%d", value);
    }
    if (written < 0 || (size_t)written >= text_size) {
        text[0] = '\0';
    }
}

static int option_list_snap_to_step(const OptionDefinition *definition, float raw_value)
{
    int step = (definition->step_int > 0) ? definition->step_int : 1;
    float steps_from_min = (raw_value - (float)definition->min_int) / (float)step;
    int value = definition->min_int + (int)(steps_from_min + OPTION_LIST_ROUNDING_OFFSET) * step;
    return (value > definition->max_int) ? definition->max_int : value;
}

static void option_list_draw_int(const OptionDrawContext *context, Layout *layout,
                                 size_t option_index)
{
    const OptionDefinition *definition = options_get(option_index);
    OptionValue *value = &context->request->options->values[option_index];
    char value_text[OPTION_LIST_VALUE_TEXT_MAX];
    option_list_format_int(definition, value->int_value, value_text, sizeof(value_text));

    if (definition->max_int - definition->min_int > OPTION_LIST_SLIDER_MAX_RANGE) {
        bool is_auto = value->int_value == 0 && definition->omit_when_int == 0;
        NumberField field = {
            option_list_widget_id(option_index), &value->int_value,
            definition->min_int, definition->max_int,
            is_auto ? "auto" : definition->unit_label
        };
        widgets_number_field_row(context->ui, layout, definition->label, &field);
        return;
    }
    float slider_value = (float)value->int_value;
    SliderSpec slider = {
        &slider_value, (float)definition->min_int, (float)definition->max_int, value_text
    };
    if (widgets_slider_row(context->ui, layout, definition->label, &slider)) {
        value->int_value = option_list_snap_to_step(definition, slider_value);
    }
}

static void option_list_draw_choice(const OptionDrawContext *context, Layout *layout,
                                    size_t option_index)
{
    const OptionDefinition *definition = options_get(option_index);
    OptionValue *value = &context->request->options->values[option_index];
    char items[OVERLAY_ITEMS_TEXT_MAX];
    if (!options_join_choice_labels(definition, items, sizeof(items))) {
        /* A broken table row still gets a (harmless) one-item control, so
         * the rows below keep their places. */
        items[0] = '-';
        items[1] = '\0';
    }
    if (definition->choice_count <= OPTION_LIST_MAX_TOGGLE_CHOICES) {
        ToggleGroup group = { items, &value->choice_index };
        widgets_toggle_group_row(context->ui, layout, definition->label, &group);
        return;
    }
    Dropdown dropdown = { option_list_widget_id(option_index), items, &value->choice_index };
    widgets_dropdown_row(context->ui, layout, definition->label, &dropdown);
}

static void option_list_draw_text(const OptionDrawContext *context, Layout *layout,
                                  size_t option_index)
{
    const OptionDefinition *definition = options_get(option_index);
    OptionValue *value = &context->request->options->values[option_index];
    TextField field = {
        option_list_widget_id(option_index), value->text_value, OPTION_TEXT_MAX, NULL
    };
    widgets_text_field_row(context->ui, layout, definition->label, &field);
}

static void option_list_draw_row(const OptionDrawContext *context, Layout *layout,
                                 size_t option_index)
{
    const OptionDefinition *definition = options_get(option_index);
    OptionValue *value = &context->request->options->values[option_index];
    switch (definition->type) {
    case OPTION_TYPE_BOOL:
        widgets_checkbox_row(context->ui, layout, definition->label, &value->bool_value);
        break;
    case OPTION_TYPE_INT:
        option_list_draw_int(context, layout, option_index);
        break;
    case OPTION_TYPE_CHOICE:
        option_list_draw_choice(context, layout, option_index);
        break;
    case OPTION_TYPE_TEXT:
    default:
        option_list_draw_text(context, layout, option_index);
        break;
    }
}

static void option_list_offer_help(const OptionDrawContext *context, const Layout *layout,
                                   const OptionDefinition *definition)
{
    /* Only the label column shows the help, so the tooltip does not cover
     * the control while it is being used; and only its visible part. */
    Rectangle label_area = layout_current_row(layout);
    label_area.width = ui_min(label_area.width, WIDGETS_LABEL_WIDTH);
    Rectangle visible_area = GetCollisionRec(label_area, context->view);
    if (visible_area.width > 0.0f && visible_area.height > 0.0f) {
        ui_offer_tooltip(context->ui, visible_area, definition->help);
    }
}

static void option_list_format_title(const OptionDrawContext *context,
                                     const OptionSection *section, char *title,
                                     size_t title_size)
{
    int written = 0;
    if (option_list_is_searching(context->request)) {
        written = snprintf(title, title_size, "%s " THEME_GLYPH_MIDDLE_DOT " %s",
                           options_tab_name(section->tab), section->group);
    } else {
        written = snprintf(title, title_size, "%s", section->group);
    }
    if (written < 0 || (size_t)written >= title_size) {
        title[0] = '\0';
    }
}

static void option_list_draw_section(const OptionDrawContext *context, Rectangle box,
                                     const OptionSection *section)
{
    char title[OPTION_LIST_TITLE_MAX];
    option_list_format_title(context, section, title, sizeof(title));
    Rectangle content = widgets_section_box(context->ui, box, title);
    Layout layout = layout_begin(content, LAYOUT_SPACING);

    size_t option_count = options_count();
    for (size_t option_index = 0; option_index < option_count; option_index++) {
        const OptionDefinition *definition = options_get(option_index);
        if (definition == NULL || !option_list_matches(definition, context->request)) {
            continue;
        }
        if (option_list_is_in_section(section, definition)) {
            option_list_draw_row(context, &layout, option_index);
            option_list_offer_help(context, &layout, definition);
        }
    }
}

/* Index of the column whose bottom is highest, so boxes fill both evenly. */
static int option_list_shortest_column(const float *column_bottoms, int column_count)
{
    int shortest = 0;
    for (int column_index = 1; column_index < column_count; column_index++) {
        if (column_bottoms[column_index] < column_bottoms[shortest]) {
            shortest = column_index;
        }
    }
    return shortest;
}

float panel_option_list_draw(UiContext *ui, Rectangle view, float scroll,
                             const OptionListRequest *request)
{
    if (ui == NULL || request == NULL || request->options == NULL) {
        return 0.0f;
    }
    OptionSectionList list;
    option_list_collect_sections(request, &list);
    OptionDrawContext context = { ui, request, view };

    bool is_two_columns = view.width >= 2.0f * OPTION_LIST_BOX_MIN_WIDTH + LAYOUT_SPACING;
    int column_count = is_two_columns ? OPTION_LIST_COLUMN_COUNT : 1;
    float gaps_width = (float)(column_count - 1) * LAYOUT_SPACING;
    float box_width = (view.width - gaps_width) / (float)column_count;
    box_width = ui_min(box_width, OPTION_LIST_BOX_MAX_WIDTH);

    float content_top = view.y - scroll;
    float column_bottoms[OPTION_LIST_COLUMN_COUNT] = { content_top, content_top };
    for (size_t section_index = 0; section_index < list.count; section_index++) {
        const OptionSection *section = &list.sections[section_index];
        int column = option_list_shortest_column(column_bottoms, column_count);
        Rectangle box = {
            view.x + (float)column * (box_width + LAYOUT_SPACING), column_bottoms[column],
            box_width, widgets_section_height(section->row_count)
        };
        option_list_draw_section(&context, box, section);
        column_bottoms[column] += box.height + LAYOUT_SPACING;
    }
    float content_bottom = ui_max(column_bottoms[0], column_bottoms[1]) - LAYOUT_SPACING;
    return ui_max(content_bottom - content_top, 0.0f);
}
