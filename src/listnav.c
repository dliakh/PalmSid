#include <PalmOS.h>
#include "listnav.h"

static Int16 PSListNavClamp(Int32 value, Int16 low, Int16 high)
{
    if (value < (Int32)low) {
        return low;
    }
    if (value > (Int32)high) {
        return high;
    }
    return (Int16)value;
}

static Int16 PSListNavVisible(Int16 visible)
{
    return (Int16)(visible <= 0 ? 1 : visible);
}

static Int16 PSListNavMaxTop(Int16 count, Int16 visible)
{
    Int32 maxTop;

    maxTop = (Int32)count - (Int32)visible;
    if (maxTop < 0) {
        maxTop = 0;
    }
    return (Int16)maxTop;
}

Int16 PSListNavStepSelection(Int16 selection, Int16 delta, Int16 count)
{
    Int32 next;

    if (count <= 0) {
        return -1;
    }
    next = (Int32)selection + (Int32)delta;
    return PSListNavClamp(next, 0, (Int16)(count - 1));
}

Int16 PSListNavPageTop(Int16 top, Int16 count, Int16 visible,
    Boolean downward)
{
    Int32 next;

    if (count <= 0) {
        return 0;
    }
    visible = PSListNavVisible(visible);
    if (downward) {
        next = (Int32)top + visible;
    } else {
        next = (Int32)top - visible;
    }
    return PSListNavClamp(next, 0, PSListNavMaxTop(count, visible));
}

Int16 PSListNavEntrySelection(Int16 top, Int16 visible, Int16 count,
    Int16 selection)
{
    if (count <= 0) {
        return -1;
    }
    visible = PSListNavVisible(visible);
    top = PSListNavClamp(top, 0, PSListNavMaxTop(count, visible));
    if (selection >= top && selection < (Int32)top + visible &&
        selection < count) {
        return selection;
    }
    return top;
}

Int16 PSListNavTopForSelection(Int16 top, Int16 visible, Int16 count,
    Int16 selection)
{
    if (count <= 0) {
        return 0;
    }
    visible = PSListNavVisible(visible);
    top = PSListNavClamp(top, 0, PSListNavMaxTop(count, visible));
    if (selection < top) {
        top = selection;
    } else if ((Int32)selection >= (Int32)top + (Int32)visible) {
        top = (Int16)((Int32)selection - (Int32)visible + 1);
    }
    return PSListNavClamp(top, 0, PSListNavMaxTop(count, visible));
}
