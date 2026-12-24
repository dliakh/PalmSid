#include <PalmOS.h>
#include "navfocus.h"

/* Selector trap for the palmOne / ACCESS 5-way navigation API (SDK 5r4). */
#define PS_NAV_TRAP_SELECTOR_NUM 0xA46F
#define PS_NAV_SEL_OBJECT_TAKE_FOCUS 0xA
#define PS_NAV_FTR_CREATOR 'fway'
#define PS_NAV_FTR_ID 0
#define PS_NAV_FTR_FIVE_WAY_VERSION 32

#if defined(__GNUC__) && (__GNUC__ > 2 || (__GNUC__ == 2 && __GNUC_MINOR__ >= 95))
#define PS_NAV_STR_(x) #x
#define PS_NAV_STR(x) PS_NAV_STR_(x)
#define PS_NAV_TRAP(selector) \
    __attribute__ ((__callseq__ ( \
        "move.w #" PS_NAV_STR(selector) ",-(%%sp); " \
        "trap #" PS_NAV_STR(_SYSTEM_TABLE) "; dc.w " \
        PS_NAV_STR(PS_NAV_TRAP_SELECTOR_NUM))))
#else
#define PS_NAV_TRAP(selector)
#endif

extern void PSNavObjectTakeFocusRaw(const FormType *formP, UInt16 objectID)
    PS_NAV_TRAP(PS_NAV_SEL_OBJECT_TAKE_FOCUS);

Boolean PSNavFocusSupported(void)
{
    UInt32 version;

    if (FtrGet(PS_NAV_FTR_CREATOR, PS_NAV_FTR_ID, &version) == errNone) {
        return true;
    }
    if (FtrGet(sysFtrCreator, PS_NAV_FTR_FIVE_WAY_VERSION, &version) == errNone) {
        return true;
    }
    return false;
}

Boolean PSNavFocusObject(FormType *formP, UInt16 objectID)
{
    if (formP == NULL || objectID == 0 || !PSNavFocusSupported()) {
        return false;
    }
    PSNavObjectTakeFocusRaw(formP, objectID);
    return true;
}
