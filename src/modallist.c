#include <PalmOS.h>
#include "modallist.h"
#include "navfocus.h"
#include "navinput.h"
#include "uihelp.h"

static UInt16 sFocusedObject = 0;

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
    if (count <= 0) {
        return;
    }
    selection = LstGetSelection(listP);
    if (selection < 0) {
        selection = 0;
    }
    selection = (Int16)(selection + delta);
    if (selection < 0) {
        selection = 0;
    }
    if (selection >= count) {
        selection = (Int16)(count - 1);
    }
    LstSetSelection(listP, selection);
    LstMakeItemVisible(listP, selection);
    LstDrawList(listP);
}

static void PSModalListFocus(FormType *formP, UInt16 objectID)
{
    sFocusedObject = objectID;
    if (PSNavFocusSupported()) {
        PSNavFocusObject(formP, objectID);
    }
}

static void PSModalListPostListSelect(FormType *formP, UInt16 listID)
{
    EventType event;
    ListType *listP;
    Int16 selection;

    listP = (ListType *)PSObject(formP, listID);
    if (listP == NULL) {
        return;
    }
    selection = LstGetSelection(listP);
    if (selection < 0 || selection >= LstGetNumberOfItems(listP)) {
        return;
    }
    MemSet(&event, sizeof(EventType), 0);
    event.eType = lstSelectEvent;
    event.data.lstSelect.listID = listID;
    event.data.lstSelect.pList = listP;
    event.data.lstSelect.selection = selection;
    EvtAddEventToQueue(&event);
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
    sFocusedObject = listID;
    FrmSetEventHandler(formP, PSModalListDialogHandleEvent);
}

Boolean PSModalListDialogHandleEvent(EventType *eventP)
{
    FormType *formP;
    UInt16 formID;
    UInt16 listID;
    UInt16 acceptID;
    UInt16 cancelID;
    UInt16 focused;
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
        sFocusedObject = listID;
        PSModalListDraw(formP, listID);
        return true;
    case frmUpdateEvent:
        PSModalListDraw(formP, listID);
        return true;
    case frmObjectFocusTakeEvent:
        if (PSNavFocusEvent(eventP)->formID == formID) {
            sFocusedObject = PSNavFocusEvent(eventP)->objectID;
        }
        return false;
    case frmObjectFocusLostEvent:
        return false;
    case frmCloseEvent:
        sFocusedObject = 0;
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
        if (sFocusedObject == 0) {
            sFocusedObject = listID;
        }
        focused = sFocusedObject;
        if (focused == listID) {
            switch (navKey) {
            case PS_NAV_KEY_UP:
                PSModalListStep(formP, listID, -1);
                return true;
            case PS_NAV_KEY_DOWN:
                PSModalListStep(formP, listID, 1);
                return true;
            case PS_NAV_KEY_LEFT:
                PSModalListFocus(formP, acceptID);
                return true;
            case PS_NAV_KEY_RIGHT:
                PSModalListFocus(formP, cancelID);
                return true;
            case PS_NAV_KEY_CENTER:
                PSModalListPostListSelect(formP, listID);
                return true;
            default:
                break;
            }
        } else {
            switch (navKey) {
            case PS_NAV_KEY_LEFT:
                if (focused != acceptID) {
                    PSModalListFocus(formP, acceptID);
                }
                return true;
            case PS_NAV_KEY_RIGHT:
                if (focused != cancelID) {
                    PSModalListFocus(formP, cancelID);
                }
                return true;
            case PS_NAV_KEY_UP:
            case PS_NAV_KEY_DOWN:
                PSModalListFocus(formP, listID);
                return true;
            case PS_NAV_KEY_CENTER:
                if (focused == acceptID || focused == cancelID) {
                    PSModalListPostControlSelect(formP, focused);
                }
                return true;
            default:
                break;
            }
        }
        return true;
    default:
        break;
    }
    return false;
}
