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

Err PSDBFindByTitle(const Char *title, UInt16 *indexP)
{
    (void)title;
    (void)indexP;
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

int main(void)
{
    test_history();
    test_history_canonicalizes();
    puts("navstate tests passed");
    return 0;
}
