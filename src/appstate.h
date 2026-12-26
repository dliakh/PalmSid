#ifndef PS_APPSTATE_H
#define PS_APPSTATE_H

#include "app.h"

#define PS_PERSIST_PREF_ID 0x5053
#define PS_PERSIST_VERSION 2
#define PS_PERSIST_NO_SELECTION 0xFFFF
#define PS_PERSIST_NAV_PREF_ID 0x5054
#define PS_NAV_PERSIST_VERSION 1

typedef struct PSPersistStateTag {
    UInt32 lastNoteID;
    UInt16 version;
    UInt16 lastFormID;
    UInt16 category;
    UInt16 selectedIndex;
    UInt16 topItem;
    UInt16 hasDraftTitle;
    UInt16 draftTitleLen;
    Char draftTitle[PS_TITLE_MAX + 1];
    UInt16 titleCursor;
    UInt16 bodyCursor;
    UInt16 focusField;
} PSPersistState;

typedef struct PSNavPersistStateTag {
    UInt16 version;
    UInt16 count;
    /* Canonical (lowercase, single internal spaces), non-empty,
       NUL-terminated titles; validated on load and save. */
    Char titles[PS_HISTORY_DEPTH][PS_TITLE_MAX + 1];
} PSNavPersistState;

void PSAppStateDefaults(PSPersistState *stateP);
Boolean PSAppStateValid(const PSPersistState *stateP);
Boolean PSAppStateLoad(PSPersistState *stateP);
void PSAppStateSave(const PSPersistState *stateP);
Boolean PSAppStateShouldDeleteFresh(const Char *draftTitle,
    const Char *generatedTitle, const Char *body);
void PSNavPersistDefaults(PSNavPersistState *stateP);
Boolean PSNavPersistValid(const PSNavPersistState *stateP);
Boolean PSNavPersistLoad(PSNavPersistState *stateP);
void PSNavPersistSave(const PSNavPersistState *stateP);

#endif
