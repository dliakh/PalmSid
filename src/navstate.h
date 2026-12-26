#ifndef PS_NAVSTATE_H
#define PS_NAVSTATE_H

#include "app.h"

void PSNavReset(void);
void PSNavPush(const Char *title);
Boolean PSNavPop(Char *titleBuf, UInt16 titleCap);
UInt16 PSNavStateGet(Char *buf, UInt16 maxEntries);
Boolean PSNavStateSet(const Char *buf, UInt16 count);

#endif
