#include <PalmOS.h>

#include "app.h"
#include "db.h"
#include "engine.h"
#include "resource_ids.h"

static Char gTitle[PS_TITLE_MAX + 2];
static Char gBody[PS_BODY_MAX + 1];
static Char gNewTitle[PS_TITLE_MAX + 2];
static Char gNewBody[PS_BODY_MAX + 1];
static Char gFilter[PS_FILTER_MAX + 1];
static Char gSearchBody[PS_BODY_MAX + 1];
static Char gSearchKey[PS_BODY_MAX + 1];
static Char gCountText[24];
static Char gLinkTargets[PS_MAX_LINKS][PS_TITLE_MAX + 1];
static Char *gLinkChoices[PS_MAX_LINKS];
static UInt16 gLinkCount;
static UInt16 gCurrentIndex;
static Boolean gCurrentValid;
static Char **gListChoices;
static Char *gListTitles;
static UInt16 *gListIndices;
static UInt16 gListCount;
static Int16 gMainTopItem;

static void *PSObject(FormType *formP, UInt16 objectID)
{
    return FrmGetObjectPtr(formP, FrmGetObjectIndex(formP, objectID));
}

static void PSFreeList(void)
{
    if (gListChoices != NULL) {
        MemPtrFree(gListChoices);
        gListChoices = NULL;
    }
    if (gListIndices != NULL) {
        MemPtrFree(gListIndices);
        gListIndices = NULL;
    }
    if (gListTitles != NULL) {
        MemPtrFree(gListTitles);
        gListTitles = NULL;
    }
    gListCount = 0;
}

static void PSReadField(FieldType *fieldP, Char *buffer, UInt16 bufferCap)
{
    Char *textP;
    UInt16 length;

    if (fieldP == NULL || buffer == NULL || bufferCap == 0) {
        return;
    }
    textP = FldGetTextPtr(fieldP);
    length = FldGetTextLength(fieldP);
    if (textP == NULL || length == 0) {
        buffer[0] = '\0';
        return;
    }
    if (length >= bufferCap) {
        length = bufferCap - 1;
    }
    MemMove(buffer, textP, length);
    buffer[length] = '\0';
}

static void PSSetField(FieldType *fieldP, const Char *text, UInt16 bufferCap)
{
    MemHandle textH;
    Char *textP;
    UInt16 length;

    if (fieldP == NULL || text == NULL || bufferCap == 0) {
        return;
    }
    textH = FldGetTextHandle(fieldP);
    FldSetTextHandle(fieldP, NULL);
    if (textH == NULL) {
        textH = MemHandleNew(bufferCap);
        if (textH == NULL) {
            return;
        }
    }
    length = (UInt16)StrLen(text);
    if (length >= bufferCap) {
        length = bufferCap - 1;
    }
    if (MemHandleResize(textH, length + 1) != errNone) {
        FldSetTextHandle(fieldP, textH);
        return;
    }
    textP = (Char *)MemHandleLock(textH);
    if (textP != NULL) {
        MemMove(textP, text, length);
        textP[length] = '\0';
        MemHandleUnlock(textH);
    }
    FldSetTextHandle(fieldP, textH);
    FldSetInsPtPosition(fieldP, 0);
    FldRecalculateField(fieldP, true);
}

static void PSShowError(Err err)
{
    switch (err) {
    case PS_ERR_DUPLICATE_TITLE:
        FrmAlert(AlertDuplicateTitle);
        break;
    case PS_ERR_BAD_TITLE:
    case PS_ERR_TITLE_TOO_LONG:
        FrmAlert(AlertInvalidTitle);
        break;
    case PS_ERR_BODY_TOO_LONG:
        FrmAlert(AlertBodyTooLong);
        break;
    default:
        FrmAlert(AlertSaveFailed);
        break;
    }
}

static void PSUpdateBodyScrollBar(FieldType *bodyP, ScrollBarPtr barP)
{
    UInt16 scrollPos;
    UInt16 textHeight;
    UInt16 fieldHeight;
    Int16 maxValue;

    if (bodyP == NULL || barP == NULL) {
        return;
    }
    FldGetScrollValues(bodyP, &scrollPos, &textHeight, &fieldHeight);
    maxValue = textHeight > fieldHeight ? (Int16)(textHeight - fieldHeight) : 0;
    SclSetScrollBar(barP, (Int16)scrollPos, 0, maxValue, FldGetVisibleLines(bodyP));
}

static void PSPopulateNoteForm(FormType *formP)
{
    FieldType *titleP;
    FieldType *bodyP;
    ScrollBarPtr barP;

    if (formP == NULL) {
        return;
    }
    titleP = (FieldType *)PSObject(formP, NoteTitleField);
    bodyP = (FieldType *)PSObject(formP, NoteBodyField);
    barP = (ScrollBarPtr)PSObject(formP, NoteBodyScrollBar);
    FldSetMaxChars(titleP, PS_TITLE_MAX);
    FldSetMaxChars(bodyP, PS_BODY_MAX);
    PSSetField(titleP, gTitle, sizeof(gTitle));
    PSSetField(bodyP, gBody, sizeof(gBody));
    FldSetInsPtPosition(bodyP, 0);
    FldDrawField(titleP);
    FldDrawField(bodyP);
    WinDrawLine(PS_SEPARATOR_X1, PS_SEPARATOR_Y, PS_SEPARATOR_X2, PS_SEPARATOR_Y);
    PSUpdateBodyScrollBar(bodyP, barP);
    SclDrawScrollBar(barP);
    FrmSetFocus(formP, FrmGetObjectIndex(formP, NoteBodyField));
}

static void PSDrawMainList(FormType *formP, ListType *listP)
{
    RectangleType oldClip;
    RectangleType listBounds;
    RectangleType listClip;

    FrmGetObjectBounds(formP, FrmGetObjectIndex(formP, MainNoteList), &listBounds);
    WinEraseRectangle(&listBounds, 0);
    listClip = listBounds;
    listClip.extent.x -= 8;
    WinGetClip(&oldClip);
    WinSetClip(&listClip);
    LstDrawList(listP);
    WinSetClip(&oldClip);
}

static void PSScrollMainList(FormType *formP, ListType *listP, ScrollBarPtr barP,
    Int16 newTop)
{
    Int16 visible;
    Int16 maxValue;

    visible = LstGetVisibleItems(listP);
    maxValue = gListCount > (UInt16)visible ? (Int16)(gListCount - (UInt16)visible) : 0;
    if (newTop < 0) {
        newTop = 0;
    }
    if (newTop > maxValue) {
        newTop = maxValue;
    }
    LstSetTopItem(listP, newTop);
    gMainTopItem = newTop;
    LstSetSelection(listP, newTop);
    if (maxValue > 0) {
        SclSetScrollBar(barP, newTop, 0, maxValue, visible);
    }
    PSDrawMainList(formP, listP);
    if (maxValue > 0) {
        SclDrawScrollBar(barP);
    }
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
    ControlType *filterCtl;
    FieldType *countP;
    Char filterKey[PS_FILTER_MAX + 1];
    Char title[PS_TITLE_MAX + 2];
    Char titleKey[PS_TITLE_MAX + 1];
    UInt16 total;
    UInt16 index;
    UInt16 count;
    Int16 visible;
    Int16 maxValue;
    Err err;

    formP = FrmGetFormPtr(MainForm);
    if (formP == NULL) {
        return;
    }
    listP = (ListType *)PSObject(formP, MainNoteList);
    barP = (ScrollBarPtr)PSObject(formP, MainListScrollBar);
    filterCtl = (ControlType *)PSObject(formP, MainFilterButton);
    countP = (FieldType *)PSObject(formP, MainCountField);
    err = PSEngCanonicalize(gFilter, filterKey, sizeof(filterKey));
    if (err != errNone) {
        filterKey[0] = '\0';
    }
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
    count = 0;
    for (index = 0; index < total; index++) {
        if (PSDBGetTitle(index, title, sizeof(title)) != errNone) {
            continue;
        }
        if (filterKey[0] != '\0') {
            Boolean matches;

            matches = false;
            if (PSEngCanonicalize(title, titleKey, sizeof(titleKey)) == errNone &&
                StrStr(titleKey, filterKey) != NULL) {
                matches = true;
            }
            if (!matches && PSDBLoadNote(index, title, sizeof(title), gSearchBody,
                    sizeof(gSearchBody)) == errNone) {
                if (PSEngCanonicalize(gSearchBody, gSearchKey, sizeof(gSearchKey)) == errNone &&
                    StrStr(gSearchKey, filterKey) != NULL) {
                    matches = true;
                }
            }
            if (!matches) {
                continue;
            }
        }
        StrCopy(gListTitles + (UInt32)count * (PS_TITLE_MAX + 1), title);
        gListChoices[count] = gListTitles + (UInt32)count * (PS_TITLE_MAX + 1);
        gListIndices[count] = index;
        count++;
    }
    gListCount = count;
    LstSetListChoices(listP, gListChoices, (Int16)count);
    LstSetSelection(listP, count > 0 ? 0 : -1);
    LstSetTopItem(listP, 0);
    gMainTopItem = 0;
    visible = LstGetVisibleItems(listP);
    maxValue = count > (UInt16)visible ? (Int16)(count - (UInt16)visible) : 0;
    PSSetMainScrollBarVisible(formP, maxValue > 0);
    if (maxValue > 0) {
        SclSetScrollBar(barP, 0, 0, maxValue, visible);
    }
    if (gFilter[0] != '\0') {
        StrIToA(gCountText, (Int32)count);
        StrCat(gCountText, "/");
        StrIToA(gCountText + StrLen(gCountText), (Int32)total);
    } else {
        StrIToA(gCountText, (Int32)count);
        StrCat(gCountText, " notes");
    }
    PSSetField(countP, gCountText, sizeof(gCountText));
    FldDrawField(countP);
    CtlSetLabel(filterCtl, gFilter[0] != '\0' ? "Clear" : "Filter");
    CtlDrawControl(filterCtl);
    PSDrawMainList(formP, listP);
    if (maxValue > 0) {
        SclDrawScrollBar(barP);
    }
}

static Boolean PSLoadNote(UInt16 index, Boolean inNoteForm)
{
    Err err;

    err = PSDBLoadNote(index, gTitle, sizeof(gTitle), gBody, sizeof(gBody));
    if (err != errNone) {
        PSShowError(err);
        return false;
    }
    gCurrentIndex = index;
    gCurrentValid = true;
    if (inNoteForm) {
        PSPopulateNoteForm(FrmGetFormPtr(NoteForm));
    }
    return true;
}

static void PSOpenNote(UInt16 index)
{
    if (!PSLoadNote(index, false)) {
        return;
    }
    PSNavReset();
    FrmGotoForm(NoteForm);
}

static Err PSSaveCurrent(UInt16 *indexP)
{
    FormType *formP;
    Err err;

    if (!gCurrentValid) {
        return PS_ERR_DATABASE;
    }
    formP = FrmGetFormPtr(NoteForm);
    if (formP == NULL) {
        return PS_ERR_DATABASE;
    }
    PSReadField((FieldType *)PSObject(formP, NoteTitleField), gNewTitle, sizeof(gNewTitle));
    PSReadField((FieldType *)PSObject(formP, NoteBodyField), gNewBody, sizeof(gNewBody));
    err = PSDBSaveNote(gCurrentIndex, gNewTitle, gNewBody, indexP);
    if (err == errNone) {
        gCurrentIndex = *indexP;
        StrCopy(gTitle, gNewTitle);
        StrCopy(gBody, gNewBody);
    }
    return err;
}

static void PSFollowLink(const Char *target)
{
    Char targetCopy[PS_TITLE_MAX + 1];
    UInt16 savedIndex;
    UInt16 targetIndex;
    Err err;

    if (target == NULL) {
        return;
    }
    StrNCopy(targetCopy, target, PS_TITLE_MAX);
    targetCopy[PS_TITLE_MAX] = '\0';
    err = PSSaveCurrent(&savedIndex);
    if (err != errNone) {
        PSShowError(err);
        return;
    }
    PSNavPush(gTitle);
    err = PSEngResolveLink(targetCopy, &targetIndex);
    if (err == PS_ERR_NOT_FOUND) {
        if (FrmCustomAlert(AlertCreateNote, targetCopy, NULL, NULL) != 0) {
            return;
        }
        err = PSDBCreateNote(targetCopy, "", &targetIndex);
    }
    if (err != errNone) {
        PSShowError(err);
        return;
    }
    PSLoadNote(targetIndex, true);
}

static void PSGoBack(void)
{
    UInt16 savedIndex;
    UInt16 targetIndex;
    Err err;

    err = PSSaveCurrent(&savedIndex);
    if (err != errNone) {
        PSShowError(err);
        return;
    }
    while (PSNavPop(gNewTitle, sizeof(gNewTitle))) {
        err = PSEngResolveLink(gNewTitle, &targetIndex);
        if (err == errNone) {
            PSLoadNote(targetIndex, true);
            return;
        }
    }
}

static void PSDeleteCurrent(void)
{
    Err err;

    if (!gCurrentValid) {
        return;
    }
    if (FrmAlert(AlertDeleteConfirm) != 0) {
        return;
    }
    err = PSDBDeleteNote(gCurrentIndex);
    if (err != errNone) {
        PSShowError(err);
        return;
    }
    gCurrentValid = false;
    gTitle[0] = '\0';
    gBody[0] = '\0';
    PSNavReset();
    FrmGotoForm(MainForm);
}

static void PSDeleteListSelection(void)
{
    FormType *formP;
    ListType *listP;
    Int16 selection;
    Err err;

    if (gListCount == 0) {
        return;
    }
    formP = FrmGetFormPtr(MainForm);
    listP = (ListType *)PSObject(formP, MainNoteList);
    selection = LstGetSelection(listP);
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
    gCurrentValid = false;
    gTitle[0] = '\0';
    gBody[0] = '\0';
    PSNavReset();
    PSRefreshMain();
}

static Boolean PSEditFilter(Boolean findAndOpen)
{
    FormType *formP;
    FieldType *fieldP;
    UInt16 button;

    formP = FrmInitForm(FilterForm);
    fieldP = (FieldType *)PSObject(formP, FilterField);
    PSSetField(fieldP, gFilter, sizeof(gFilter));
    FldSetMaxChars(fieldP, PS_FILTER_MAX);
    button = FrmDoDialog(formP);
    if (button == FilterOKButton) {
        PSReadField(fieldP, gFilter, sizeof(gFilter));
    } else if (button == FilterClearButton) {
        gFilter[0] = '\0';
    }
    FrmDeleteForm(formP);
    if (button != FilterOKButton && button != FilterClearButton) {
        return false;
    }
    PSRefreshMain();
    if (findAndOpen && gListCount > 0) {
        PSOpenNote(gListIndices[0]);
    }
    return true;
}

static void PSHandleLinkButton(void)
{
    FormType *formP;
    FieldType *bodyP;
    ListType *listP;
    Char target[PS_TITLE_MAX + 1];
    UInt16 cursor;
    UInt16 index;
    Int16 selection;
    UInt16 button;

    if (!gCurrentValid) {
        return;
    }
    formP = FrmGetFormPtr(NoteForm);
    bodyP = (FieldType *)PSObject(formP, NoteBodyField);
    PSReadField(bodyP, gNewBody, sizeof(gNewBody));
    cursor = FldGetInsPtPosition(bodyP);
    if (PSEngLinkAtPosition(gNewBody, cursor, target, sizeof(target)) == errNone) {
        PSFollowLink(target);
        return;
    }
    gLinkCount = PSEngCollectLinks(gNewBody, gLinkTargets, PS_MAX_LINKS);
    if (gLinkCount == 0) {
        FrmAlert(AlertNoLinks);
        return;
    }
    if (gLinkCount == 1) {
        PSFollowLink(gLinkTargets[0]);
        return;
    }
    for (index = 0; index < gLinkCount; index++) {
        gLinkChoices[index] = gLinkTargets[index];
    }
    formP = FrmInitForm(LinkForm);
    listP = (ListType *)PSObject(formP, LinkList);
    LstSetListChoices(listP, gLinkChoices, (Int16)gLinkCount);
    LstSetSelection(listP, 0);
    LstSetTopItem(listP, 0);
    button = FrmDoDialog(formP);
    selection = LstGetSelection(listP);
    FrmDeleteForm(formP);
    if (button == LinkOpenButton && selection >= 0 && selection < (Int16)gLinkCount) {
        PSFollowLink(gLinkTargets[selection]);
    }
}

static void PSNewNote(void)
{
    Char candidate[PS_TITLE_MAX + 2];
    UInt16 existingIndex;
    UInt16 newIndex;
    UInt16 suffix;
    Err err;

    StrCopy(candidate, "Untitled");
    suffix = 1;
    while (PSDBFindByTitle(candidate, &existingIndex) == errNone) {
        suffix++;
        StrCopy(candidate, "Untitled ");
        StrIToA(candidate + 9, (Int32)suffix);
        if (StrLen(candidate) > PS_TITLE_MAX) {
            FrmAlert(AlertInvalidTitle);
            return;
        }
    }
    err = PSDBCreateNote(candidate, "", &newIndex);
    if (err != errNone) {
        PSShowError(err);
        return;
    }
    PSOpenNote(newIndex);
}

static Boolean MainFormHandleEvent(EventType *eventP)
{
    FormType *formP;
    ListType *listP;
    ScrollBarPtr barP;
    Int16 selection;
    Int16 newTop;

    switch (eventP->eType) {
    case frmOpenEvent:
        formP = FrmGetActiveForm();
        FrmDrawForm(formP);
        PSRefreshMain();
        return true;
    case frmUpdateEvent:
        formP = FrmGetActiveForm();
        FrmDrawForm(formP);
        PSRefreshMain();
        return true;
    case ctlSelectEvent:
        switch (eventP->data.ctlSelect.controlID) {
        case MainNewButton:
            PSNewNote();
            return true;
        case MainFindButton:
            PSEditFilter(true);
            return true;
        case MainFilterButton:
            if (gFilter[0] != '\0') {
                gFilter[0] = '\0';
                PSRefreshMain();
            } else {
                PSEditFilter(false);
            }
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
        if (eventP->data.keyDown.chr != vchrPageUp &&
            eventP->data.keyDown.chr != vchrPageDown &&
            eventP->data.keyDown.chr != chrUpArrow &&
            eventP->data.keyDown.chr != chrDownArrow) {
            break;
        }
        formP = FrmGetActiveForm();
        listP = (ListType *)PSObject(formP, MainNoteList);
        barP = (ScrollBarPtr)PSObject(formP, MainListScrollBar);
        if (eventP->data.keyDown.chr == vchrPageUp ||
            eventP->data.keyDown.chr == chrUpArrow) {
            newTop = gMainTopItem - 1;
        } else {
            newTop = gMainTopItem + 1;
        }
        PSScrollMainList(formP, listP, barP, newTop);
        return true;
    case sclRepeatEvent:
        formP = FrmGetActiveForm();
        listP = (ListType *)PSObject(formP, MainNoteList);
        barP = (ScrollBarPtr)PSObject(formP, MainListScrollBar);
        PSScrollMainList(formP, listP, barP, eventP->data.sclRepeat.newValue);
        return true;
    default:
        break;
    }
    return false;
}

static Boolean NoteFormHandleEvent(EventType *eventP)
{
    FormType *formP;
    FieldType *bodyP;
    ScrollBarPtr barP;
    UInt16 newIndex;
    Err err;

    switch (eventP->eType) {
    case frmOpenEvent:
        formP = FrmGetActiveForm();
        FrmDrawForm(formP);
        PSPopulateNoteForm(formP);
        return true;
    case frmUpdateEvent:
        formP = FrmGetActiveForm();
        FrmDrawForm(formP);
        WinDrawLine(PS_SEPARATOR_X1, PS_SEPARATOR_Y, PS_SEPARATOR_X2, PS_SEPARATOR_Y);
        return true;
    case ctlSelectEvent:
        switch (eventP->data.ctlSelect.controlID) {
        case NoteDoneCommand:
            err = PSSaveCurrent(&newIndex);
            if (err != errNone) {
                PSShowError(err);
                return true;
            }
            PSNavReset();
            FrmGotoForm(MainForm);
            return true;
        case NoteLinkButton:
            PSHandleLinkButton();
            return true;
        case NoteBackButton:
            PSGoBack();
            return true;
        default:
            break;
        }
        break;
    case sclRepeatEvent:
        formP = FrmGetActiveForm();
        bodyP = (FieldType *)PSObject(formP, NoteBodyField);
        barP = (ScrollBarPtr)PSObject(formP, NoteBodyScrollBar);
        FldSetScrollPosition(bodyP, eventP->data.sclRepeat.newValue);
        PSUpdateBodyScrollBar(bodyP, barP);
        FldDrawField(bodyP);
        SclDrawScrollBar(barP);
        return true;
    default:
        break;
    }
    return false;
}

static Boolean PSAppHandleEvent(EventType *eventP)
{
    FormType *formP;
    UInt16 formID;

    if (eventP->eType == menuEvent) {
        switch (eventP->data.menu.itemID) {
        case MenuDeleteNote:
            if (FrmGetActiveFormID() == NoteForm) {
                PSDeleteCurrent();
            } else if (FrmGetActiveFormID() == MainForm) {
                PSDeleteListSelection();
            }
            return true;
        case MenuAbout:
            FrmAlert(AlertAbout);
            return true;
        default:
            return false;
        }
    }
    if (eventP->eType != frmLoadEvent) {
        return false;
    }
    formID = eventP->data.frmLoad.formID;
    formP = FrmInitForm(formID);
    FrmSetActiveForm(formP);
    switch (formID) {
    case MainForm:
        FrmSetEventHandler(formP, MainFormHandleEvent);
        break;
    case NoteForm:
        FrmSetEventHandler(formP, NoteFormHandleEvent);
        break;
    default:
        break;
    }
    return true;
}

static void PSEventLoop(void)
{
    EventType event;
    UInt16 menuError;

    do {
        EvtGetEvent(&event, evtWaitForever);
        if (!SysHandleEvent(&event)) {
            if (!MenuHandleEvent(NULL, &event, &menuError)) {
                if (!PSAppHandleEvent(&event)) {
                    FrmDispatchEvent(&event);
                }
            }
        }
    } while (event.eType != appStopEvent);
}

UInt32 PilotMain(UInt16 cmd, MemPtr cmdPBP, UInt16 launchFlags)
{
    Err err;

    (void)cmdPBP;
    (void)launchFlags;
    if (cmd != sysAppLaunchCmdNormalLaunch) {
        return 0;
    }
    err = PSDBOpen();
    if (err != errNone) {
        FrmAlert(AlertSaveFailed);
        return err;
    }
    gCurrentValid = false;
    gFilter[0] = '\0';
    PSNavReset();
    FrmGotoForm(MainForm);
    PSEventLoop();
    FrmCloseAllForms();
    PSFreeList();
    PSDBClose();
    return 0;
}
