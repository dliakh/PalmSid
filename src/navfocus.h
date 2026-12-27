#ifndef PS_NAV_FOCUS_H
#define PS_NAV_FOCUS_H

#include "app.h"

/* SDK 3.5 headers predate the navigation focus event constants. */
#ifndef frmObjectFocusTakeEvent
#define frmObjectFocusTakeEvent 0x4002
#endif
#ifndef frmObjectFocusLostEvent
#define frmObjectFocusLostEvent 0x4003
#endif

typedef struct PSNavFocusEventTag {
    UInt16 formID;
    UInt16 objectID;
    UInt32 dispatchHint;
} PSNavFocusEventType;

#define PSNavFocusEvent(eventP) \
    ((PSNavFocusEventType *)&(eventP)->data)

Boolean PSNavFocusSupported(void);
Boolean PSNavFocusObject(FormType *formP, UInt16 objectID);
Boolean PSNavReleaseFocus(FormType *formP, UInt16 objectID);

#endif
