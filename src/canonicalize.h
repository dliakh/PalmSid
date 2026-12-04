#ifndef PS_CANONICALIZE_H
#define PS_CANONICALIZE_H

#include "app.h"

/* Canonical title: collapse whitespace, lowercase */
Err PSEngCanonicalize(const Char *source, Char *target, UInt16 targetCap);

/* Title validation */
Err PSEngValidateTitle(const Char *title);

/* Title equality comparison (canonical) */
Boolean PSEngTitlesEqual(const Char *a, const Char *b);
Boolean PSEngIsSpace(UInt8 c);

/* Link-related */
Err PSEngLinkAtPosition(const Char *body, UInt16 position, Char *targetBuf, UInt16 targetCap);
UInt16 PSEngCollectLinks(const Char *body, Char links[][PS_TITLE_MAX + 1], UInt16 maxLinks);
Err PSEngResolveLink(const Char *target, UInt16 *indexP);

void PSNavReset(void);
void PSNavPush(const Char *title);
Boolean PSNavPop(Char *titleBuf, UInt16 titleCap);
UInt16 PSNavDepth(void);

#endif