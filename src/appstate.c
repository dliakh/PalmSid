#include <PalmOS.h>
#include "appstate.h"

void PSAppStateDefaults(PSPersistState *stateP)
{
    if (stateP == NULL) {
        return;
    }
    MemSet(stateP, sizeof(*stateP), 0);
    stateP->version = PS_PERSIST_VERSION;
    stateP->lastFormID = MainForm;
    stateP->category = dmAllCategories;
    stateP->selectedIndex = PS_PERSIST_NO_SELECTION;
}

Boolean PSAppStateValid(const PSPersistState *stateP)
{
    if (stateP == NULL) {
        return false;
    }
    if (stateP->version != PS_PERSIST_VERSION) {
        return false;
    }
    if (stateP->lastFormID != MainForm && stateP->lastFormID != NoteForm) {
        return false;
    }
    if (stateP->category != dmAllCategories &&
        stateP->category >= dmRecNumCategories) {
        return false;
    }
    if (stateP->topItem > 0x7fff) {
        return false;
    }
    if (stateP->hasDraftTitle > 1) {
        return false;
    }
    if (stateP->draftTitleLen > PS_TITLE_MAX) {
        return false;
    }
    if (stateP->draftTitle[stateP->draftTitleLen] != '\0') {
        return false;
    }
    if (StrLen(stateP->draftTitle) != stateP->draftTitleLen) {
        return false;
    }
    if (!stateP->hasDraftTitle && stateP->draftTitleLen != 0) {
        return false;
    }
    if (stateP->titleCursor > PS_TITLE_MAX) {
        return false;
    }
    if (stateP->bodyCursor > PS_BODY_MAX) {
        return false;
    }
    if (stateP->focusField > 1) {
        return false;
    }
    return true;
}

Boolean PSAppStateLoad(PSPersistState *stateP)
{
    Int16 storedVersion;
    UInt16 size;

    if (stateP == NULL) {
        return false;
    }
    PSAppStateDefaults(stateP);
    size = (UInt16)sizeof(*stateP);
    storedVersion = PrefGetAppPreferences(PS_DB_CREATOR, PS_PERSIST_PREF_ID,
        stateP, &size, true);
    if (storedVersion != PS_PERSIST_VERSION ||
        size != (UInt16)sizeof(*stateP) ||
        !PSAppStateValid(stateP)) {
        PSAppStateDefaults(stateP);
        return false;
    }
    return true;
}

void PSAppStateSave(const PSPersistState *stateP)
{
    if (!PSAppStateValid(stateP)) {
        return;
    }
    PrefSetAppPreferences(PS_DB_CREATOR, PS_PERSIST_PREF_ID,
        PS_PERSIST_VERSION, (void *)stateP, (UInt16)sizeof(*stateP), true);
}

Boolean PSAppStateShouldDeleteFresh(const Char *draftTitle,
    const Char *generatedTitle, const Char *body)
{
    if (draftTitle == NULL || generatedTitle == NULL || body == NULL) {
        return false;
    }
    if (body[0] != '\0') {
        return false;
    }
    if (draftTitle[0] == '\0') {
        return true;
    }
    return (Boolean)(StrCompare(draftTitle, generatedTitle) == 0);
}

/* Canonical-title invariant shared with PSNavPush/PSEngCanonicalize:
 * lowercase ASCII, single spaces between non-empty runs, and no leading,
 * trailing, or control whitespace. Persisted titles are revalidated on load
 * so a corrupt preference block cannot inject non-canonical history. */
static Boolean PSNavPersistCanonical(const Char *title)
{
    UInt16 index;
    UInt8 c;
    Boolean previousSpace;

    if (title == NULL) {
        return false;
    }
    previousSpace = false;
    for (index = 0; index <= PS_TITLE_MAX; index++) {
        c = (UInt8)title[index];
        if (c == '\0') {
            return (Boolean)(index > 0 && !previousSpace);
        }
        if (c == ' ') {
            if (index == 0 || previousSpace) {
                return false;
            }
            previousSpace = true;
            continue;
        }
        if (c < 0x20 || c == 0x7f) {
            return false;
        }
        if (c >= 'A' && c <= 'Z') {
            return false;
        }
        previousSpace = false;
    }
    return false;
}

void PSNavPersistDefaults(PSNavPersistState *stateP)
{
    if (stateP == NULL) {
        return;
    }
    MemSet(stateP, sizeof(*stateP), 0);
    stateP->version = PS_NAV_PERSIST_VERSION;
}

Boolean PSNavPersistValid(const PSNavPersistState *stateP)
{
    UInt16 index;

    if (stateP == NULL) {
        return false;
    }
    if (stateP->version != PS_NAV_PERSIST_VERSION) {
        return false;
    }
    if (stateP->count > PS_HISTORY_DEPTH) {
        return false;
    }
    for (index = 0; index < stateP->count; index++) {
        if (!PSNavPersistCanonical(stateP->titles[index])) {
            return false;
        }
    }
    return true;
}

Boolean PSNavPersistLoad(PSNavPersistState *stateP)
{
    Int16 storedVersion;
    UInt16 size;

    if (stateP == NULL) {
        return false;
    }
    PSNavPersistDefaults(stateP);
    size = (UInt16)sizeof(*stateP);
    storedVersion = PrefGetAppPreferences(PS_DB_CREATOR, PS_PERSIST_NAV_PREF_ID,
        stateP, &size, true);
    if (storedVersion != PS_NAV_PERSIST_VERSION ||
        size != (UInt16)sizeof(*stateP) ||
        !PSNavPersistValid(stateP)) {
        PSNavPersistDefaults(stateP);
        return false;
    }
    return true;
}

void PSNavPersistSave(const PSNavPersistState *stateP)
{
    if (!PSNavPersistValid(stateP)) {
        return;
    }
    PrefSetAppPreferences(PS_DB_CREATOR, PS_PERSIST_NAV_PREF_ID,
        PS_NAV_PERSIST_VERSION, (void *)stateP, (UInt16)sizeof(*stateP), true);
}
