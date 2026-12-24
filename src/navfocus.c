#include <PalmOS.h>
#include "navfocus.h"

/* Selector traps for the palmOne / ACCESS 5-way navigation APIs. */
#define PS_NAV_TRAP_FRM_VECTOR 0xA46F
#define PS_NAV_SEL_FRM_OBJECT_TAKE_FOCUS 0xA
#define PS_NAV_TRAP_HS_VECTOR 0xA349
#define PS_NAV_SEL_HS_OBJECT_TAKE_FOCUS 0xB7

#define PS_NAV_FTR_HS_CREATOR 'hsEx'
#define PS_NAV_FTR_HS_NAVIGATION 14
#define PS_NAV_FTR_SYS_FIVE_WAY_VERSION 32
#define PS_NAV_FTR_OLD_CREATOR 'fway'
#define PS_NAV_FTR_OLD_VERSION 0

#define PS_NAV_API_NONE 0
#define PS_NAV_API_HS 1
#define PS_NAV_API_FRM 2
#define PS_NAV_API_EVENT 3

#if defined(__GNUC__) && (__GNUC__ > 2 || (__GNUC__ == 2 && __GNUC_MINOR__ >= 95))
#define PS_NAV_STR_(x) #x
#define PS_NAV_STR(x) PS_NAV_STR_(x)
#define PS_NAV_TRAP(selector, vector) \
    __attribute__ ((__callseq__ ( \
        "move.w #" PS_NAV_STR(selector) ",-(%%sp); " \
        "trap #" PS_NAV_STR(_SYSTEM_TABLE) "; dc.w " \
        PS_NAV_STR(vector))))
#else
#define PS_NAV_TRAP(selector, vector)
#endif

extern void PSNavHsObjectTakeFocusRaw(const FormType *formP, UInt16 objectID)
    PS_NAV_TRAP(PS_NAV_SEL_HS_OBJECT_TAKE_FOCUS, PS_NAV_TRAP_HS_VECTOR);

extern void PSNavFrmObjectTakeFocusRaw(const FormType *formP, UInt16 objectID)
    PS_NAV_TRAP(PS_NAV_SEL_FRM_OBJECT_TAKE_FOCUS, PS_NAV_TRAP_FRM_VECTOR);

static UInt16 PSNavDetectApi(void)
{
    UInt32 version;

    if (FtrGet(PS_NAV_FTR_HS_CREATOR, PS_NAV_FTR_HS_NAVIGATION, &version) == errNone) {
        if (version >= 2) {
            return PS_NAV_API_FRM;
        }
        if (version == 1) {
            return PS_NAV_API_HS;
        }
    }
    if (FtrGet(sysFtrCreator, PS_NAV_FTR_SYS_FIVE_WAY_VERSION, &version) == errNone) {
        return PS_NAV_API_FRM;
    }
    if (FtrGet(PS_NAV_FTR_OLD_CREATOR, PS_NAV_FTR_OLD_VERSION, &version) == errNone) {
        return PS_NAV_API_EVENT;
    }
    return PS_NAV_API_NONE;
}

static void PSNavSendFocusTakeEvent(FormType *formP, UInt16 objectID)
{
    EventType event;
    UInt16 index;

    index = FrmGetObjectIndex(formP, objectID);
    if (index != noFocus && FrmGetFocus(formP) == index) {
        FrmSetFocus(formP, noFocus);
    }
    MemSet(&event, sizeof(EventType), 0);
    event.eType = frmObjectFocusTakeEvent;
    event.data.frmObjectFocusTake.formID = FrmGetFormId(formP);
    event.data.frmObjectFocusTake.objectID = objectID;
    event.data.frmObjectFocusTake.dispatchHint = 0;
    FrmDispatchEvent(&event);
}

Boolean PSNavFocusSupported(void)
{
    return (Boolean)(PSNavDetectApi() != PS_NAV_API_NONE);
}

Boolean PSNavFocusObject(FormType *formP, UInt16 objectID)
{
    UInt16 api;

    if (formP == NULL || objectID == 0) {
        return false;
    }
    api = PSNavDetectApi();
    if (api == PS_NAV_API_HS) {
        PSNavHsObjectTakeFocusRaw(formP, objectID);
        return true;
    }
    if (api == PS_NAV_API_FRM) {
        PSNavFrmObjectTakeFocusRaw(formP, objectID);
        return true;
    }
    if (api == PS_NAV_API_EVENT) {
        PSNavSendFocusTakeEvent(formP, objectID);
        return true;
    }
    return false;
}
