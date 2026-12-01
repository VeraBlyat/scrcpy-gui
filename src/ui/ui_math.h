/*
 * ui_math.h - tiny float helpers shared by the layout and widget code.
 *
 * Pixel sizes in the UI are floats (raylib's Rectangle uses float), and many
 * places need to keep a size inside limits. These helpers live in one place
 * so every file uses the same, tested-by-reading versions.
 */
#ifndef SCRCPY_GUI_UI_UI_MATH_H
#define SCRCPY_GUI_UI_UI_MATH_H

/*
 * Returns the smaller of the two values.
 */
float ui_min(float first, float second);

/*
 * Returns the larger of the two values.
 */
float ui_max(float first, float second);

/*
 * Returns 'value' limited to the range min_value .. max_value.
 * When min_value > max_value, min_value wins.
 */
float ui_clamp(float value, float min_value, float max_value);

#endif /* SCRCPY_GUI_UI_UI_MATH_H */
