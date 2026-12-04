#ifndef PS_NAVIGATION_H
#define PS_NAVIGATION_H

#include "app.h"

typedef Err (*PSNavResolveFn)(const Char *target, UInt16 *indexP);
typedef Boolean (*PSNavConfirmFn)(const Char *target);
typedef Err (*PSNavCreateFn)(const Char *target, UInt16 *indexP);
typedef Err (*PSNavLoadFn)(UInt16 index);
typedef void (*PSNavPushFn)(const Char *title);

typedef struct PSNavLinkOpsTag {
    PSNavResolveFn resolve;
    PSNavConfirmFn confirmCreate;
    PSNavCreateFn create;
    PSNavLoadFn load;
    PSNavPushFn push;
} PSNavLinkOps;

Err PSNavFollowLink(const PSNavLinkOps *ops, const Char *target,
    const Char *currentTitle, Boolean *navigatedP);

#endif
