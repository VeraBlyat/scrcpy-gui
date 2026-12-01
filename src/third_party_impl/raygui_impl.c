/*
 * raygui_impl.c - compiles raygui's implementation exactly once.
 *
 * raygui is a "single header" library: the header holds both the declarations
 * and, when RAYGUI_IMPLEMENTATION is defined, the code. Every other file
 * includes "raygui.h" normally and only gets the declarations.
 *
 * This file is third-party code, so CMakeLists.txt builds it without our
 * strict warning flags.
 */
#define RAYGUI_IMPLEMENTATION
#include "raylib.h"
#include "raygui.h"
