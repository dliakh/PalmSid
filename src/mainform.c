#include <PalmOS.h>
#include "navkeys.h"
#include "navfocus.h"
#include "navinput.h"
#include "listnav.h"
#include "mainform.h"

#include "uistate.h"
#include "uihelp.h"
#include "notesession.h"
#include "noteform.h"
#include "db.h"
#include "resource_ids.h"

static Boolean sObjectFocus = false;
static UInt16 sFocusedObject = 0;

static Boolean PSMainListHighlighted(void)
{
    if (!PSNavFocusSupported()) {
        return true;
    }
    return (Boolean)(sObjectFocus && sFocusedObject == MainNoteList);
}

static void PSDrawMainList(FormType *formP, ListType *listP)
{
    RectangleType listBounds;
    RectangleType eraseBounds;
    RectangleType savedClip;
    Coord screenWidth;
    Coord screenHeight;

    FrmGetObjectBounds(formP, FrmGetObjectIndex(formP, MainNoteList), &listBounds);
    WinGetDisplayExtent(&screenWidth, &screenHeight);
    eraseBounds = listBounds;
    if (eraseBounds.topLeft.x > 0) {
        eraseBounds.topLeft.x--;
        eraseBounds.extent.x++;
    }
    if (eraseBounds.topLeft.y > 0) {
        eraseBounds.topLeft.y--;
        eraseBounds.extent.y++;
    }
    if (eraseBounds.topLeft.x + eraseBounds.extent.x < screenWidth) {
        eraseBounds.extent.x++;
    }
    if (eraseBounds.topLeft.y + eraseBounds.extent.y < screenHeight) {
        eraseBounds.extent.y++;
    }
    WinGetClip(&savedClip);
    WinEraseRectangle(&eraseBounds, 0);
    WinSetClip(&listBounds);
    LstDrawList(listP);
    WinSetClip(&savedClip);
}

static Int16 PSFindMainRow(UInt16 index)
{
    UInt16 row;

    if (!gMainHasSelection) {
        return -1;
    }
    for (row = 0; row < gListCount; row++) {
        if (gListIndices[row] == index) {
            return (Int16)row;
        }
    }
    return -1;
}

static Int16 PSMainMaxTop(Int16 visible)
{
    if (visible <= 0 || gListCount <= (UInt16)visible) {
        return 0;
    }
    return (Int16)(gListCount - (UInt16)visible);
}

static void PSScrollMainList(FormType *formP, ListType *listP, ScrollBarPtr barP,
    Int16 newTop)
{
    Int16 visible;
    Int16 maxValue;

    visible = LstGetVisibleItems(listP);
    if (visible <= 0) {
        visible = 1;
    }
    maxValue = PSMainMaxTop(visible);
    if (newTop < 0) {
        newTop = 0;
    }
    if (newTop > maxValue) {
        newTop = maxValue;
    }
    LstSetTopItem(listP, newTop);
    gMainTopItem = newTop;
    if (maxValue > 0) {
        SclSetScrollBar(barP, newTop, 0, maxValue, visible);
    }
    PSDrawMainList(formP, listP);
    if (maxValue > 0) {
        SclDrawScrollBar(barP);
    }
}

static void PSSelectMainRow(FormType *formP, ListType *listP, ScrollBarPtr barP,
    Int16 newRow)
{
    Int16 visible;
    Int16 maxValue;

    if (gListCount == 0) {
        return;
    }
    visible = LstGetVisibleItems(listP);
    if (visible <= 0) {
        visible = 1;
    }
    if (newRow < 0) {
        newRow = 0;
    }
    if (newRow >= (Int16)gListCount) {
        newRow = (Int16)gListCount - 1;
    }
    if (newRow < gMainTopItem) {
        gMainTopItem = newRow;
    } else if (newRow >= gMainTopItem + visible) {
        gMainTopItem = (Int16)(newRow - visible + 1);
    }
    maxValue = PSMainMaxTop(visible);
    if (gMainTopItem < 0) {
        gMainTopItem = 0;
    }
    if (gMainTopItem > maxValue) {
        gMainTopItem = maxValue;
    }
    gMainHasSelection = true;
    gMainSelectedIndex = gListIndices[newRow];
    LstSetSelection(listP, newRow);
    LstSetTopItem(listP, gMainTopItem);
    if (maxValue > 0) {
        SclSetScrollBar(barP, gMainTopItem, 0, maxValue, visible);
    }
    PSDrawMainList(formP, listP);
    if (maxValue > 0) {
        SclDrawScrollBar(barP);
    }
}

static void PSMoveMainSelection(FormType *formP, ListType *listP,
    ScrollBarPtr barP, Boolean upward)
{
    Int16 row;

    if (gListCount == 0) {
        return;
    }
    if (!gMainHasSelection) {
        row = upward ? (Int16)(gListCount - 1) : 0;
    } else {
        row = PSFindMainRow(gMainSelectedIndex);
        if (row < 0) {
            row = upward ? (Int16)(gListCount - 1) : 0;
        } else {
            row = (Int16)(row + (upward ? -1 : 1));
        }
    }
    PSSelectMainRow(formP, listP, barP, row);
}

static void PSSetMainScrollBarVisible(FormType *formP, Boolean visible)
{
    RectangleType bounds;
    UInt16 index;

    index = FrmGetObjectIndex(formP, MainListScrollBar);
    FrmGetObjectBounds(formP, index, &bounds);
    if (visible) {
        FrmShowObject(formP, index);
    } else {
        FrmHideObject(formP, index);
        WinEraseRectangle(&bounds, 0);
    }
}

static void PSRefreshMain(void)
{
    FormType *formP;
    ListType *listP;
    ScrollBarPtr barP;
    FieldType *countP;
    UInt16 total;
    UInt16 index;
    UInt16 count;
    UInt16 skipped;
    Int16 visible;
    Int16 maxValue;
    Int16 selectedRow;
    Boolean highlight;

    formP = FrmGetFormPtr(MainForm);
    if (formP == NULL) {
        return;
    }
    listP = (ListType *)PSObject(formP, MainNoteList);
    barP = (ScrollBarPtr)PSObject(formP, MainListScrollBar);
    countP = (FieldType *)PSObject(formP, MainCountField);
    PSFreeList();
    total = PSDBCount();
    if (total > 0) {
        gListTitles = (Char *)MemPtrNew((UInt32)total * (PS_TITLE_MAX + 1));
        gListIndices = (UInt16 *)MemPtrNew((UInt32)total * sizeof(UInt16));
        gListChoices = (Char **)MemPtrNew((UInt32)total * sizeof(Char *));
        if (gListTitles == NULL || gListIndices == NULL || gListChoices == NULL) {
            PSFreeList();
            FrmAlert(AlertSaveFailed);
            return;
        }
    }
    skipped = 0;
    count = PSDBCollectTitles(gMainCategory, gListTitles, PS_TITLE_MAX + 1,
        gListIndices, total, &skipped);
    for (index = 0; index < count; index++) {
        gListChoices[index] = gListTitles + (UInt32)index * (PS_TITLE_MAX + 1);
    }
    gListCount = count;
    LstSetListChoices(listP, gListChoices, (Int16)count);
    visible = LstGetVisibleItems(listP);
    if (visible <= 0) {
        visible = 1;
    }
    maxValue = PSMainMaxTop(visible);
    highlight = PSMainListHighlighted();
    selectedRow = PSFindMainRow(gMainSelectedIndex);
    if (gMainHasSelection && selectedRow < 0) {
        gMainHasSelection = false;
        gMainSelectedIndex = 0;
    }
    if (highlight && gMainHasSelection) {
        if (selectedRow < gMainTopItem) {
            gMainTopItem = selectedRow;
        } else if (selectedRow >= gMainTopItem + visible) {
            gMainTopItem = (Int16)(selectedRow - visible + 1);
        }
    }
    if (gMainTopItem < 0) {
        gMainTopItem = 0;
    }
    if (gMainTopItem > maxValue) {
        gMainTopItem = maxValue;
    }
    LstSetSelection(listP,
        (highlight && gMainHasSelection) ? selectedRow : -1);
    LstSetTopItem(listP, gMainTopItem);
    PSSetMainScrollBarVisible(formP, maxValue > 0);
    if (maxValue > 0) {
        SclSetScrollBar(barP, gMainTopItem, 0, maxValue, visible);
    }
    StrIToA(gCountText, (Int32)count);
    StrCat(gCountText, " notes");
    if (skipped > 0) {
        StrCat(gCountText, " (");
        StrIToA(gCountText + StrLen(gCountText), (Int32)skipped);
        StrCat(gCountText, " bad)");
    }
    PSSetField(countP, gCountText, sizeof(gCountText));
    FldDrawField(countP);
    PSSetCategoryTriggerLabel(formP, MainCategoryTrigger, gMainCategory, gMainCategoryName);
    PSDrawMainList(formP, listP);
    if (maxValue > 0) {
        SclDrawScrollBar(barP);
    }
}

static void PSSelectMainCategory(void)
{
    FormType *formP;
    UInt16 category;
    Boolean categoryEdited;

    formP = FrmGetActiveForm();
    if (formP == NULL) {
        return;
    }
    category = gMainCategory;
    categoryEdited = PSDBSelectCategory(formP, MainCategoryTrigger,
        MainCategoryList, true, &category, gMainCategoryName, 1,
        categoryDefaultEditCategoryString);
    if (category != dmAllCategories && !PSDBCategoryIsValid(category)) {
        category = dmAllCategories;
    }
    if (categoryEdited || category != gMainCategory) {
        gMainCategory = category;
        PSResetMainState();
        PSRefreshMain();
    }
}

void PSDeleteListSelection(void)
{
    Int16 selection;
    Err err;

    if (gListCount == 0) {
        return;
    }
    selection = PSFindMainRow(gMainSelectedIndex);
    if (selection < 0 || selection >= (Int16)gListCount) {
        return;
    }
    if (FrmAlert(AlertDeleteConfirm) != 0) {
        return;
    }
    err = PSDBDeleteNote(gListIndices[selection]);
    if (err != errNone) {
        PSShowError(err);
        return;
    }
    PSDBReset();
    PSRefreshMain();
}

static Boolean PSActivateMainControl(UInt16 controlID)
{
    EventType event;

    MemSet(&event, sizeof(EventType), 0);
    event.eType = ctlSelectEvent;
    event.data.ctlSelect.controlID = controlID;
    return PSMainFormHandleEvent(&event);
}

static Boolean PSActivateMainListRow(Int16 selection)
{
    EventType event;

    MemSet(&event, sizeof(EventType), 0);
    event.eType = lstSelectEvent;
    event.data.lstSelect.selection = selection;
    return PSMainFormHandleEvent(&event);
}

static void PSEnsureMainListSelection(FormType *formP)
{
    ListType *listP;
    ScrollBarPtr barP;
    Int16 count;
    Int16 visible;
    Int16 top;
    Int16 selectedRow;
    Int16 row;

    if (gListCount == 0 || formP == NULL) {
        return;
    }
    listP = (ListType *)PSObject(formP, MainNoteList);
    barP = (ScrollBarPtr)PSObject(formP, MainListScrollBar);
    if (listP == NULL) {
        return;
    }
    count = (Int16)gListCount;
    visible = LstGetVisibleItems(listP);
    top = gMainTopItem;
    selectedRow = gMainHasSelection ?
        PSFindMainRow(gMainSelectedIndex) : -1;
    if (selectedRow < 0) {
        selectedRow = -1;
    }
    row = PSListNavEntrySelection(top, visible, count, selectedRow);
    if (row < 0) {
        return;
    }
    PSSelectMainRow(formP, listP, barP, row);
}

static Boolean PSActivateMainFocused(void)
{
    Int16 row;

    switch (sFocusedObject) {
    case MainNoteList:
        row = PSFindMainRow(gMainSelectedIndex);
        if (row >= 0 && row < (Int16)gListCount) {
            return PSActivateMainListRow(row);
        }
        return false;
    case MainNewButton:
        return PSActivateMainControl(MainNewButton);
    case MainCategoryTrigger:
        return PSActivateMainControl(MainCategoryTrigger);
    default:
        return false;
    }
}

Boolean PSMainFormHandleEvent(EventType *eventP)
{
    FormType *formP;
    ListType *listP;
    ScrollBarPtr barP;
    Int16 selection;
    Int16 newTop;
    UInt16 focus;
    Boolean upward;
    Boolean navEvent;
    PSNavKey navKey;

    switch (eventP->eType) {
    case frmOpenEvent:
        sObjectFocus = false;
        sFocusedObject = 0;
        formP = FrmGetActiveForm();
        FrmDrawForm(formP);
        PSRefreshMain();
        if (gMainHasSelection) {
            if (PSNavFocusObject(formP, MainNoteList)) {
                sObjectFocus = true;
                sFocusedObject = MainNoteList;
                PSEnsureMainListSelection(formP);
            }
        }
        return true;
    case frmUpdateEvent:
        formP = FrmGetActiveForm();
        FrmDrawForm(formP);
        PSRefreshMain();
        return true;
    case frmObjectFocusTakeEvent:
        if (PSNavFocusEvent(eventP)->formID == MainForm) {
            sObjectFocus = true;
            sFocusedObject = PSNavFocusEvent(eventP)->objectID;
            if (sFocusedObject == MainNoteList) {
                formP = FrmGetActiveForm();
                PSEnsureMainListSelection(formP);
            }
        }
        return false;
    case frmObjectFocusLostEvent:
        if (PSNavFocusEvent(eventP)->formID != MainForm ||
            !sObjectFocus ||
            PSNavFocusEvent(eventP)->objectID != sFocusedObject) {
            return false;
        }
        formP = FrmGetFormPtr(MainForm);
        if (formP != NULL && FrmGetActiveFormID() == MainForm) {
            focus = FrmGetFocus(formP);
            if (focus != noFocus &&
                focus == FrmGetObjectIndex(formP,
                    PSNavFocusEvent(eventP)->objectID)) {
                return false;
            }
        }
        sObjectFocus = false;
        sFocusedObject = 0;
        return false;
    case ctlSelectEvent:
        switch (eventP->data.ctlSelect.controlID) {
        case MainNewButton:
            PSNewNote();
            return true;
        case MainCategoryTrigger:
            PSSelectMainCategory();
            return true;
        default:
            break;
        }
        break;
    case lstSelectEvent:
        selection = eventP->data.lstSelect.selection;
        if (selection >= 0 && selection < (Int16)gListCount) {
            PSOpenNote(gListIndices[selection]);
        }
        return true;
    case keyDownEvent:
        navKey = PSNavDecodeKey((UInt16)eventP->data.keyDown.chr,
            eventP->data.keyDown.keyCode, eventP->data.keyDown.modifiers);
        navEvent = PSNavIsNavEvent((UInt16)eventP->data.keyDown.chr,
            eventP->data.keyDown.keyCode, eventP->data.keyDown.modifiers);
        if (!sObjectFocus && navKey == PS_NAV_KEY_CENTER) {
            formP = FrmGetActiveForm();
            if (PSNavFocusObject(formP, MainNoteList)) {
                sObjectFocus = true;
                sFocusedObject = MainNoteList;
                PSEnsureMainListSelection(formP);
                return true;
            }
            break;
        }
        if (sObjectFocus && navKey == PS_NAV_KEY_CENTER) {
            return PSActivateMainFocused();
        }
        if (sObjectFocus && sFocusedObject == MainNoteList &&
            (navKey == PS_NAV_KEY_UP || navKey == PS_NAV_KEY_DOWN)) {
            formP = FrmGetActiveForm();
            listP = (ListType *)PSObject(formP, MainNoteList);
            barP = (ScrollBarPtr)PSObject(formP, MainListScrollBar);
            PSMoveMainSelection(formP, listP, barP, navKey == PS_NAV_KEY_UP);
            return true;
        }
        if (sObjectFocus && sFocusedObject == MainNoteList &&
            navKey == PS_NAV_KEY_LEFT) {
            if (PSNavIsRepeat(eventP->data.keyDown.modifiers)) {
                return true;
            }
            sObjectFocus = false;
            sFocusedObject = 0;
            formP = FrmGetActiveForm();
            PSNavReleaseFocus(formP, MainNoteList);
            listP = (ListType *)PSObject(formP, MainNoteList);
            if (listP != NULL) {
                LstSetSelection(listP, -1);
                PSDrawMainList(formP, listP);
            }
            return true;
        }
        if (sObjectFocus && navEvent) {
            break;
        }
        if (!sObjectFocus && navEvent &&
            (navKey == PS_NAV_KEY_LEFT || navKey == PS_NAV_KEY_RIGHT ||
            navKey == PS_NAV_KEY_NONE)) {
            return true;
        }
        if (!sObjectFocus &&
            (navKey == PS_NAV_KEY_UP || navKey == PS_NAV_KEY_DOWN)) {
            formP = FrmGetActiveForm();
            listP = (ListType *)PSObject(formP, MainNoteList);
            barP = (ScrollBarPtr)PSObject(formP, MainListScrollBar);
            upward = (navKey == PS_NAV_KEY_UP);
            newTop = (Int16)(gMainTopItem +
                (upward ? -(PS_VISIBLE_ITEMS - 1) :
                    (PS_VISIBLE_ITEMS - 1)));
            PSScrollMainList(formP, listP, barP, newTop);
            return true;
        }
        if (eventP->data.keyDown.chr != vchrPageUp &&
            eventP->data.keyDown.chr != vchrPageDown &&
            eventP->data.keyDown.chr != chrUpArrow &&
            eventP->data.keyDown.chr != chrDownArrow) {
            break;
        }
        formP = FrmGetActiveForm();
        listP = (ListType *)PSObject(formP, MainNoteList);
        barP = (ScrollBarPtr)PSObject(formP, MainListScrollBar);
        upward = (eventP->data.keyDown.chr == vchrPageUp ||
            eventP->data.keyDown.chr == chrUpArrow);
        if (!PSNavFocusSupported() && gMainHasSelection) {
            selection = PSFindMainRow(gMainSelectedIndex);
            if (selection >= 0) {
                PSSelectMainRow(formP, listP, barP,
                    (Int16)(selection + (upward ? -1 : 1)));
                return true;
            }
            gMainHasSelection = false;
        }
        newTop = (Int16)(gMainTopItem +
            (upward ? -(PS_VISIBLE_ITEMS - 1) : (PS_VISIBLE_ITEMS - 1)));
        PSScrollMainList(formP, listP, barP, newTop);
        return true;
    case sclRepeatEvent:
        formP = FrmGetActiveForm();
        listP = (ListType *)PSObject(formP, MainNoteList);
        barP = (ScrollBarPtr)PSObject(formP, MainListScrollBar);
        PSScrollMainList(formP, listP, barP, eventP->data.sclRepeat.newValue);
        SclHandleEvent(barP, eventP);
        return true;
    default:
        break;
    }
    return false;
}
