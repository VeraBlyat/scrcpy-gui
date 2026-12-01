/*
 * layout.c - rectangle cutting and row layout. See layout.h for the
 * description of each public function.
 */
#include "ui/layout.h"

#include <stddef.h>

#include "ui/ui_math.h"

Layout layout_begin(Rectangle area, float spacing)
{
    Layout layout = { 0 };
    layout.area = area;
    layout.spacing = spacing;
    layout.row_top = area.y;
    layout.cell_left = area.x;
    layout.cell_right = area.x + area.width;
    return layout;
}

void layout_row(Layout *layout, float height)
{
    if (layout == NULL) {
        return;
    }
    if (layout->has_row) {
        layout->row_top += layout->row_height + layout->spacing;
    }
    layout->row_height = height;
    layout->cell_left = layout->area.x;
    layout->cell_right = layout->area.x + layout->area.width;
    layout->has_row = true;
}

Rectangle layout_next(Layout *layout, float width)
{
    if (layout == NULL) {
        return (Rectangle){ 0 };
    }
    /* A narrow window can leave less room than asked for: shrink the cell
     * rather than draw outside the area. */
    float free_width = ui_max(layout->cell_right - layout->cell_left, 0.0f);
    float cell_width = ui_min(width, free_width);
    Rectangle cell = { layout->cell_left, layout->row_top, cell_width, layout->row_height };
    layout->cell_left += cell_width + layout->spacing;
    return cell;
}

Rectangle layout_next_right(Layout *layout, float width)
{
    if (layout == NULL) {
        return (Rectangle){ 0 };
    }
    float free_width = ui_max(layout->cell_right - layout->cell_left, 0.0f);
    float cell_width = ui_min(width, free_width);
    layout->cell_right -= cell_width;
    Rectangle cell = { layout->cell_right, layout->row_top, cell_width, layout->row_height };
    layout->cell_right -= layout->spacing;
    return cell;
}

Rectangle layout_rest(Layout *layout)
{
    if (layout == NULL) {
        return (Rectangle){ 0 };
    }
    float free_width = ui_max(layout->cell_right - layout->cell_left, 0.0f);
    return layout_next(layout, free_width);
}

void layout_skip(Layout *layout, float height)
{
    if (layout == NULL) {
        return;
    }
    /* An empty row: the spacing after it is added by the next layout_row(). */
    layout_row(layout, height);
    layout->cell_left = layout->cell_right;
}

Rectangle layout_current_row(const Layout *layout)
{
    if (layout == NULL || !layout->has_row) {
        return (Rectangle){ 0 };
    }
    Rectangle row = { layout->area.x, layout->row_top, layout->area.width, layout->row_height };
    return row;
}

float layout_bottom(const Layout *layout)
{
    if (layout == NULL) {
        return 0.0f;
    }
    if (!layout->has_row) {
        return layout->area.y;
    }
    return layout->row_top + layout->row_height;
}

Rectangle layout_cut_top(Rectangle *area, float size)
{
    if (area == NULL) {
        return (Rectangle){ 0 };
    }
    float cut_size = ui_min(ui_max(size, 0.0f), area->height);
    Rectangle strip = { area->x, area->y, area->width, cut_size };
    area->y += cut_size;
    area->height -= cut_size;
    return strip;
}

Rectangle layout_cut_bottom(Rectangle *area, float size)
{
    if (area == NULL) {
        return (Rectangle){ 0 };
    }
    float cut_size = ui_min(ui_max(size, 0.0f), area->height);
    area->height -= cut_size;
    Rectangle strip = { area->x, area->y + area->height, area->width, cut_size };
    return strip;
}

Rectangle layout_cut_left(Rectangle *area, float size)
{
    if (area == NULL) {
        return (Rectangle){ 0 };
    }
    float cut_size = ui_min(ui_max(size, 0.0f), area->width);
    Rectangle strip = { area->x, area->y, cut_size, area->height };
    area->x += cut_size;
    area->width -= cut_size;
    return strip;
}

Rectangle layout_cut_right(Rectangle *area, float size)
{
    if (area == NULL) {
        return (Rectangle){ 0 };
    }
    float cut_size = ui_min(ui_max(size, 0.0f), area->width);
    area->width -= cut_size;
    Rectangle strip = { area->x + area->width, area->y, cut_size, area->height };
    return strip;
}

Rectangle layout_inset(Rectangle area, float padding)
{
    Rectangle inner = {
        area.x + padding,
        area.y + padding,
        ui_max(area.width - 2.0f * padding, 0.0f),
        ui_max(area.height - 2.0f * padding, 0.0f),
    };
    return inner;
}

Rectangle layout_center(Rectangle area, float width, float height)
{
    Rectangle centered = {
        area.x + (area.width - width) / 2.0f,
        area.y + (area.height - height) / 2.0f,
        width,
        height,
    };
    return centered;
}
