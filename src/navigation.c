#include <PalmOS.h>
#include "navigation.h"

Err PSNavFollowLink(const PSNavLinkOps *ops, const Char *target,
    const Char *currentTitle, Boolean *navigatedP)
{
    UInt16 index;
    Err err;

    if (navigatedP != NULL) {
        *navigatedP = false;
    }
    if (ops == NULL || ops->resolve == NULL || ops->create == NULL
        || ops->load == NULL || ops->push == NULL || target == NULL) {
        return PS_ERR_DATABASE;
    }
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
    ops->push(currentTitle);
    if (navigatedP != NULL) {
        *navigatedP = true;
    }
    return errNone;
}
