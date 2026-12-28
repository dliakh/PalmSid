#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "db.h"
#include "engine.h"
#include "navstate.h"

UInt16 StrLen(const Char *string)
{
    UInt16 length;

    for (length = 0; string[length] != '\0'; length++) {
    }
    return length;
}

Int16 StrCompare(const Char *first, const Char *second)
{
    while (*first != '\0' && *first == *second) {
        first++;
        second++;
    }
    if ((UInt8)*first < (UInt8)*second) {
        return -1;
    }
    if ((UInt8)*first > (UInt8)*second) {
        return 1;
    }
    return 0;
}

Char *StrCopy(Char *target, const Char *source)
{
    strcpy(target, source);
    return target;
}

Char *StrNCopy(Char *target, const Char *source, Int16 count)
{
    Int16 index;

    for (index = 0; index < count && source[index] != '\0'; index++) {
        target[index] = source[index];
    }
    target[index] = '\0';
    return target;
}

void *MemMove(void *target, const void *source, size_t count)
{
    return memmove(target, source, count);
}

static const Char *sResolvableTitle = NULL;

Err PSDBFindByTitle(const Char *title, UInt16 *indexP)
{
    if (sResolvableTitle != NULL &&
        StrCompare(title, sResolvableTitle) == 0) {
        if (indexP != NULL) {
            *indexP = 7;
        }
        return errNone;
    }
    return PS_ERR_NOT_FOUND;
}

static void test_history(void)
{
    Char key[8];
    Char popped[PS_TITLE_MAX + 1];
    UInt16 index;

    PSNavReset();
    assert(!PSNavPop(popped, sizeof(popped)));
    for (index = 0; index <= PS_HISTORY_DEPTH; index++) {
        StrCopy(key, "t0");
        key[1] = (Char)('0' + (index / 10));
        key[2] = (Char)('0' + (index % 10));
        key[3] = '\0';
        PSNavPush(key);
    }
    assert(PSNavPop(popped, sizeof(popped)));
    assert(StrCompare(popped, "t16") == 0);
    for (index = 0; index < PS_HISTORY_DEPTH - 1; index++) {
        assert(PSNavPop(popped, sizeof(popped)));
    }
    assert(!PSNavPop(popped, sizeof(popped)));
}

static void test_history_canonicalizes(void)
{
    Char popped[PS_TITLE_MAX + 1];

    PSNavReset();
    PSNavPush("  Mixed   Case  ");
    assert(PSNavPop(popped, sizeof(popped)));
    assert(StrCompare(popped, "mixed case") == 0);
}


static void test_state_export_import_roundtrip(void)
{
    Char exported[PS_HISTORY_DEPTH][PS_TITLE_MAX + 1];
    Char popped[PS_TITLE_MAX + 1];

    PSNavReset();
    assert(PSNavStateGet(&exported[0][0], PS_HISTORY_DEPTH) == 0);
    assert(!PSNavStateGet(NULL, PS_HISTORY_DEPTH));
    assert(!PSNavStateGet(&exported[0][0], 0));

    PSNavPush("First");
    PSNavPush("  Second   Note  ");
    assert(PSNavStateGet(&exported[0][0], PS_HISTORY_DEPTH) == 2);
    assert(StrCompare(exported[0], "first") == 0);
    assert(StrCompare(exported[1], "second note") == 0);

    PSNavReset();
    assert(PSNavStateSet(&exported[0][0], 2));
    assert(PSNavPop(popped, sizeof(popped)));
    assert(StrCompare(popped, "second note") == 0);
    assert(PSNavPop(popped, sizeof(popped)));
    assert(StrCompare(popped, "first") == 0);
    assert(!PSNavPop(popped, sizeof(popped)));
}

static void test_state_export_respects_capacity_and_depth(void)
{
    Char exported[PS_HISTORY_DEPTH][PS_TITLE_MAX + 1];
    Char key[PS_TITLE_MAX + 1];
    UInt16 index;
    UInt16 count;

    PSNavReset();
    for (index = 0; index <= PS_HISTORY_DEPTH + 1; index++) {
        StrCopy(key, "t");
        key[1] = (Char)('0' + (index / 10));
        key[2] = (Char)('0' + (index % 10));
        key[3] = '\0';
        PSNavPush(key);
    }
    count = PSNavStateGet(&exported[0][0], PS_HISTORY_DEPTH);
    assert(count == PS_HISTORY_DEPTH);
    assert(StrCompare(exported[0], "t02") == 0);
    assert(StrCompare(exported[count - 1], "t17") == 0);
    assert(PSNavStateGet(&exported[0][0], 3) == 3);
    assert(StrCompare(exported[0], "t02") == 0);
    assert(StrCompare(exported[2], "t04") == 0);
}

static void test_state_set_validates_and_preserves_history_on_failure(void)
{
    Char bad[PS_HISTORY_DEPTH][PS_TITLE_MAX + 1];
    Char popped[PS_TITLE_MAX + 1];

    PSNavReset();
    PSNavPush("keep");
    assert(!PSNavStateSet(NULL, 1));
    assert(!PSNavStateSet(&bad[0][0], PS_HISTORY_DEPTH + 1));

    memset(bad, 0, sizeof(bad));
    assert(!PSNavStateSet(&bad[0][0], 1));

    StrCopy(bad[0], "Upper");
    assert(!PSNavStateSet(&bad[0][0], 1));

    StrCopy(bad[0], "over");
    memset(bad[0], 'a', PS_TITLE_MAX + 1);
    assert(!PSNavStateSet(&bad[0][0], 1));

    assert(PSNavPop(popped, sizeof(popped)));
    assert(StrCompare(popped, "keep") == 0);
    assert(!PSNavPop(popped, sizeof(popped)));

    PSNavReset();
    PSNavPush("keep");
    assert(PSNavStateSet(NULL, 0));
    assert(!PSNavPop(popped, sizeof(popped)));
}

static void test_state_peek_is_newest_first_and_non_mutating(void)
{
    Char peeked[PS_TITLE_MAX + 1];
    Char popped[PS_TITLE_MAX + 1];

    PSNavReset();
    assert(!PSNavStatePeek(0, peeked, sizeof(peeked)));
    PSNavPush("First");
    PSNavPush(" Second  Note ");
    assert(PSNavStatePeek(0, peeked, sizeof(peeked)));
    assert(StrCompare(peeked, "second note") == 0);
    assert(PSNavStatePeek(1, peeked, sizeof(peeked)));
    assert(StrCompare(peeked, "first") == 0);
    assert(!PSNavStatePeek(2, peeked, sizeof(peeked)));
    assert(!PSNavStatePeek(0, NULL, sizeof(peeked)));
    assert(!PSNavStatePeek(0, peeked, 0));
    assert(PSNavStatePeek(0, popped, 4));
    assert(StrCompare(popped, "sec") == 0);
    assert(PSNavStatePeek(0, peeked, sizeof(peeked)));
    assert(StrCompare(peeked, "second note") == 0);
    assert(PSNavPop(popped, sizeof(popped)));
    assert(StrCompare(popped, "second note") == 0);
    assert(PSNavPop(popped, sizeof(popped)));
    assert(StrCompare(popped, "first") == 0);
    assert(!PSNavPop(popped, sizeof(popped)));
}

static void test_can_go_back_checks_each_entry_without_mutating(void)
{
    Char peeked[PS_TITLE_MAX + 1];

    sResolvableTitle = NULL;
    PSNavReset();
    assert(!PSNavCanGoBack());

    PSNavPush("gone");
    sResolvableTitle = "other";
    assert(!PSNavCanGoBack());
    assert(PSNavStatePeek(0, peeked, sizeof(peeked)));
    assert(StrCompare(peeked, "gone") == 0);
    assert(PSNavPop(peeked, sizeof(peeked)));
    assert(StrCompare(peeked, "gone") == 0);

    PSNavReset();
    PSNavPush("first");
    PSNavPush("missing");
    sResolvableTitle = "first";
    assert(PSNavCanGoBack());
    assert(PSNavStatePeek(0, peeked, sizeof(peeked)));
    assert(StrCompare(peeked, "missing") == 0);
    assert(PSNavStatePeek(1, peeked, sizeof(peeked)));
    assert(StrCompare(peeked, "first") == 0);
    assert(PSNavPop(peeked, sizeof(peeked)));
    assert(StrCompare(peeked, "missing") == 0);
    assert(PSNavPop(peeked, sizeof(peeked)));
    assert(StrCompare(peeked, "first") == 0);
    sResolvableTitle = NULL;
}

int main(void)
{
    test_history();
    test_history_canonicalizes();
    test_state_export_import_roundtrip();
    test_state_export_respects_capacity_and_depth();
    test_state_set_validates_and_preserves_history_on_failure();
    test_state_peek_is_newest_first_and_non_mutating();
    test_can_go_back_checks_each_entry_without_mutating();
    puts("navstate tests passed");
    return 0;
}
