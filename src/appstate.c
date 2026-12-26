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
        PS_PERSIST_VERSION, stateP, (UInt16)sizeof(*stateP), true);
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
