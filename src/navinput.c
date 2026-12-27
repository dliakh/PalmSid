#include <PalmOS.h>
#include "navinput.h"

#define PS_NAV_CHR_ROCKER_UP 0x0132
#define PS_NAV_CHR_ROCKER_DOWN 0x0133
#define PS_NAV_CHR_ROCKER_LEFT 0x0134
#define PS_NAV_CHR_ROCKER_RIGHT 0x0135
#define PS_NAV_CHR_ROCKER_CENTER 0x0136
#define PS_NAV_CHR_PAGE_UP 0x000B
#define PS_NAV_CHR_PAGE_DOWN 0x000C
#define PS_NAV_CHR_CHANGE 0x0503

#define PS_NAV_MOD_COMMAND 0x0008
#define PS_NAV_MOD_AUTOREPEAT 0x0040

#define PS_NAV_BIT_UP 0x0001
#define PS_NAV_BIT_DOWN 0x0002
#define PS_NAV_BIT_LEFT 0x0004
#define PS_NAV_BIT_RIGHT 0x0008
#define PS_NAV_BIT_SELECT 0x0010
#define PS_NAV_CHANGE_UP 0x0100
#define PS_NAV_CHANGE_DOWN 0x0200
#define PS_NAV_CHANGE_LEFT 0x0400
#define PS_NAV_CHANGE_RIGHT 0x0800
#define PS_NAV_CHANGE_SELECT 0x1000
#define PS_NAV_STATE_MASK 0x1F1F

static PSNavKey PSNavDecodeRocker(UInt16 chr, UInt16 modifiers)
{
    if ((modifiers & PS_NAV_MOD_COMMAND) == 0) {
        return PS_NAV_KEY_NONE;
    }
    switch (chr) {
    case PS_NAV_CHR_ROCKER_UP:
        return PS_NAV_KEY_UP;
    case PS_NAV_CHR_ROCKER_DOWN:
        return PS_NAV_KEY_DOWN;
    case PS_NAV_CHR_ROCKER_LEFT:
        return PS_NAV_KEY_LEFT;
    case PS_NAV_CHR_ROCKER_RIGHT:
        return PS_NAV_KEY_RIGHT;
    case PS_NAV_CHR_ROCKER_CENTER:
        if ((modifiers & PS_NAV_MOD_AUTOREPEAT) != 0) {
            return PS_NAV_KEY_NONE;
        }
        return PS_NAV_KEY_CENTER;
    default:
        return PS_NAV_KEY_NONE;
    }
}

static PSNavKey PSNavDecodeChange(UInt16 keyCode, UInt16 modifiers)
{
    UInt16 state;
    Boolean repeat;

    state = (UInt16)(keyCode & PS_NAV_STATE_MASK);
    repeat = (Boolean)((modifiers & PS_NAV_MOD_AUTOREPEAT) != 0);
    if (repeat) {
        switch (state) {
        case PS_NAV_BIT_UP:
            return PS_NAV_KEY_UP;
        case PS_NAV_BIT_DOWN:
            return PS_NAV_KEY_DOWN;
        case PS_NAV_BIT_LEFT:
            return PS_NAV_KEY_LEFT;
        case PS_NAV_BIT_RIGHT:
            return PS_NAV_KEY_RIGHT;
        default:
            return PS_NAV_KEY_NONE;
        }
    }
    switch (state) {
    case PS_NAV_BIT_UP | PS_NAV_CHANGE_UP:
        return PS_NAV_KEY_UP;
    case PS_NAV_BIT_DOWN | PS_NAV_CHANGE_DOWN:
        return PS_NAV_KEY_DOWN;
    case PS_NAV_BIT_LEFT | PS_NAV_CHANGE_LEFT:
        return PS_NAV_KEY_LEFT;
    case PS_NAV_BIT_RIGHT | PS_NAV_CHANGE_RIGHT:
        return PS_NAV_KEY_RIGHT;
    case PS_NAV_CHANGE_SELECT:
        return PS_NAV_KEY_CENTER;
    default:
        return PS_NAV_KEY_NONE;
    }
}

static Boolean PSNavIsRocker(UInt16 chr)
{
    return (Boolean)(chr >= PS_NAV_CHR_ROCKER_UP &&
        chr <= PS_NAV_CHR_ROCKER_CENTER);
}

Boolean PSNavIsRepeat(UInt16 modifiers)
{
    return (Boolean)((modifiers & PS_NAV_MOD_AUTOREPEAT) != 0);
}

Boolean PSNavIsNavEvent(UInt16 chr, UInt16 keyCode, UInt16 modifiers)
{
    if (chr == PS_NAV_CHR_CHANGE) {
        return true;
    }
    if ((chr == PS_NAV_CHR_PAGE_UP || chr == PS_NAV_CHR_PAGE_DOWN) &&
        (UInt16)(keyCode & PS_NAV_STATE_MASK) != 0) {
        return true;
    }
    if (PSNavIsRocker(chr) &&
        (modifiers & PS_NAV_MOD_COMMAND) != 0) {
        return true;
    }
    return false;
}

PSNavKey PSNavDecodeKey(UInt16 chr, UInt16 keyCode, UInt16 modifiers)
{
    if (chr == PS_NAV_CHR_CHANGE) {
        return PSNavDecodeChange(keyCode, modifiers);
    }
    if ((chr == PS_NAV_CHR_PAGE_UP || chr == PS_NAV_CHR_PAGE_DOWN) &&
        (UInt16)(keyCode & PS_NAV_STATE_MASK) != 0) {
        return PSNavDecodeChange(keyCode, modifiers);
    }
    return PSNavDecodeRocker(chr, modifiers);
}
