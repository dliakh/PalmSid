#include <PalmOS.h>
#include "notecursor.h"

static UInt16 PSNoteCursorClamp(UInt16 offset, UInt16 textLength)
{
    return (UInt16)(offset > textLength ? textLength : offset);
}

void PSNoteCursorSnapshotReset(PSNoteCursorSnapshot *snapP)
{
    if (snapP == NULL) {
        return;
    }
    snapP->noteIndex = 0;
    snapP->start = 0;
    snapP->end = 0;
    snapP->insPt = 0;
    snapP->hasSelection = false;
    snapP->valid = false;
}

void PSNoteCursorSnapshotCapture(PSNoteCursorSnapshot *snapP,
    UInt16 noteIndex, UInt16 start, UInt16 end, UInt16 insPt,
    UInt16 textLength)
{
    UInt16 swap;

    if (snapP == NULL) {
        return;
    }
    start = PSNoteCursorClamp(start, textLength);
    end = PSNoteCursorClamp(end, textLength);
    insPt = PSNoteCursorClamp(insPt, textLength);
    if (start > end) {
        swap = start;
        start = end;
        end = swap;
    }
    snapP->noteIndex = noteIndex;
    snapP->start = start;
    snapP->end = end;
    snapP->insPt = insPt;
    snapP->hasSelection = (Boolean)(start < end);
    snapP->valid = true;
}

Boolean PSNoteCursorSnapshotRestore(const PSNoteCursorSnapshot *snapP,
    UInt16 noteIndex, UInt16 textLength, UInt16 *startP, UInt16 *endP,
    UInt16 *insPtP)
{
    UInt16 start;
    UInt16 end;
    UInt16 insPt;

    if (snapP == NULL || startP == NULL || endP == NULL || insPtP == NULL) {
        return false;
    }
    if (!snapP->valid || snapP->noteIndex != noteIndex) {
        return false;
    }
    start = PSNoteCursorClamp(snapP->start, textLength);
    end = PSNoteCursorClamp(snapP->end, textLength);
    if (start < end) {
        insPt = end;
    } else {
        insPt = PSNoteCursorClamp(snapP->insPt, textLength);
        start = insPt;
        end = insPt;
    }
    *startP = start;
    *endP = end;
    *insPtP = insPt;
    return true;
}
