/*
 * test_framework.h - the smallest possible test helper.
 *
 * Each tests/test_<module>.c file is its own program. Its main() calls
 * RUN_TEST(test_function) for each test and returns test_summary().
 *
 *     static void test_text_copy_truncates(void)
 *     {
 *         char buffer[4];
 *         CHECK(!text_copy(buffer, sizeof(buffer), "hello"));
 *         CHECK(strcmp(buffer, "hel") == 0);
 *     }
 *
 *     int main(void)
 *     {
 *         RUN_TEST(test_text_copy_truncates);
 *         return test_summary();
 *     }
 *
 * CHECK and RUN_TEST are the only macros with logic allowed in this project
 * (see CODING_RULES.md, section 9): a macro is needed to report the file,
 * line and text of the failing check.
 */
#ifndef SCRCPY_GUI_TESTS_TEST_FRAMEWORK_H
#define SCRCPY_GUI_TESTS_TEST_FRAMEWORK_H

#include <stdio.h>

/* Counters shared by all tests in one test program. 'static' keeps them
 * private to that program's single .c file. */
static int test_checks_failed = 0;
static int test_tests_run = 0;

/* Records a failure (and prints where it happened) when 'condition' is false. */
#define CHECK(condition)                                                    \
    do {                                                                    \
        if (!(condition)) {                                                 \
            printf("  FAILED %s:%d: %s\n", __FILE__, __LINE__, #condition); \
            test_checks_failed++;                                           \
        }                                                                   \
    } while (0)

/* Runs one test function and prints its name. */
#define RUN_TEST(test_function)                 \
    do {                                        \
        printf("%s\n", #test_function);         \
        test_function();                        \
        test_tests_run++;                       \
    } while (0)

/* Prints the result and returns the program's exit code (0 = all passed). */
static int test_summary(void)
{
    printf("%d tests run, %d checks failed\n", test_tests_run, test_checks_failed);
    return test_checks_failed == 0 ? 0 : 1;
}

#endif /* SCRCPY_GUI_TESTS_TEST_FRAMEWORK_H */
