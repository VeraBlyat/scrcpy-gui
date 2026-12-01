/*
 * test_model_cmdline.c - tests for model/cmdline: building scrcpy arguments
 * from option values and formatting them for display.
 */
#include "test_framework.h"

#include <string.h>

#include "model/cmdline.h"
#include "util/text.h"

/* Returns the value slot of the option 'id'; the id must exist in the table. */
static OptionValue *find_value(OptionSet *option_set, const char *id)
{
    size_t option_index = 0;
    CHECK(options_find(id, &option_index));
    return &option_set->values[option_index];
}

/* Builds the arguments with no serial and checks there is exactly one. */
static void check_single_argument(const OptionSet *option_set, const char *expected)
{
    StringList arguments;
    string_list_init(&arguments);
    CHECK(cmdline_build(option_set, NULL, &arguments));
    CHECK(arguments.count == 1);
    CHECK(arguments.count == 1 && strcmp(string_list_get(&arguments, 0), expected) == 0);
    string_list_free(&arguments);
}

static void test_cmdline_defaults_give_no_arguments(void)
{
    OptionSet option_set;
    options_reset_to_defaults(&option_set);
    StringList arguments;
    string_list_init(&arguments);
    CHECK(cmdline_build(&option_set, "", &arguments));
    CHECK(arguments.count == 0);
    string_list_free(&arguments);
}

static void test_cmdline_bool_checked_adds_flag(void)
{
    OptionSet option_set;
    options_reset_to_defaults(&option_set);
    find_value(&option_set, "fullscreen")->bool_value = true;
    check_single_argument(&option_set, "--fullscreen");
}

static void test_cmdline_inverted_bool_unchecked_adds_flag(void)
{
    OptionSet option_set;
    options_reset_to_defaults(&option_set);
    find_value(&option_set, "audio_enabled")->bool_value = false;
    check_single_argument(&option_set, "--no-audio");
}

static void test_cmdline_int_adds_suffix(void)
{
    OptionSet option_set;
    options_reset_to_defaults(&option_set);
    find_value(&option_set, "video_bit_rate")->int_value = 16;
    check_single_argument(&option_set, "--video-bit-rate=16M");
}

static void test_cmdline_int_without_suffix(void)
{
    OptionSet option_set;
    options_reset_to_defaults(&option_set);
    find_value(&option_set, "max_fps")->int_value = 60;
    check_single_argument(&option_set, "--max-fps=60");
}

static void test_cmdline_choice_adds_value(void)
{
    OptionSet option_set;
    options_reset_to_defaults(&option_set);
    find_value(&option_set, "video_codec")->choice_index = 1;
    check_single_argument(&option_set, "--video-codec=h265");
}

static void test_cmdline_invalid_choice_fails(void)
{
    OptionSet option_set;
    options_reset_to_defaults(&option_set);
    find_value(&option_set, "video_codec")->choice_index = 99;
    StringList arguments;
    string_list_init(&arguments);
    CHECK(!cmdline_build(&option_set, NULL, &arguments));
    string_list_free(&arguments);
}

static void test_cmdline_text_adds_value(void)
{
    OptionSet option_set;
    options_reset_to_defaults(&option_set);
    text_copy(find_value(&option_set, "window_title")->text_value, OPTION_TEXT_MAX, "My phone");
    check_single_argument(&option_set, "--window-title=My phone");
}

static void test_cmdline_serial_comes_first(void)
{
    OptionSet option_set;
    options_reset_to_defaults(&option_set);
    find_value(&option_set, "fullscreen")->bool_value = true;
    StringList arguments;
    string_list_init(&arguments);
    CHECK(string_list_append(&arguments, "left over from before"));
    CHECK(cmdline_build(&option_set, "R58M123", &arguments));
    CHECK(arguments.count == 2);
    CHECK(strcmp(string_list_get(&arguments, 0), "--serial=R58M123") == 0);
    CHECK(strcmp(string_list_get(&arguments, 1), "--fullscreen") == 0);
    string_list_free(&arguments);
}

static void test_cmdline_build_rejects_null(void)
{
    OptionSet option_set;
    options_reset_to_defaults(&option_set);
    StringList arguments;
    string_list_init(&arguments);
    CHECK(!cmdline_build(NULL, NULL, &arguments));
    CHECK(!cmdline_build(&option_set, NULL, NULL));
    string_list_free(&arguments);
}

static void test_cmdline_display_quotes_spaces(void)
{
    StringList arguments;
    string_list_init(&arguments);
    CHECK(string_list_append(&arguments, "--serial=abc"));
    CHECK(string_list_append(&arguments, "--window-title=My phone"));
    char buffer[128];
    CHECK(cmdline_to_display_string(&arguments, buffer, sizeof(buffer)));
    CHECK(strcmp(buffer, "scrcpy --serial=abc \"--window-title=My phone\"") == 0);
    string_list_free(&arguments);
}

static void test_cmdline_display_reports_truncation(void)
{
    StringList arguments;
    string_list_init(&arguments);
    CHECK(string_list_append(&arguments, "--fullscreen"));
    char buffer[12];
    CHECK(!cmdline_to_display_string(&arguments, buffer, sizeof(buffer)));
    CHECK(strcmp(buffer, "scrcpy --fu") == 0);
    string_list_free(&arguments);
}

int main(void)
{
    RUN_TEST(test_cmdline_defaults_give_no_arguments);
    RUN_TEST(test_cmdline_bool_checked_adds_flag);
    RUN_TEST(test_cmdline_inverted_bool_unchecked_adds_flag);
    RUN_TEST(test_cmdline_int_adds_suffix);
    RUN_TEST(test_cmdline_int_without_suffix);
    RUN_TEST(test_cmdline_choice_adds_value);
    RUN_TEST(test_cmdline_invalid_choice_fails);
    RUN_TEST(test_cmdline_text_adds_value);
    RUN_TEST(test_cmdline_serial_comes_first);
    RUN_TEST(test_cmdline_build_rejects_null);
    RUN_TEST(test_cmdline_display_quotes_spaces);
    RUN_TEST(test_cmdline_display_reports_truncation);
    return test_summary();
}
