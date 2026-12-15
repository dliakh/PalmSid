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
