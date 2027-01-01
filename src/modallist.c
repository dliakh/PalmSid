#include <PalmOS.h>
#include "modallist.h"
#include "navfocus.h"
#include "navinput.h"
#include "listnav.h"
#include "uihelp.h"

static Boolean sSelectionMode = false;
static Int16 sTopItem = 0;

static Boolean PSModalListIDs(UInt16 formID, UInt16 *listIDP,
    UInt16 *acceptIDP, UInt16 *cancelIDP)
{
    if (formID == LinkForm) {
        *listIDP = LinkList;
        *acceptIDP = LinkOpenButton;
        *cancelIDP = LinkCancelButton;
        return true;
    }
    if (formID == InsertLinkForm) {
        *listIDP = InsertLinkList;
        *acceptIDP = InsertLinkSelectButton;
        *cancelIDP = InsertLinkCancelButton;
        return true;
    }
    return false;
}

static void PSModalListDraw(FormType *formP, UInt16 listID)
{
    ListType *listP;

    FrmDrawForm(formP);
    listP = (ListType *)PSObject(formP, listID);
    if (listP != NULL) {
        LstDrawList(listP);
    }
}

static void PSModalListPage(FormType *formP, UInt16 listID, Boolean downward)
{
    ListType *listP;
    Int16 count;
    Int16 visible;

    listP = (ListType *)PSObject(formP, listID);
    if (listP == NULL) {
        return;
    }
    count = LstGetNumberOfItems(listP);
    visible = LstGetVisibleItems(listP);
    sTopItem = PSListNavPageTop(sTopItem, count, visible, downward);
    LstSetTopItem(listP, sTopItem);
    LstDrawList(listP);
}

static void PSModalListStep(FormType *formP, UInt16 listID, Int16 delta)
{
    ListType *listP;
    Int16 count;
    Int16 selection;

    listP = (ListType *)PSObject(formP, listID);
    if (listP == NULL) {
        return;
    }
    count = LstGetNumberOfItems(listP);
    selection = LstGetSelection(listP);
    selection = PSListNavStepSelection(selection, delta, count);
    if (selection < 0) {
        return;
    }
    LstSetSelection(listP, selection);
    LstMakeItemVisible(listP, selection);
    sTopItem = PSListNavTopForSelection(sTopItem,
        LstGetVisibleItems(listP), count, selection);
    LstSetTopItem(listP, sTopItem);
    LstDrawList(listP);
}

static void PSModalListFocus(FormType *formP, UInt16 objectID)
{
    if (PSNavFocusSupported()) {
        PSNavFocusObject(formP, objectID);
    }
}

static void PSModalListEnterSelection(FormType *formP, UInt16 listID)
{
    ListType *listP;
    Int16 count;
    Int16 visible;
    Int16 selection;

    listP = (ListType *)PSObject(formP, listID);
    if (listP != NULL) {
        count = LstGetNumberOfItems(listP);
        visible = LstGetVisibleItems(listP);
        selection = PSListNavEntrySelection(sTopItem, visible, count,
            LstGetSelection(listP));
        if (selection >= 0) {
            LstSetSelection(listP, selection);
            LstDrawList(listP);
        }
    }
    sSelectionMode = true;
    PSModalListFocus(formP, listID);
}

static void PSModalListExitSelection(FormType *formP, UInt16 listID)
{
    ListType *listP;

    sSelectionMode = false;
    PSNavReleaseFocus(formP, listID);
    listP = (ListType *)PSObject(formP, listID);
    if (listP != NULL) {
        LstSetSelection(listP, -1);
        LstDrawList(listP);
    }
}

static Boolean PSModalListHasValidSelection(FormType *formP, UInt16 listID)
{
    ListType *listP;
    Int16 selection;

    listP = (ListType *)PSObject(formP, listID);
    if (listP == NULL) {
        return false;
    }
    selection = LstGetSelection(listP);
    return (Boolean)(selection >= 0 &&
        selection < LstGetNumberOfItems(listP));
}

static void PSModalListPostControlSelect(FormType *formP, UInt16 controlID)
{
    EventType event;

    MemSet(&event, sizeof(EventType), 0);
    event.eType = ctlSelectEvent;
    event.data.ctlSelect.controlID = controlID;
    event.data.ctlSelect.pControl = (ControlType *)PSObject(formP, controlID);
    event.data.ctlSelect.on = true;
    EvtAddEventToQueue(&event);
}

void PSModalListDialogSetup(FormType *formP)
{
    UInt16 formID;
    UInt16 listID;
    UInt16 acceptID;
    UInt16 cancelID;

    if (formP == NULL) {
        return;
    }
    formID = FrmGetFormId(formP);
    if (!PSModalListIDs(formID, &listID, &acceptID, &cancelID)) {
        return;
    }
    sSelectionMode = false;
    sTopItem = 0;
    FrmSetEventHandler(formP, PSModalListDialogHandleEvent);
}

void PSModalListDialogReset(FormType *formP)
{
    UInt16 formID;
    UInt16 listID;
    UInt16 acceptID;
    UInt16 cancelID;

    if (formP == NULL) {
        return;
    }
    formID = FrmGetFormId(formP);
    if (!PSModalListIDs(formID, &listID, &acceptID, &cancelID)) {
        return;
    }
    if (sSelectionMode) {
        PSNavReleaseFocus(formP, listID);
    }
    sSelectionMode = false;
    sTopItem = 0;
}

Boolean PSModalListDialogHandleEvent(EventType *eventP)
{
    FormType *formP;
    UInt16 formID;
    UInt16 listID;
    UInt16 acceptID;
    UInt16 cancelID;
    PSNavKey navKey;
    Boolean navEvent;

    if (eventP == NULL) {
        return false;
    }
    formP = FrmGetActiveForm();
    if (formP == NULL) {
        return false;
    }
    formID = FrmGetFormId(formP);
    if (!PSModalListIDs(formID, &listID, &acceptID, &cancelID)) {
        return false;
    }
    switch (eventP->eType) {
    case frmOpenEvent:
        sSelectionMode = false;
        sTopItem = 0;
        PSModalListDraw(formP, listID);
        return true;
    case frmUpdateEvent:
        PSModalListDraw(formP, listID);
        return true;
    case frmCloseEvent:
        sSelectionMode = false;
        sTopItem = 0;
        return false;
    case keyDownEvent:
        navKey = PSNavDecodeKey((UInt16)eventP->data.keyDown.chr,
            eventP->data.keyDown.keyCode, eventP->data.keyDown.modifiers);
        navEvent = PSNavIsNavEvent((UInt16)eventP->data.keyDown.chr,
            eventP->data.keyDown.keyCode, eventP->data.keyDown.modifiers);
        if (!navEvent && navKey == PS_NAV_KEY_NONE) {
            return false;
        }
        if (navKey == PS_NAV_KEY_NONE) {
            return true;
        }
        if (!sSelectionMode) {
            switch (navKey) {
            case PS_NAV_KEY_UP:
                PSModalListPage(formP, listID, false);
                return true;
            case PS_NAV_KEY_DOWN:
                PSModalListPage(formP, listID, true);
                return true;
            case PS_NAV_KEY_LEFT:
                if (PSNavIsRepeat(eventP->data.keyDown.modifiers)) {
                    return true;
                }
                PSModalListPostControlSelect(formP, cancelID);
                return true;
            case PS_NAV_KEY_RIGHT:
                return true;
            case PS_NAV_KEY_CENTER:
                PSModalListEnterSelection(formP, listID);
                return true;
            default:
                break;
            }
            return true;
        }
        switch (navKey) {
        case PS_NAV_KEY_UP:
            PSModalListStep(formP, listID, -1);
            return true;
        case PS_NAV_KEY_DOWN:
            PSModalListStep(formP, listID, 1);
            return true;
        case PS_NAV_KEY_LEFT:
            if (PSNavIsRepeat(eventP->data.keyDown.modifiers)) {
                return true;
            }
            PSModalListExitSelection(formP, listID);
            return true;
        case PS_NAV_KEY_CENTER:
        case PS_NAV_KEY_RIGHT:
            if (PSModalListHasValidSelection(formP, listID)) {
                PSModalListPostControlSelect(formP, acceptID);
            }
            return true;
        default:
            break;
        }
        return true;
    default:
        break;
    }
    return false;
}
