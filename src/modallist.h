#ifndef PS_MODALLIST_H
#define PS_MODALLIST_H

#include "app.h"

void PSModalListDialogSetup(FormType *formP);
/* Resets shared modal-list navigation state (browse mode, tracked top, and
   list focus). Does not clear the list widget's own selection or top item;
   callers must refresh/redraw the list widget after reset. */
void PSModalListDialogReset(FormType *formP);
Boolean PSModalListDialogHandleEvent(EventType *eventP);

#endif
