/*
 * test_model_options.c - tests for model/options: the shape of the option
 * table and the functions that read it.
 */
#include "test_framework.h"

#include <string.h>

#include "model/options.h"
#include "util/text.h"

/* Checks the fields every row needs, whatever its type. */
static void check_common_fields(const OptionDefinition *definition)
{
    CHECK(definition->id != NULL);
    CHECK(definition->label != NULL);
    CHECK(definition->group != NULL);
    CHECK(definition->help != NULL);
    CHECK(text_starts_with(definition->flag, "--"));
    CHECK((int)definition->tab >= 0 && definition->tab < OPTION_TAB_COUNT);
}

static void check_int_fields(const OptionDefinition *definition)
{
    CHECK(definition->min_int <= definition->default_int);
    CHECK(definition->default_int <= definition->max_int);
    CHECK(definition->step_int > 0);
}

/* The arrays end with a NULL entry, so finding it right at choice_count
 * proves they hold exactly choice_count entries. */
static void check_choice_fields(const OptionDefinition *definition)
{
    CHECK(definition->choice_values != NULL);
    CHECK(definition->choice_labels != NULL);
    CHECK(definition->choice_count > 0);
    CHECK(definition->default_choice >= 0);
    CHECK(definition->default_choice < definition->choice_count);
    for (int choice_index = 0; choice_index < definition->choice_count; choice_index++) {
        CHECK(definition->choice_values[choice_index] != NULL);
        CHECK(definition->choice_labels[choice_index] != NULL);
    }
    CHECK(definition->choice_values[definition->choice_count] == NULL);
    CHECK(definition->choice_labels[definition->choice_count] == NULL);
}

static void test_options_table_rows_are_well_formed(void)
{
    CHECK(options_count() > 0);
    CHECK(options_count() <= OPTIONS_MAX_COUNT);
    for (size_t option_index = 0; option_index < options_count(); option_index++) {
        const OptionDefinition *definition = options_get(option_index);
        CHECK(definition != NULL);
        check_common_fields(definition);
        if (definition->type == OPTION_TYPE_INT) {
            check_int_fields(definition);
        }
        if (definition->type == OPTION_TYPE_CHOICE) {
            check_choice_fields(definition);
        }
    }
}

static void test_options_ids_are_unique(void)
{
    for (size_t option_index = 0; option_index < options_count(); option_index++) {
        const char *id = options_get(option_index)->id;
        for (size_t other_index = option_index + 1; other_index < options_count();
             other_index++) {
            CHECK(strcmp(id, options_get(other_index)->id) != 0);
        }
    }
}

static void test_options_get_out_of_range_returns_null(void)
{
    CHECK(options_get(options_count()) == NULL);
}

static void test_options_find_known_id(void)
{
    size_t option_index = 0;
    CHECK(options_find("video_bit_rate", &option_index));
    CHECK(strcmp(options_get(option_index)->flag, "--video-bit-rate") == 0);
}

static void test_options_find_unknown_id(void)
{
    size_t option_index = 12345;
    CHECK(!options_find("no_such_option", &option_index));
    CHECK(option_index == 12345);
    CHECK(!options_find(NULL, &option_index));
    CHECK(!options_find("video_bit_rate", NULL));
}

static void test_options_reset_sets_defaults(void)
{
    OptionSet option_set;
    memset(&option_set, 0x5A, sizeof(option_set));
    options_reset_to_defaults(&option_set);

    size_t option_index = 0;
    CHECK(options_find("audio_enabled", &option_index));
    CHECK(option_set.values[option_index].bool_value);
    CHECK(options_find("audio_buffer", &option_index));
    CHECK(option_set.values[option_index].int_value == 50);
    CHECK(options_find("window_title", &option_index));
    CHECK(option_set.values[option_index].text_value[0] == '\0');
}

static void test_options_tab_names(void)
{
    CHECK(strcmp(options_tab_name(OPTION_TAB_VIDEO), "Video") == 0);
    CHECK(strcmp(options_tab_name(OPTION_TAB_RECORDING), "Recording") == 0);
    CHECK(strcmp(options_tab_name(OPTION_TAB_VIRTUAL_DISPLAY), "Virtual display") == 0);
    CHECK(strcmp(options_tab_name(OPTION_TAB_ADVANCED), "Advanced") == 0);
    CHECK(strcmp(options_tab_name(OPTION_TAB_COUNT), "") == 0);
}

static void test_options_join_choice_labels(void)
{
    size_t option_index = 0;
    CHECK(options_find("video_codec", &option_index));
    char buffer[64];
    CHECK(options_join_choice_labels(options_get(option_index), buffer, sizeof(buffer)));
    CHECK(strcmp(buffer, "H.264;H.265;AV1") == 0);
}

static void test_options_join_choice_labels_reports_truncation(void)
{
    size_t option_index = 0;
    CHECK(options_find("video_codec", &option_index));
    char buffer[8];
    CHECK(!options_join_choice_labels(options_get(option_index), buffer, sizeof(buffer)));
    CHECK(strlen(buffer) < sizeof(buffer));
}

static void test_options_join_choice_labels_rejects_other_types(void)
{
    size_t option_index = 0;
    CHECK(options_find("fullscreen", &option_index));
    char buffer[64];
    CHECK(!options_join_choice_labels(options_get(option_index), buffer, sizeof(buffer)));
    CHECK(!options_join_choice_labels(NULL, buffer, sizeof(buffer)));
}

int main(void)
{
    RUN_TEST(test_options_table_rows_are_well_formed);
    RUN_TEST(test_options_ids_are_unique);
    RUN_TEST(test_options_get_out_of_range_returns_null);
    RUN_TEST(test_options_find_known_id);
    RUN_TEST(test_options_find_unknown_id);
    RUN_TEST(test_options_reset_sets_defaults);
    RUN_TEST(test_options_tab_names);
    RUN_TEST(test_options_join_choice_labels);
    RUN_TEST(test_options_join_choice_labels_reports_truncation);
    RUN_TEST(test_options_join_choice_labels_rejects_other_types);
    return test_summary();
}
