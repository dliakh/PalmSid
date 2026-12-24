#include <assert.h>
#include <stdio.h>

#include "app.h"
#include "engine.h"
#include "linkcursor.h"

int main(void)
{
    PSLinkSpan spans[3] = {{4, 13}, {18, 25}, {30, 37}};
    PSLinkCursor cursor;

    PSLinkCursorReset(&cursor);
    assert(!cursor.active && cursor.count == 0 && cursor.index == 0);

    assert(PSLinkCursorNearest(spans, 3, 0) == 0);
    assert(PSLinkCursorNearest(spans, 3, 4) == 0);
    assert(PSLinkCursorNearest(spans, 3, 12) == 0);
    assert(PSLinkCursorNearest(spans, 3, 13) == 1);
    assert(PSLinkCursorNearest(spans, 3, 15) == 1);
    assert(PSLinkCursorNearest(spans, 3, 20) == 1);
    assert(PSLinkCursorNearest(spans, 3, 25) == 2);
    assert(PSLinkCursorNearest(spans, 3, 999) == 2);
    assert(PSLinkCursorNearest(spans, 0, 0) == 0);

    assert(PSLinkCursorActivate(&cursor, spans, 3, 20));
    assert(cursor.active && cursor.count == 3 && cursor.index == 1);
    assert(!PSLinkCursorStep(&cursor, 0) && cursor.index == 1);
    assert(PSLinkCursorStep(&cursor, 1) && cursor.index == 2);
    assert(!PSLinkCursorStep(&cursor, 1) && cursor.index == 2); /* non-wrapping right */
    assert(PSLinkCursorStep(&cursor, -1) && cursor.index == 1);
    assert(PSLinkCursorStep(&cursor, -1) && cursor.index == 0);
    assert(!PSLinkCursorStep(&cursor, -1) && cursor.index == 0); /* non-wrapping left */
    assert(!PSLinkCursorActivate(&cursor, spans, 0, 0));
    assert(!cursor.active);

    puts("link cursor tests passed");
    return 0;
}
