#ifndef PS_ENGINE_H
#define PS_ENGINE_H

#include "app.h"

Err PSEngCanonicalize(const Char *source, Char *target, UInt16 targetCap);
Err PSEngValidateTitle(const Char *title);
Boolean PSEngTitlesEqual(const Char *a, const Char *b);
Boolean PSEngIsSpace(UInt8 c);
Err PSEngLinkAtPosition(const Char *body, UInt16 position, Char *targetBuf, UInt16 targetCap);
UInt16 PSEngCollectLinks(const Char *body, Char links[][PS_TITLE_MAX + 1], UInt16 maxLinks);
Err PSEngResolveLink(const Char *target, UInt16 *indexP);
void PSNavReset(void);
void PSNavPush(const Char *title);
Boolean PSNavPop(Char *titleBuf, UInt16 titleCap);
UInt16 PSNavDepth(void);

#endif
