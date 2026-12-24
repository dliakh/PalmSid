#ifndef PS_LINKCURSOR_H
#define PS_LINKCURSOR_H

#include "app.h"
#include "engine.h"

typedef struct PSLinkCursorTag {
    UInt16 index;
    UInt16 count;
    Boolean active;
} PSLinkCursor;

void PSLinkCursorReset(PSLinkCursor *cursorP);
UInt16 PSLinkCursorNearest(const PSLinkSpan *spansP, UInt16 count, UInt16 position);
Boolean PSLinkCursorActivate(PSLinkCursor *cursorP, const PSLinkSpan *spansP,
    UInt16 count, UInt16 position);
Boolean PSLinkCursorStep(PSLinkCursor *cursorP, Int16 delta);

#endif
