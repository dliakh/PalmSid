#include <PalmOS.h>
#include "app.h"
#include "engine.h"
#include "linkcursor.h"

void PSLinkCursorReset(PSLinkCursor *cursorP)
{
    if (cursorP == NULL) {
        return;
    }
    cursorP->index = 0;
    cursorP->count = 0;
    cursorP->active = false;
}

UInt16 PSLinkCursorNearest(const PSLinkSpan *spansP, UInt16 count, UInt16 position)
{
    UInt16 index;

    if (count == 0 || spansP == NULL) {
        return 0;
    }
    for (index = 0; index < count; index++) {
        if (position < spansP[index].end) {
            return index;
        }
    }
    return count - 1;
}

Boolean PSLinkCursorActivate(PSLinkCursor *cursorP, const PSLinkSpan *spansP,
    UInt16 count, UInt16 position)
{
    if (cursorP == NULL) {
        return false;
    }
    PSLinkCursorReset(cursorP);
    if (count == 0 || spansP == NULL) {
        return false;
    }
    cursorP->count = count;
    cursorP->index = PSLinkCursorNearest(spansP, count, position);
    cursorP->active = true;
    return true;
}

Boolean PSLinkCursorStep(PSLinkCursor *cursorP, Int16 delta)
{
    Int32 next;

    if (cursorP == NULL || !cursorP->active || delta == 0) {
        return false;
    }
    next = (Int32)cursorP->index + (Int32)delta;
    if (next < 0 || next >= (Int32)cursorP->count) {
        return false;
    }
    cursorP->index = (UInt16)next;
    return true;
}
