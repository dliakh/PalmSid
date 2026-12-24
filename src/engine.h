#ifndef PS_ENGINE_H
#define PS_ENGINE_H

#include "app.h"

typedef struct PSLinkSpanTag {
    UInt16 start;  /* offset of first '[' */
    UInt16 end;    /* offset one past second ']' */
} PSLinkSpan;

Err PSEngCanonicalize(const Char *source, Char *target, UInt16 targetCap);
Err PSEngValidateTitle(const Char *title);
Boolean PSEngIsSpace(UInt8 c);
Err PSEngLinkAtPosition(const Char *body, UInt16 position, Char *targetBuf, UInt16 targetCap);
Err PSEngLinkSpanTarget(const Char *body, const PSLinkSpan *spanP,
    Char *targetBuf, UInt16 targetCap);
UInt16 PSEngCollectLinks(const Char *body, Char links[][PS_TITLE_MAX + 1], UInt16 maxLinks);
UInt16 PSEngCollectLinkSpans(const Char *body, PSLinkSpan *spansP, UInt16 maxSpans);
Err PSEngResolveLink(const Char *target, UInt16 *indexP);

#endif
