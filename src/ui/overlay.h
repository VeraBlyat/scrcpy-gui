/*
 * overlay.h - pop-ups drawn last, on top of everything: open dropdown lists
 * and the tooltip.
 *
 * Why it exists: raygui draws controls immediately, in call order. An open
 * dropdown list hangs below its box, over the controls that come after it.
 * If it were drawn in place, those later controls would be painted on top of
 * the list and would also react to clicks meant for the list. The same goes
 * for a tooltip.
 *
 * How it works, once per frame:
 *   1. ui_begin_frame() empties the queue and, when a dropdown was open in
 *      the previous frame, calls GuiLock() so no other control reacts.
 *   2. While the screen is drawn, the open dropdown does not draw itself;
 *      it pushes its rectangle and items here with overlay_push_dropdown().
 *      A hovered option may set the tooltip with overlay_set_tooltip().
 *   3. ui_end_frame() calls overlay_draw(): the queued dropdowns and the
 *      tooltip are drawn over everything else. raygui lets a dropdown in
 *      edit mode work even while the GUI is locked, so only the open list
 *      receives the mouse. Then the GUI is unlocked.
 *
 * The item texts are copied into the queue, so callers may build them in
 * temporary buffers. The selected index is a pointer to the caller's value
 * and must stay valid until overlay_draw() runs at the end of the frame.
 */
#ifndef SCRCPY_GUI_UI_OVERLAY_H
#define SCRCPY_GUI_UI_OVERLAY_H

#include <stdbool.h>
#include <stddef.h>

#include "raylib.h"

/* Only one dropdown can be open at a time; a few spare slots keep the queue
 * safe if a screen ever pushes more. */
#define OVERLAY_MAX_ITEMS 4

/* Longest ';'-separated item list a dropdown can show, including '\0'. */
#define OVERLAY_ITEMS_TEXT_MAX 512

/* One open dropdown waiting to be drawn on top. */
typedef struct OverlayDropdown {
    Rectangle bounds;                     /* The closed box; the list opens below it. */
    char items[OVERLAY_ITEMS_TEXT_MAX];   /* Item texts separated by ';' (raygui format). */
    int *selected_index;                  /* Updated when the user picks an item. Not owned. */
} OverlayDropdown;

/* The pop-ups of the current frame. */
typedef struct OverlayQueue {
    OverlayDropdown dropdowns[OVERLAY_MAX_ITEMS];
    size_t dropdown_count;
    const char *tooltip_text;   /* Text of the tooltip to show, or NULL. Not owned. */
    Rectangle tooltip_anchor;   /* The hovered area; the tooltip appears below it. */
} OverlayQueue;

/*
 * Empties the queue. Called at the start of every frame.
 */
void overlay_clear(OverlayQueue *overlay);

/*
 * Adds an open dropdown to draw at the end of the frame.
 *
 * overlay:        the queue.
 * bounds:         the closed dropdown box.
 * items:          ';'-separated item texts; copied into the queue.
 * selected_index: the caller's value, updated when the user picks an item.
 *
 * Returns false when the queue is full, the items do not fit in
 * OVERLAY_ITEMS_TEXT_MAX, or an argument is NULL.
 */
bool overlay_push_dropdown(OverlayQueue *overlay, Rectangle bounds, const char *items,
                           int *selected_index);

/*
 * Sets the tooltip of this frame (the last call wins).
 * text: must stay valid until overlay_draw(); not owned.
 */
void overlay_set_tooltip(OverlayQueue *overlay, const char *text, Rectangle anchor);

/*
 * Draws the queued dropdowns in edit mode, then the tooltip, on top of
 * everything else.
 *
 * Returns true when a dropdown asked to close (an item was picked, or the
 * user clicked outside the list or on the box again).
 */
bool overlay_draw(const OverlayQueue *overlay);

#endif /* SCRCPY_GUI_UI_OVERLAY_H */
