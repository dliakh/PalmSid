#include <assert.h>
#include <stdio.h>
#include "notecursor.h"

int main(void)
{
    PSNoteCursorSnapshot snap;
    UInt16 start, end, insPt;

    PSNoteCursorSnapshotReset(&snap);
    assert(!snap.valid && !snap.hasSelection);
    PSNoteCursorSnapshotReset(NULL);

    PSNoteCursorSnapshotCapture(&snap, 7, 20, 10, 50, 40);
    assert(snap.valid && snap.noteIndex == 7);
    assert(snap.start == 10 && snap.end == 20 && snap.insPt == 40);
    assert(snap.hasSelection);

    insPt = 99; start = 99; end = 99;
    assert(PSNoteCursorSnapshotRestore(&snap, 8, 40, &start, &end, &insPt) == false);
    assert(start == 99 && end == 99 && insPt == 99);
    assert(PSNoteCursorSnapshotRestore(&snap, 7, 40, &start, &end, &insPt) == true);
    assert(start == 10 && end == 20 && insPt == 20);

    /* Shrunk text clamps selection and collapses to insertion point. */
    insPt = 99; start = 99; end = 99;
    assert(PSNoteCursorSnapshotRestore(&snap, 7, 15, &start, &end, &insPt) == true);
    assert(start == 10 && end == 15);
    assert(PSNoteCursorSnapshotRestore(&snap, 7, 5, &start, &end, &insPt) == true);
    assert(start == 5 && end == 5);

    PSNoteCursorSnapshotCapture(&snap, 7, 3, 3, 3, 10);
    assert(snap.valid && !snap.hasSelection && snap.insPt == 3);
    assert(PSNoteCursorSnapshotRestore(&snap, 7, 2, &start, &end, &insPt) == true);
    assert(start == 2 && end == 2 && insPt == 2);
    assert(!PSNoteCursorSnapshotRestore(&snap, 7, 10, NULL, &end, &insPt));
    PSNoteCursorSnapshotReset(&snap);
    assert(!PSNoteCursorSnapshotRestore(&snap, 7, 10, &start, &end, &insPt));

    puts("note cursor snapshot tests passed");
    return 0;
}
