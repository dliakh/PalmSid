#ifndef PS_FIND_H
#define PS_FIND_H

#include "app.h"

UInt16 PSFindParseWords(const Char *sourceP,
    Char words[][maxFindStrLen + 1], UInt16 maxWords);
Boolean PSFindRecordMatches(const void *recordP, UInt32 recordSize,
    Char words[][maxFindStrLen + 1], UInt16 wordCount,
    UInt16 *posP, UInt16 *fieldP, UInt16 *lenP);
Boolean PSFindShouldYield(UInt16 recordNum, Boolean eventAvail);

#endif
