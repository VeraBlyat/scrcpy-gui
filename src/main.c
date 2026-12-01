/*
 * main.c - program entry point and main loop.
 *
 * Opens the window, creates the application state (App, see app.h), and
 * every frame: updates the scrcpy sessions, fills the main screen's views
 * from the App, draws the screen and carries out what the user clicked
 * (ui/app_bridge.h does the translating).
 *
 * Command line (all optional, used to review the look):
 *     --screenshot <file.png> [width height]
 *         open the window at that size (default 1280x820), draw a few frames,
 *         save the window to the PNG file and exit.
 *     --sample        TEMPORARY: show the demo devices/session/log of the
 *                     mockup instead of asking adb (see ui/sample_view.h).
 *     --tab <index>   start on this option tab (0 = Video).
 *     --search <text> start with this text in the search field.
 */
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "raylib.h"
#include "rlgl.h"
#include "ui/app_bridge.h"
#include "ui/sample_view.h"
#include "ui/screen_main.h"
#include "ui/theme.h"
#include "ui/ui_context.h"
#include "util/text.h"

#define MAIN_WINDOW_TITLE "scrcpy-gui"
#define MAIN_DEFAULT_WIDTH 1280
#define MAIN_DEFAULT_HEIGHT 820
#define MAIN_MIN_WIDTH 900
#define MAIN_MIN_HEIGHT 600

/* Adaptive frame rate (see main_update_frame_rate()). */
#define MAIN_ACTIVE_FPS 60
#define MAIN_IDLE_FPS 10
#define MAIN_ACTIVE_LINGER_SECONDS 1.0

/* A few frames let raygui and the layout settle (scroll sizes are measured
 * during the previous frame) before the screenshot is taken. */
#define MAIN_SCREENSHOT_FRAME_COUNT 10
#define MAIN_DECIMAL_BASE 10
#define MAIN_MAX_WINDOW_SIZE 16384
#define MAIN_USAGE \
    "usage: scrcpy-gui [--screenshot <file.png> [width height]] [--sample]\n" \
    "                  [--tab <index>] [--search <text>]\n"

/* What the command line asked for. */
typedef struct CommandLine {
    bool is_screenshot_mode;
    const char *screenshot_path; /* Points into argv. */
    int width;
    int height;
    bool is_sample_mode;
    int tab_index;
    const char *search_text;     /* Points into argv, or NULL. */
} CommandLine;

/* Everything the main loop works with. */
typedef struct MainContext {
    UiContext ui;
    App *app;                    /* Owned by main(). */
    MainScreenState state;
    MainScreenActions actions;
    const CommandLine *command_line;
} MainContext;

static bool main_parse_number(const char *text, long max_value, int *number_out)
{
    char *end = NULL;
    errno = 0;
    long value = strtol(text, &end, MAIN_DECIMAL_BASE);
    if (errno != 0 || end == text || *end != '\0') {
        return false;
    }
    if (value < 0 || value > max_value) {
        return false;
    }
    /* Safe: the value was just checked to be within 0..max_value (an int). */
    *number_out = (int)value;
    return true;
}

/* Reads "--screenshot <path> [width height]". Returns how many arguments it used. */
static int main_parse_screenshot(int argc, char **argv, int arg_index, CommandLine *command_line)
{
    if (arg_index + 1 >= argc) {
        return 0;
    }
    command_line->is_screenshot_mode = true;
    command_line->screenshot_path = argv[arg_index + 1];
    bool has_size = arg_index + 3 < argc
                    && main_parse_number(argv[arg_index + 2], MAIN_MAX_WINDOW_SIZE,
                                         &command_line->width)
                    && main_parse_number(argv[arg_index + 3], MAIN_MAX_WINDOW_SIZE,
                                         &command_line->height);
    if (!has_size) {
        command_line->width = MAIN_DEFAULT_WIDTH;
        command_line->height = MAIN_DEFAULT_HEIGHT;
        return 2;
    }
    return 4;
}

/* Reads the option at argv[arg_index]. Returns how many arguments it used,
 * or 0 when the option is unknown or its value is missing or invalid. */
static int main_parse_option(int argc, char **argv, int arg_index, CommandLine *command_line)
{
    const char *option = argv[arg_index];
    bool has_value = arg_index + 1 < argc;
    if (strcmp(option, "--screenshot") == 0) {
        return main_parse_screenshot(argc, argv, arg_index, command_line);
    }
    if (strcmp(option, "--sample") == 0) {
        command_line->is_sample_mode = true;
        return 1;
    }
    if (strcmp(option, "--tab") == 0 && has_value) {
        bool is_valid = main_parse_number(argv[arg_index + 1], OPTION_TAB_COUNT - 1,
                                          &command_line->tab_index);
        return is_valid ? 2 : 0;
    }
    if (strcmp(option, "--search") == 0 && has_value) {
        command_line->search_text = argv[arg_index + 1];
        return 2;
    }
    return 0;
}

static bool main_parse_command_line(int argc, char **argv, CommandLine *command_line)
{
    *command_line = (CommandLine){ 0 };
    command_line->width = MAIN_DEFAULT_WIDTH;
    command_line->height = MAIN_DEFAULT_HEIGHT;
    int arg_index = 1;
    while (arg_index < argc) {
        int used_count = main_parse_option(argc, argv, arg_index, command_line);
        if (used_count == 0) {
            return false;
        }
        arg_index += used_count;
    }
    return true;
}

static bool main_has_user_input(void)
{
    Vector2 mouse_delta = GetMouseDelta();
    bool has_mouse_motion = mouse_delta.x != 0.0f || mouse_delta.y != 0.0f;
    bool has_mouse_button = IsMouseButtonDown(MOUSE_BUTTON_LEFT)
                            || IsMouseButtonDown(MOUSE_BUTTON_RIGHT)
                            || IsMouseButtonDown(MOUSE_BUTTON_MIDDLE);
    bool has_wheel = GetMouseWheelMove() != 0.0f;
    /* GetKeyPressed() takes keys out of raylib's queue. It is called after
     * the frame was drawn, so raygui has already seen them, and raylib
     * empties the queue at the start of the next frame anyway. */
    bool has_key = GetKeyPressed() != 0;
    return has_mouse_motion || has_mouse_button || has_wheel || has_key || IsWindowResized();
}

/*
 * raylib redraws the whole window every frame, like a game. Drawing 60 times
 * a second while nobody touches the window wastes CPU and battery, so the
 * rate drops to MAIN_IDLE_FPS once there has been no input for
 * MAIN_ACTIVE_LINGER_SECONDS, and goes back up as soon as input arrives.
 *
 * EnableEventWaiting() would save even more, but it sleeps until the next
 * input event: the log would stop updating while scrcpy prints output and
 * the user does not move the mouse. A low idle rate keeps it alive.
 *
 * While a text field is being edited the rate stays high: raygui counts
 * frames for repeating held keys, which would be six times slower at 10 FPS.
 */
static void main_update_frame_rate(const UiContext *ui, double *last_input_time)
{
    double now = GetTime();
    if (main_has_user_input() || ui->active_widget_id != UI_WIDGET_NONE) {
        *last_input_time = now;
    }
    bool is_active = (now - *last_input_time) < MAIN_ACTIVE_LINGER_SECONDS;
    SetTargetFPS(is_active ? MAIN_ACTIVE_FPS : MAIN_IDLE_FPS);
}

static bool main_save_screenshot(const char *path)
{
    /* raylib batches drawing: flush it so the frame is complete in the
     * buffer. Reading happens before EndDrawing() because after the buffer
     * swap the back buffer's content is undefined. LoadImageFromScreen() +
     * ExportImage() are used instead of TakeScreenshot(), which puts a
     * relative path in the program's folder instead of the working folder. */
    rlDrawRenderBatchActive();
    Image image = LoadImageFromScreen();
    bool is_saved = ExportImage(image, path);
    UnloadImage(image);
    return is_saved;
}

/* Refreshes the views: from the App, or from the sample data in --sample mode. */
static void main_fill_views(MainContext *context)
{
    if (context->command_line->is_sample_mode) {
        sample_view_fill(&context->state);
        return;
    }
    app_update_sessions(context->app);
    app_bridge_fill_view(context->app, GetTime(), &context->state);
}

/* Draws one frame. Saves it to 'screenshot_path' when that is not NULL. */
static bool main_draw_frame(MainContext *context, const char *screenshot_path)
{
    bool is_saved = true;
    main_fill_views(context);
    BeginDrawing();
    ClearBackground(GetColor(THEME_COLOR_BODY));
    ui_begin_frame(&context->ui);
    screen_main_draw(&context->ui, &context->state, &context->actions);
    ui_end_frame(&context->ui);
    if (screenshot_path != NULL) {
        is_saved = main_save_screenshot(screenshot_path);
    }
    EndDrawing();
    /* The sample views are not backed by an App, so their clicks go nowhere. */
    if (!context->command_line->is_sample_mode) {
        app_bridge_apply_actions(context->app, &context->state, &context->actions, GetTime());
    }
    return is_saved;
}

static int main_run_screenshot(MainContext *context)
{
    /* Without a path the frames below are never saved, so their result is always true. */
    for (int frame_index = 1; frame_index < MAIN_SCREENSHOT_FRAME_COUNT; frame_index++) {
        (void)main_draw_frame(context, NULL);
    }
    const char *path = context->command_line->screenshot_path;
    if (!main_draw_frame(context, path)) {
        fprintf(stderr, "scrcpy-gui: could not save the screenshot to %s\n", path);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

static int main_run_interactive(MainContext *context)
{
    double last_input_time = GetTime();
    while (!WindowShouldClose()) {
        /* No screenshot is taken here, so the result is always true. */
        (void)main_draw_frame(context, NULL);
        main_update_frame_rate(&context->ui, &last_input_time);
    }
    return EXIT_SUCCESS;
}

static void main_open_window(const CommandLine *command_line)
{
    unsigned int flags = FLAG_WINDOW_RESIZABLE;
    /* Screenshots skip HiDPI so the PNG has exactly the requested size;
     * with HiDPI on a 150% display it would be 1.5 times larger. */
    if (!command_line->is_screenshot_mode) {
        flags |= FLAG_WINDOW_HIGHDPI;
    }
    SetConfigFlags(flags);
    InitWindow(command_line->width, command_line->height, MAIN_WINDOW_TITLE);
    SetWindowMinSize(MAIN_MIN_WIDTH, MAIN_MIN_HEIGHT);
    /* Escape ends editing in a text field; it must not close the program. */
    SetExitKey(KEY_NULL);
    SetTargetFPS(MAIN_ACTIVE_FPS);
}

/* Sets up the screen state and applies --tab / --search. */
static void main_prepare_state(MainContext *context)
{
    const CommandLine *command_line = context->command_line;
    screen_main_init(&context->state, &context->app->options);
    context->state.selected_tab = (OptionTab)command_line->tab_index;
    if (command_line->search_text != NULL
        && !text_copy(context->state.search_text, sizeof(context->state.search_text),
                      command_line->search_text)) {
        fprintf(stderr, "scrcpy-gui: the search text was cut to fit the search field\n");
    }
    /* Ask adb once at start; on failure App's status_message says why and
     * the window shows it. The sample mode does not use adb at all. */
    if (!command_line->is_sample_mode) {
        (void)app_refresh_devices(context->app);
    }
}

static int main_run(const CommandLine *command_line, App *app, const Theme *theme)
{
    MainContext context = { 0 };
    context.app = app;
    context.command_line = command_line;
    ui_context_init(&context.ui, theme);
    main_prepare_state(&context);
    if (command_line->is_screenshot_mode) {
        return main_run_screenshot(&context);
    }
    return main_run_interactive(&context);
}

int main(int argc, char **argv)
{
    CommandLine command_line;
    if (!main_parse_command_line(argc, argv, &command_line)) {
        fprintf(stderr, MAIN_USAGE);
        return EXIT_FAILURE;
    }
    /* App is large (option values and session logs), so it lives on the heap. */
    App *app = malloc(sizeof(*app));
    if (app == NULL) {
        fprintf(stderr, "scrcpy-gui: out of memory\n");
        return EXIT_FAILURE;
    }
    app_init(app);
    main_open_window(&command_line);

    Theme theme;
    if (!theme_load(&theme)) {
        fprintf(stderr, "scrcpy-gui: fonts not found, using the built-in font\n");
    }
    theme_apply(&theme);
    int exit_code = main_run(&command_line, app, &theme);

    theme_unload(&theme);
    CloseWindow();
    app_free(app);
    free(app);
    return exit_code;
}
