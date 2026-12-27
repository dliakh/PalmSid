#ifndef PS_NOTE_CURSOR_H
#define PS_NOTE_CURSOR_H

#include "app.h"

typedef struct PSNoteCursorSnapshotTag {
    UInt16 noteIndex;
    UInt16 start;
    UInt16 end;
    UInt16 insPt;
    Boolean hasSelection;
    Boolean valid;
} PSNoteCursorSnapshot;

void PSNoteCursorSnapshotReset(PSNoteCursorSnapshot *snapP);
void PSNoteCursorSnapshotCapture(PSNoteCursorSnapshot *snapP,
    UInt16 noteIndex, UInt16 start, UInt16 end, UInt16 insPt,
    UInt16 textLength);
Boolean PSNoteCursorSnapshotRestore(const PSNoteCursorSnapshot *snapP,
    UInt16 noteIndex, UInt16 textLength, UInt16 *startP, UInt16 *endP,
    UInt16 *insPtP);

#endif
