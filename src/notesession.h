#ifndef PS_NOTESESSION_H
#define PS_NOTESESSION_H

#include "app.h"

void PSPopulateNoteForm(FormType *formP);
Boolean PSLoadNote(UInt16 index, Boolean inNoteForm);
void PSOpenNote(UInt16 index);
Err PSSaveCurrent(UInt16 *indexP);
Err PSCommitCurrentNote(UInt16 *indexP);
void PSSelectNoteCategory(void);
void PSFollowLink(const Char *target);
void PSGoBack(void);

#endif
