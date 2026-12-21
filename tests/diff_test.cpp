// Tests for policy_diff. Run from the repository root (ctest does this).
#include "tinytest.h"

#include <stdio.h>
#include <string>

#include "config.h"
#include "globals.h"
#include "policy_diff.h"

// Runs policy_diff and returns its value. The text written to out is kept in *text.
static int run_diff(const char* oldPath, const char* newPath, DiffSummary* sum, std::string* text)
{
    FILE* f = tmpfile();
    int rc;
    char buf[256];
    size_t n;

    memset(sum, 0, sizeof(*sum));
    TT_CHECK(f != NULL);
    if (f == NULL) {
        return -99;
    }
    rc = policy_diff(oldPath, newPath, f, sum);
    rewind(f);
    text->clear();
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        text->append(buf, n);
    }
    fclose(f);
    return rc;
}

static int count_lines_starting(const std::string& text, char c)
{
    int count = 0;
    size_t pos = 0;
    while (pos < text.size()) {
        if (text[pos] == c) {
            count++;
        }
        pos = text.find('\n', pos);
        if (pos == std::string::npos) {
            break;
        }
        pos++;
    }
    return count;
}

TT_TEST(identical_files)
{
    DiffSummary sum;
    std::string text;
    globals_init();
    TT_CHECK(config_load(nullptr));

    TT_CHECK_EQ(run_diff("tests/data/diff/abc.txt", "tests/data/diff/abc.txt", &sum, &text), 0);
    TT_CHECK_EQ(sum.added, 0);
    TT_CHECK_EQ(sum.removed, 0);
    TT_CHECK_EQ(sum.changed, 0);
    TT_CHECK_EQ(sum.moved, 0);
    TT_CHECK_EQ(sum.unchanged, 3);
    TT_CHECK_EQ(count_lines_starting(text, '+') + count_lines_starting(text, '-') +
                count_lines_starting(text, '~'), 0);
    TT_CHECK(text.find("0 added, 0 removed, 0 changed, 0 moved, 3 unchanged") != std::string::npos);
}

#define D "tests/data/diff/"

// Runs old->new and checks return value, summary text and +/-/~ line counts.
static void check_diff(const char* newFile, int rc, const char* summary, int plus, int minus, int tilde)
{
    DiffSummary sum;
    std::string text;
    std::string newPath = std::string(D) + newFile;
    globals_init();
    TT_CHECK(config_load(nullptr));
    TT_CHECK_EQ(run_diff(D "abc.txt", newPath.c_str(), &sum, &text), rc);
    TT_CHECK(text.find(summary) != std::string::npos);
    TT_CHECK_EQ(count_lines_starting(text, '+'), plus);
    TT_CHECK_EQ(count_lines_starting(text, '-'), minus);
    TT_CHECK_EQ(count_lines_starting(text, '~'), tilde);
}

TT_TEST(insert_at_top_is_one_added)
{
    check_diff("insert_top_new.txt", 1, "1 added, 0 removed, 0 changed, 0 moved, 3 unchanged", 1, 0, 0);
}

TT_TEST(remove_one_line)
{
    check_diff("remove_one_new.txt", 1, "0 added, 1 removed, 0 changed, 0 moved, 2 unchanged", 0, 1, 0);
}

TT_TEST(swap_marks_both)
{
    check_diff("swap_new.txt", 1, "0 added, 0 removed, 0 changed, 2 moved, 1 unchanged", 0, 0, 2);
}

TT_TEST(edit_action_is_changed)
{
    check_diff("edit_action_new.txt", 1, "0 added, 0 removed, 1 changed, 0 moved, 2 unchanged", 1, 1, 0);
}

TT_TEST(append_low_prio)
{
    check_diff("append_low_new.txt", 1, "1 added, 0 removed, 0 changed, 0 moved, 3 unchanged", 1, 0, 0);
}

TT_TEST(prio_change_is_changed_only)
{
    check_diff("prio_change_new.txt", 1, "0 added, 0 removed, 1 changed, 0 moved, 2 unchanged", 1, 1, 0);
}

TT_TEST(rotation_three_moved)
{
    check_diff("rotation_new.txt", 1, "0 added, 0 removed, 0 changed, 3 moved, 0 unchanged", 0, 0, 3);
}

TT_TEST(swap_plus_edit)
{
    check_diff("swap_edit_new.txt", 1, "0 added, 0 removed, 1 changed, 1 moved, 1 unchanged", 1, 1, 1);
}

TT_TEST(unnamed_insert_not_changed)
{
    DiffSummary sum;
    std::string text;
    globals_init();
    TT_CHECK(config_load(nullptr));
    TT_CHECK_EQ(run_diff(D "unnamed_old.txt", D "unnamed_insert_new.txt", &sum, &text), 1);
    TT_CHECK(text.find("1 added, 0 removed, 0 changed, 0 moved, 3 unchanged") != std::string::npos);
    TT_CHECK_EQ(count_lines_starting(text, '+'), 1);
    TT_CHECK_EQ(count_lines_starting(text, '-'), 0);
}

TT_TEST(duplicate_names_identical_files)
{
    DiffSummary sum;
    std::string text;
    globals_init();
    TT_CHECK(config_load(nullptr));
    TT_CHECK_EQ(run_diff(D "dup.txt", D "dup.txt", &sum, &text), 0);
    TT_CHECK(text.find("0 added, 0 removed, 0 changed, 0 moved, 3 unchanged") != std::string::npos);
}

TT_TEST(unnamed_edit_rank_pairing)
{
    DiffSummary sum;
    std::string text;
    globals_init();
    TT_CHECK(config_load(nullptr));
    TT_CHECK_EQ(run_diff(D "unnamed2_old.txt", D "unnamed2_new.txt", &sum, &text), 1);
    TT_CHECK(text.find("0 added, 0 removed, 1 changed, 0 moved, 1 unchanged") != std::string::npos);
}

TT_TEST(empty_old_all_added)
{
    DiffSummary sum;
    std::string text;
    globals_init();
    TT_CHECK(config_load(nullptr));
    TT_CHECK_EQ(run_diff(D "empty.txt", D "abc.txt", &sum, &text), 1);
    TT_CHECK(text.find("3 added, 0 removed, 0 changed, 0 moved, 0 unchanged") != std::string::npos);
    TT_CHECK_EQ(g_ruleCount, 3);
}

TT_TEST(empty_new_all_removed)
{
    DiffSummary sum;
    std::string text;
    globals_init();
    TT_CHECK(config_load(nullptr));
    TT_CHECK_EQ(run_diff(D "abc.txt", D "empty.txt", &sum, &text), 1);
    TT_CHECK(text.find("0 added, 3 removed, 0 changed, 0 moved, 0 unchanged") != std::string::npos);
    TT_CHECK_EQ(g_ruleCount, 0);
}

int main()
{
    return tt_run_all();
}
