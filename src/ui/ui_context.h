/*
 * ui_context.h - the UI state shared by every widget during a frame.
 *
 * Text fields and dropdowns in raygui have an "edit mode" that the caller
 * must keep track of. Instead of one bool per field, the UI keeps a single
 * "active widget id": the one widget that is currently being edited (a text
 * field receiving keys, or an open dropdown). Because there is only one id,
 * two fields can never edit at the same time, and starting to edit one
 * widget automatically ends editing in the other. raygui itself reports a
 * click outside the active field or list, which ends editing.
 *
 * Every editable widget gets a unique id (a small positive number chosen by
 * the screen, e.g. from an enum). UI_WIDGET_NONE means nothing is active.
 *
 * The context also owns the overlay queue (see overlay.h) and calls
 * GuiLock()/GuiUnlock() around the frame while a dropdown is open.
 *
 * Frame order:
 *     ui_begin_frame(&ui);
 *     ... draw the screen with widgets ...
 *     ui_end_frame(&ui);      draws the open dropdown on top
 */
#ifndef SCRCPY_GUI_UI_UI_CONTEXT_H
#define SCRCPY_GUI_UI_UI_CONTEXT_H

#include <stdbool.h>

#include "raylib.h"
#include "ui/overlay.h"
#include "ui/theme.h"

/* The id meaning "no widget is being edited". */
#define UI_WIDGET_NONE 0

/* State that lives for the whole program and is passed to every widget. */
typedef struct UiContext {
    const Theme *theme;          /* Fonts. Not owned. */
    int active_widget_id;        /* The widget being edited, or UI_WIDGET_NONE. */
    bool is_popup_open;          /* True when the active widget is an open dropdown. */
    bool is_waiting_for_release; /* True after a pop-up closed, until the mouse is released. */
    OverlayQueue overlay;        /* Pop-ups to draw at the end of the frame. */

    /* Tooltip: the text offered this frame by the hovered area, and the text
     * hovered since 'hover_start_seconds' (a tooltip appears after a delay). */
    const char *offered_tooltip;     /* Not owned; reset every frame. */
    Rectangle offered_tooltip_area;
    const char *hovered_tooltip;     /* Not owned. */
    double hover_start_seconds;
} UiContext;

/* What ui_begin_clip() changed, so ui_end_clip() can undo exactly that. */
typedef struct UiClipScope {
    bool did_lock; /* True when ui_begin_clip() locked the GUI itself. */
} UiClipScope;

/*
 * Prepares a context with nothing active.
 * theme: the loaded fonts; must outlive the context.
 */
void ui_context_init(UiContext *ui, const Theme *theme);

/*
 * Starts a frame: empties the overlay queue and locks the GUI while a
 * dropdown is open (or until the click that closed it is released).
 * Call after BeginDrawing() and before drawing any widget.
 */
void ui_begin_frame(UiContext *ui);

/*
 * Ends a frame: draws the queued pop-ups on top, closes the open dropdown
 * when it asked to close, and unlocks the GUI.
 * Call after the whole screen was drawn and before EndDrawing().
 */
void ui_end_frame(UiContext *ui);

/*
 * Returns true when 'widget_id' is the widget being edited.
 */
bool ui_is_active(const UiContext *ui, int widget_id);

/*
 * Makes 'widget_id' the widget being edited, ending editing anywhere else.
 * is_popup: true for a dropdown, so the rest of the UI is locked while it is open.
 */
void ui_activate(UiContext *ui, int widget_id, bool is_popup);

/*
 * Ends editing, but only if 'widget_id' is still the active widget (another
 * widget may already have taken over during this frame).
 */
void ui_deactivate(UiContext *ui, int widget_id);

/*
 * Returns true when the mouse is over 'area' and the GUI is not locked.
 * For custom clickable areas (tabs, device cards) that are not raygui controls.
 */
bool ui_is_hovered(Rectangle area);

/*
 * Returns true when the left mouse button was released over 'area' this
 * frame and the GUI is not locked (raygui buttons also fire on release).
 */
bool ui_is_clicked(Rectangle area);

/*
 * Offers a tooltip for 'area': when the mouse rests on the area for a short
 * moment, 'text' is shown below it (drawn on top by the overlay).
 * text: must stay valid for the whole program (e.g. the option table's help).
 */
void ui_offer_tooltip(UiContext *ui, Rectangle area, const char *text);

/*
 * Starts drawing clipped to 'view' (for scrolled content). Content scrolled
 * outside the view is invisible but raygui would still react to clicks on
 * it, so mouse clicks outside the view are blocked by locking the GUI while
 * a mouse button is in use there. Keyboard input still reaches the content.
 *
 * Returns what was changed; pass it to ui_end_clip().
 */
UiClipScope ui_begin_clip(Rectangle view);

/*
 * Stops clipping and undoes the lock taken by ui_begin_clip(), if any.
 */
void ui_end_clip(UiClipScope scope);

#endif /* SCRCPY_GUI_UI_UI_CONTEXT_H */
