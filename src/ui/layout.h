/*
 * layout.h - small helpers that hand out the Rectangle of each widget.
 *
 * raygui draws every control inside a Rectangle given by the caller. Writing
 * those rectangles by hand breaks as soon as the window is resized, so the
 * screens use two simple tools instead:
 *
 * 1. Cutting: layout_cut_top/bottom/left/right() slice a strip off one side
 *    of an area and shrink the area. The window shell is built this way:
 *    cut the top bar, then the footer, then the sidebar; what is left is the
 *    main area. Everything follows the window size automatically.
 *
 * 2. Rows: a Layout walks down an area row by row, and inside a row hands out
 *    cells from left to right (or from the right edge for right-aligned
 *    buttons). Spacing between cells and rows is added automatically.
 *
 *        Layout layout = layout_begin(area, LAYOUT_SPACING);
 *        layout_row(&layout, 28);
 *        Rectangle label = layout_next(&layout, 140);
 *        Rectangle field = layout_rest(&layout);
 *
 * Only standard raylib types are used; nothing here draws.
 */
#ifndef SCRCPY_GUI_UI_LAYOUT_H
#define SCRCPY_GUI_UI_LAYOUT_H

#include <stdbool.h>

#include "raylib.h"

/* Default space between cells and rows, and around panel contents. */
#define LAYOUT_SPACING 8.0f
#define LAYOUT_PADDING 12.0f

/* A cursor that walks through an area row by row. */
typedef struct Layout {
    Rectangle area;     /* The region being filled. */
    float spacing;      /* Gap between two cells and between two rows. */
    float row_top;      /* Top edge of the current row. */
    float row_height;   /* Height of the current row. */
    float cell_left;    /* Left edge of the next cell taken from the left. */
    float cell_right;   /* Right edge of the next cell taken from the right. */
    bool has_row;       /* False until the first layout_row() call. */
} Layout;

/*
 * Starts a layout that fills 'area' from its top-left corner.
 * spacing: the gap left between cells and between rows.
 * Returns the layout by value; it does not own anything.
 */
Layout layout_begin(Rectangle area, float spacing);

/*
 * Starts a new row of the given height below the previous one (or at the top
 * of the area for the first row). Following cells are taken from this row.
 */
void layout_row(Layout *layout, float height);

/*
 * Takes the next cell of the given width from the left side of the current
 * row. The width is reduced if the row has less room left.
 */
Rectangle layout_next(Layout *layout, float width);

/*
 * Takes a cell of the given width from the right side of the current row
 * (useful for buttons aligned to the right edge).
 */
Rectangle layout_next_right(Layout *layout, float width);

/*
 * Takes everything still free in the current row.
 */
Rectangle layout_rest(Layout *layout);

/*
 * Adds an empty gap of the given height before the next row.
 */
void layout_skip(Layout *layout, float height);

/*
 * Returns the whole current row (full width of the area), or an empty
 * rectangle before the first layout_row(). Used for row-wide hover areas.
 */
Rectangle layout_current_row(const Layout *layout);

/*
 * Returns the bottom edge (y coordinate) of the last row, or the top of the
 * area when there are no rows yet. Used to measure how tall content was.
 */
float layout_bottom(const Layout *layout);

/*
 * Cuts a strip of 'size' pixels from the top of '*area' and returns it.
 * The area keeps what is left below the strip. The size is limited to the
 * area's height.
 */
Rectangle layout_cut_top(Rectangle *area, float size);

/* Like layout_cut_top(), for the bottom side of the area. */
Rectangle layout_cut_bottom(Rectangle *area, float size);

/* Like layout_cut_top(), for the left side (the size is a width). */
Rectangle layout_cut_left(Rectangle *area, float size);

/* Like layout_cut_top(), for the right side (the size is a width). */
Rectangle layout_cut_right(Rectangle *area, float size);

/*
 * Returns 'area' shrunk by 'padding' pixels on all four sides (never
 * smaller than zero).
 */
Rectangle layout_inset(Rectangle area, float padding);

/*
 * Returns a rectangle of the given size centered inside 'area'.
 */
Rectangle layout_center(Rectangle area, float width, float height);

#endif /* SCRCPY_GUI_UI_LAYOUT_H */
