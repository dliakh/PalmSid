#ifndef PS_NAVSTATE_H
#define PS_NAVSTATE_H

#include "app.h"

void PSNavReset(void);
void PSNavPush(const Char *title);
Boolean PSNavPop(Char *titleBuf, UInt16 titleCap);
/* Read-only newest-first history lookup: fromNewest 0 is the most recent
 * entry. Copies a truncated NUL-terminated title and returns false when
 * out of range, titleBuf is NULL, or titleCap is 0. Does not mutate history. */
Boolean PSNavStatePeek(UInt16 fromNewest, Char *titleBuf, UInt16 titleCap);
/* Read-only check whether any history entry resolves to an existing note
 * via PSEngResolveLink. Empty or all-stale history returns false. */
Boolean PSNavCanGoBack(void);
/* Fixed-stride (PS_TITLE_MAX + 1 bytes per entry) export/import of the
 * navigation history, oldest entry first. PSNavStateGet writes at most
 * min(history count, maxEntries, PS_HISTORY_DEPTH) entries into buf and
 * returns the number written; buf must hold at least maxEntries entries.
 * PSNavStateSet validates every entry before replacing the stack, returns
 * false and leaves history unchanged on invalid input; count 0 resets. */
UInt16 PSNavStateGet(Char *buf, UInt16 maxEntries);
Boolean PSNavStateSet(const Char *buf, UInt16 count);

#endif
