#include <assert.h>
#include <stdio.h>
#include "listnav.h"

static void test_step_selection(void)
{
    assert(PSListNavStepSelection(0, -1, 3) == 0);
    assert(PSListNavStepSelection(1, 1, 3) == 2);
    assert(PSListNavStepSelection(2, 1, 3) == 2);
    assert(PSListNavStepSelection(-1, 1, 3) == 0);
    assert(PSListNavStepSelection(5, 1, 3) == 2);
    assert(PSListNavStepSelection(0, 1, 0) == -1);
    assert(PSListNavStepSelection(0, -1, -2) == -1);
}

static void test_page_top(void)
{
    assert(PSListNavPageTop(0, 20, 5, true) == 5);
    assert(PSListNavPageTop(10, 20, 5, true) == 15);
    assert(PSListNavPageTop(15, 20, 5, true) == 15);
    assert(PSListNavPageTop(15, 20, 5, false) == 10);
    assert(PSListNavPageTop(2, 20, 5, false) == 0);
    assert(PSListNavPageTop(0, 3, 5, true) == 0);
    assert(PSListNavPageTop(0, 0, 5, true) == 0);
    assert(PSListNavPageTop(0, 3, 0, true) == 1);
    assert(PSListNavPageTop(9, 20, 5, true) == 14);
}

static void test_entry_selection(void)
{
    assert(PSListNavEntrySelection(5, 3, 10, 6) == 6);
    assert(PSListNavEntrySelection(5, 3, 10, 4) == 5);
    assert(PSListNavEntrySelection(5, 3, 10, 8) == 5);
    assert(PSListNavEntrySelection(5, 3, 10, -1) == 5);
    assert(PSListNavEntrySelection(0, 3, 0, 0) == -1);
    assert(PSListNavEntrySelection(9, 0, 10, 9) == 9);
    assert(PSListNavEntrySelection(99, 3, 10, 5) == 7);
}

static void test_top_for_selection(void)
{
    assert(PSListNavTopForSelection(0, 5, 20, 0) == 0);
    assert(PSListNavTopForSelection(0, 5, 20, 4) == 0);
    assert(PSListNavTopForSelection(0, 5, 20, 5) == 1);
    assert(PSListNavTopForSelection(10, 5, 20, 12) == 10);
    assert(PSListNavTopForSelection(10, 5, 20, 9) == 9);
    assert(PSListNavTopForSelection(10, 5, 20, 19) == 15);
    assert(PSListNavTopForSelection(0, 5, 3, 2) == 0);
    assert(PSListNavTopForSelection(0, 5, 0, 0) == 0);
    assert(PSListNavTopForSelection(0, 0, 3, 2) == 2);
    assert(PSListNavTopForSelection(99, 3, 10, 9) == 7);
    assert(PSListNavTopForSelection(10, 5, 20, -1) == 0);
}

int main(void)
{
    test_step_selection();
    test_page_top();
    test_entry_selection();
    test_top_for_selection();
    puts("list nav tests passed");
    return 0;
}
