/*
 * panel_option_list.h - draws scrcpy options straight from the option table
 * (model/options.h) as rows of widgets, editing an OptionSet.
 *
 * Options are grouped in section boxes by OptionDefinition.group, in the
 * order the groups first appear in the table. Each option type gets its
 * widget: BOOL a checkbox, INT a slider (or a number field for very wide
 * ranges), CHOICE a button group (up to 4 choices) or a dropdown, TEXT a
 * text field. Resting the mouse on an option's label shows its help text.
 *
 * Two modes:
 *   - tab mode (empty search text): the options of one tab;
 *   - search mode: every option whose label or help contains the search
 *     text (ignoring case), with sections titled "<Tab> · <group>".
 *
 * Part of panel_options; only panel_options.c calls it.
 */
#ifndef SCRCPY_GUI_UI_PANEL_OPTION_LIST_H
#define SCRCPY_GUI_UI_PANEL_OPTION_LIST_H

#include <stddef.h>

#include "model/options.h"
#include "raylib.h"
#include "ui/ui_context.h"

/* Which options to show, and where their values live. */
typedef struct OptionListRequest {
    OptionTab tab;            /* The tab shown when search_text is empty. */
    const char *search_text;  /* "" or NULL for tab mode. */
    OptionSet *options;       /* The values the widgets edit. Not owned. */
} OptionListRequest;

/*
 * Returns how many options 'request' would show (0 for a tab without
 * options, or a search without matches).
 */
size_t panel_option_list_count(const OptionListRequest *request);

/*
 * Draws the requested options.
 *
 * ui:      the UI context of the frame.
 * view:    the visible area. Drawing is not clipped here: the caller clips.
 * scroll:  how many pixels the content is scrolled up.
 * request: what to show and the values to edit.
 *
 * Returns the height of the whole content (for scrolling).
 */
float panel_option_list_draw(UiContext *ui, Rectangle view, float scroll,
                             const OptionListRequest *request);

#endif /* SCRCPY_GUI_UI_PANEL_OPTION_LIST_H */
