/*
 * ui_math.c - float helpers. See ui_math.h.
 */
#include "ui/ui_math.h"

float ui_min(float first, float second)
{
    return (first < second) ? first : second;
}

float ui_max(float first, float second)
{
    return (first > second) ? first : second;
}

float ui_clamp(float value, float min_value, float max_value)
{
    return ui_max(ui_min(value, max_value), min_value);
}
