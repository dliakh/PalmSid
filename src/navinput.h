#ifndef PS_NAV_INPUT_H
#define PS_NAV_INPUT_H

#include "app.h"

typedef enum {
    PS_NAV_KEY_NONE = 0,
    PS_NAV_KEY_UP,
    PS_NAV_KEY_DOWN,
    PS_NAV_KEY_LEFT,
    PS_NAV_KEY_RIGHT,
    PS_NAV_KEY_CENTER
} PSNavKey;

PSNavKey PSNavDecodeKey(UInt16 chr, UInt16 keyCode, UInt16 modifiers);
Boolean PSNavIsNavEvent(UInt16 chr, UInt16 keyCode, UInt16 modifiers);
Boolean PSNavIsRepeat(UInt16 modifiers);

#endif
