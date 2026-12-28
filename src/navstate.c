#include <PalmOS.h>
#include "app.h"
#include "engine.h"
#include "navstate.h"

static Char sHistory[PS_HISTORY_DEPTH][PS_TITLE_MAX + 1];
static UInt16 sHistoryCount = 0;

void PSNavReset(void)
{
    sHistoryCount = 0;
}

void PSNavPush(const Char *title)
{
    Char key[PS_TITLE_MAX + 1];

    if (PSEngCanonicalize(title, key, sizeof(key)) != errNone || key[0] == '\0') {
        return;
    }
    if (sHistoryCount == PS_HISTORY_DEPTH) {
        MemMove(sHistory[0], sHistory[1],
            (PS_HISTORY_DEPTH - 1) * (PS_TITLE_MAX + 1));
        sHistoryCount--;
    }
    StrCopy(sHistory[sHistoryCount], key);
    sHistoryCount++;
}

Boolean PSNavPop(Char *titleBuf, UInt16 titleCap)
{
    if (sHistoryCount == 0 || titleBuf == NULL || titleCap == 0) {
        return false;
    }
    sHistoryCount--;
    StrNCopy(titleBuf, sHistory[sHistoryCount], titleCap);
    titleBuf[titleCap - 1] = '\0';
    return true;
}

Boolean PSNavStatePeek(UInt16 fromNewest, Char *titleBuf, UInt16 titleCap)
{
    UInt16 index;

    if (titleBuf == NULL || titleCap == 0 || fromNewest >= sHistoryCount) {
        return false;
    }
    index = (UInt16)(sHistoryCount - 1 - fromNewest);
    StrNCopy(titleBuf, sHistory[index], titleCap);
    titleBuf[titleCap - 1] = '\0';
    return true;
}

Boolean PSNavCanGoBack(void)
{
    Char title[PS_TITLE_MAX + 1];
    UInt16 offset;
    UInt16 index;

    for (offset = 0; PSNavStatePeek(offset, title, sizeof(title)); offset++) {
        if (PSEngResolveLink(title, &index) == errNone) {
            return true;
        }
    }
    return false;
}

static Boolean PSNavStateTitleValid(const Char *title)
{
    Char key[PS_TITLE_MAX + 1];
    UInt16 index;

    if (title == NULL) {
        return false;
    }
    for (index = 0; index <= PS_TITLE_MAX && title[index] != '\0'; index++) {
    }
    if (index == 0 || index > PS_TITLE_MAX) {
        return false;
    }
    if (PSEngCanonicalize(title, key, sizeof(key)) != errNone) {
        return false;
    }
    return (Boolean)(StrCompare(title, key) == 0);
}

UInt16 PSNavStateGet(Char *buf, UInt16 maxEntries)
{
    UInt16 count;
    UInt16 index;

    if (buf == NULL || maxEntries == 0 || sHistoryCount == 0) {
        return 0;
    }
    if (maxEntries > PS_HISTORY_DEPTH) {
        maxEntries = PS_HISTORY_DEPTH;
    }
    count = sHistoryCount;
    if (count > maxEntries) {
        count = maxEntries;
    }
    for (index = 0; index < count; index++) {
        StrCopy(buf + (UInt32)index * (PS_TITLE_MAX + 1), sHistory[index]);
    }
    return count;
}

Boolean PSNavStateSet(const Char *buf, UInt16 count)
{
    UInt16 index;
    const Char *titleP;

    if (count > PS_HISTORY_DEPTH) {
        return false;
    }
    if (count == 0) {
        PSNavReset();
        return true;
    }
    if (buf == NULL) {
        return false;
    }
    for (index = 0; index < count; index++) {
        titleP = buf + (UInt32)index * (PS_TITLE_MAX + 1);
        if (!PSNavStateTitleValid(titleP)) {
            return false;
        }
    }
    PSNavReset();
    for (index = 0; index < count; index++) {
        StrCopy(sHistory[index], buf + (UInt32)index * (PS_TITLE_MAX + 1));
    }
    sHistoryCount = count;
    return true;
}
