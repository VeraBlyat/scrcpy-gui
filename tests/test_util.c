/*
 * test_util.c - tests for util/text, util/string_list and util/text_buffer.
 */
#include "test_framework.h"

#include <string.h>

#include "util/string_list.h"
#include "util/text.h"
#include "util/text_buffer.h"

static void test_text_copy_fits(void)
{
    char buffer[16];
    CHECK(text_copy(buffer, sizeof(buffer), "hello"));
    CHECK(strcmp(buffer, "hello") == 0);
}

static void test_text_copy_truncates_and_terminates(void)
{
    char buffer[4];
    CHECK(!text_copy(buffer, sizeof(buffer), "hello"));
    CHECK(strcmp(buffer, "hel") == 0);
}

static void test_text_starts_with(void)
{
    CHECK(text_starts_with("model:Pixel_8", "model:"));
    CHECK(!text_starts_with("device", "model:"));
    CHECK(!text_starts_with(NULL, "model:"));
}

static void test_string_list_append_copies_text(void)
{
    StringList list;
    string_list_init(&list);

    char changing_text[16] = "first";
    CHECK(string_list_append(&list, changing_text));
    text_copy(changing_text, sizeof(changing_text), "changed");

    /* The list kept its own copy, so changing the original has no effect. */
    CHECK(strcmp(string_list_get(&list, 0), "first") == 0);
    string_list_free(&list);
}

static void test_string_list_grows_past_first_capacity(void)
{
    StringList list;
    string_list_init(&list);
    for (int item_number = 0; item_number < 100; item_number++) {
        CHECK(string_list_append_format(&list, "item-%d", item_number));
    }
    CHECK(list.count == 100);
    CHECK(strcmp(string_list_get(&list, 99), "item-99") == 0);
    CHECK(string_list_get(&list, 100) == NULL);
    string_list_free(&list);
    CHECK(list.count == 0);
}

static void test_text_buffer_appends(void)
{
    TextBuffer buffer;
    text_buffer_init(&buffer, 1000);
    CHECK(strcmp(text_buffer_get_text(&buffer), "") == 0);
    CHECK(text_buffer_append(&buffer, "abc", 3));
    CHECK(text_buffer_append(&buffer, "def", 3));
    CHECK(strcmp(text_buffer_get_text(&buffer), "abcdef") == 0);
    text_buffer_free(&buffer);
}

static void test_text_buffer_drops_oldest_whole_lines(void)
{
    TextBuffer buffer;
    text_buffer_init(&buffer, 12);
    const char *log_text = "line one\nline two\nline three\n";
    CHECK(text_buffer_append(&buffer, log_text, strlen(log_text)));
    CHECK(strcmp(text_buffer_get_text(&buffer), "line three\n") == 0);
    CHECK(buffer.length <= buffer.max_length);
    text_buffer_free(&buffer);
}

int main(void)
{
    RUN_TEST(test_text_copy_fits);
    RUN_TEST(test_text_copy_truncates_and_terminates);
    RUN_TEST(test_text_starts_with);
    RUN_TEST(test_string_list_append_copies_text);
    RUN_TEST(test_string_list_grows_past_first_capacity);
    RUN_TEST(test_text_buffer_appends);
    RUN_TEST(test_text_buffer_drops_oldest_whole_lines);
    return test_summary();
}
