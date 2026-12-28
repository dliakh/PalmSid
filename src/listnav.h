#ifndef PS_LISTNAV_H
#define PS_LISTNAV_H

#include "app.h"

Int16 PSListNavStepSelection(Int16 selection, Int16 delta, Int16 count);
Int16 PSListNavPageTop(Int16 top, Int16 count, Int16 visible,
    Boolean downward);
Int16 PSListNavEntrySelection(Int16 top, Int16 visible, Int16 count,
    Int16 selection);
Int16 PSListNavTopForSelection(Int16 top, Int16 visible, Int16 count,
    Int16 selection);

#endif
