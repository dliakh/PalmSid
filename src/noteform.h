#ifndef PS_NOTEFORM_H
#define PS_NOTEFORM_H

#include "app.h"

Boolean PSNoteFormHandleEvent(EventType *eventP);
void PSApplyEditCommand(UInt16 command);
void PSInsertLinkPlaceholder(void);
void PSInsertLinkMenu(void);
void PSDeleteCurrent(void);
void PSNewNote(void);
void PSNoteResetLinkCursor(void);

#endif
