#ifndef PS_NOTESESSION_H
#define PS_NOTESESSION_H

#include "app.h"

typedef enum PSFlushResultTag {
    PS_FLUSH_NONE = 0,
    PS_FLUSH_SAVED = 1,
    PS_FLUSH_DRAFT = 2,
    PS_FLUSH_DELETED = 3
} PSFlushResult;

void PSPopulateNoteForm(FormType *formP);
void PSCaptureNoteCursor(UInt16 *titleCursorP, UInt16 *bodyCursorP,
    UInt16 *focusFieldP);
Boolean PSLoadNote(UInt16 index, Boolean inNoteForm);
void PSOpenNote(UInt16 index);
Boolean PSWikilinkUnsafeTitle(const Char *title);
Err PSSaveCurrent(UInt16 *indexP);
Err PSCommitCurrentNote(UInt16 *indexP);
PSFlushResult PSFlushActiveNote(Boolean allowDelete, Char *titleBuf, UInt16 titleCap);
void PSSelectNoteCategory(void);
void PSFollowLink(const Char *target);
void PSGoBack(void);

#endif
