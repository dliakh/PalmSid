#include <PalmOS.h>
#include "navigation.h"

Err PSNavFollowLink(const PSNavLinkOps *ops, const Char *target,
    const Char *currentTitle, Boolean *navigatedP)
{
    Char originTitle[PS_TITLE_MAX + 1];
    UInt16 index;
    UInt16 offset;
    Err err;

    if (navigatedP != NULL) {
        *navigatedP = false;
    }
    if (ops == NULL || ops->resolve == NULL || ops->create == NULL
        || ops->load == NULL || ops->push == NULL || target == NULL) {
        return PS_ERR_DATABASE;
    }
    for (offset = 0; offset < PS_TITLE_MAX && currentTitle[offset] != '\0';
        offset++) {
        originTitle[offset] = currentTitle[offset];
    }
    originTitle[offset] = '\0';
    err = ops->resolve(target, &index);
    if (err == PS_ERR_NOT_FOUND) {
        if (ops->confirmCreate != NULL && !ops->confirmCreate(target)) {
            return errNone;
        }
        err = ops->create(target, &index);
    }
    if (err != errNone) {
        return err;
    }
    err = ops->load(index);
    if (err != errNone) {
        return err;
    }
    ops->push(originTitle);
    if (navigatedP != NULL) {
        *navigatedP = true;
    }
    return errNone;
}
