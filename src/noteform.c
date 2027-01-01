#include <PalmOS.h>
#include "navkeys.h"
#include "navfocus.h"
#include "navinput.h"
#include "noteform.h"

#include "uistate.h"
#include "uihelp.h"
#include "notesession.h"
#include "db.h"
#include "engine.h"
#include "linkcursor.h"
#include "notecursor.h"
#include "navstate.h"
#include "modallist.h"
#include "resource_ids.h"

static PSLinkCursor sLinkCursor;
static PSLinkSpan sLinkSpans[PS_MAX_LINK_SPANS];
static UInt16 sLinkSpanCount = 0;
static PSNoteCursorSnapshot sBodySnapshot;
static Boolean sObjectFocus = false;
static UInt16 sFocusedObject = 0;
static Char *sInsertLinkTitles = NULL;
static Char **sInsertLinkChoices = NULL;
/* Scratch-only record indices for PSDBCollectTitles; not used after fill. */
static UInt16 *sInsertLinkIndices = NULL;
static UInt16 sInsertLinkTotal = 0;
static UInt16 sInsertLinkCount = 0;
static UInt16 sInsertLinkCategory = dmUnfiledCategory;
static Char sInsertLinkCategoryName[dmCategoryLength];

static FormType *PSNoteFormIfActive(void)
{
    FormType *formP;

    formP = FrmGetFormPtr(NoteForm);
    if (formP == NULL || FrmGetActiveFormID() != NoteForm) {
        return NULL;
    }
    return formP;
}

static void PSSetNoteFocus(FormType *formP, UInt16 fieldID)
{
    UInt16 index;

    if (formP == NULL) {
        return;
    }
    index = FrmGetObjectIndex(formP, fieldID);
    if (FrmGetFocus(formP) != index) {
        FrmSetFocus(formP, index);
    }
}

static void PSCaptureBodySnapshot(FormType *formP, FieldType *bodyP)
{
    UInt16 start;
    UInt16 end;
    UInt16 insPt;
    UInt16 length;

    if (formP == NULL || bodyP == NULL) {
        PSNoteCursorSnapshotReset(&sBodySnapshot);
        return;
    }
    FldGetSelection(bodyP, &start, &end);
    insPt = FldGetInsPtPosition(bodyP);
    length = FldGetTextLength(bodyP);
    PSNoteCursorSnapshotCapture(&sBodySnapshot, gCurrentIndex, start, end,
        insPt, length);
}

static Boolean PSRestoreBodySnapshot(FormType *formP, FieldType *bodyP)
{
    ScrollBarPtr barP;
    UInt16 start;
    UInt16 end;
    UInt16 insPt;
    UInt16 length;
    UInt16 pos;

    if (formP == NULL || bodyP == NULL) {
        return false;
    }
    length = FldGetTextLength(bodyP);
    if (!PSNoteCursorSnapshotRestore(&sBodySnapshot, gCurrentIndex, length,
            &start, &end, &insPt)) {
        pos = FldGetInsPtPosition(bodyP);
        if (pos > length) {
            pos = length;
        }
        start = pos;
        end = pos;
        insPt = pos;
    }
    FldSetSelection(bodyP, start, end);
    FldSetScrollPosition(bodyP, start);
    FldSetInsPtPosition(bodyP, insPt);
    InsPtEnable(true);
    barP = (ScrollBarPtr)PSObject(formP, NoteBodyScrollBar);
    if (barP != NULL) {
        PSUpdateBodyScrollBar(bodyP, barP);
        SclDrawScrollBar(barP);
    }
    FldDrawField(bodyP);
    return true;
}

static void PSExitNoteBodyObjectFocus(FormType *formP, FieldType *bodyP)
{
    if (sLinkCursor.active) {
        PSLinkCursorReset(&sLinkCursor);
        sLinkSpanCount = 0;
        PSRestoreBodySnapshot(formP, bodyP);
    }
    PSNoteCursorSnapshotReset(&sBodySnapshot);
    sObjectFocus = false;
    sFocusedObject = 0;
    PSNavReleaseFocus(formP, NoteBodyField);
    PSSetNoteFocus(formP, NoteBodyField);
    if (bodyP != NULL) {
        FldDrawField(bodyP);
    }
}

static Boolean PSActiveField(FieldType **fieldP, UInt16 *fieldID)
{
    FormType *formP;
    UInt16 focus;
    void *focusP;

    formP = FrmGetActiveForm();
    if (formP == NULL || FrmGetActiveFormID() != NoteForm) {
        return false;
    }
    focus = FrmGetFocus(formP);
    if (focus != noFocus) {
        focusP = FrmGetObjectPtr(formP, focus);
        if (focusP == PSObject(formP, NoteTitleField)) {
            *fieldID = NoteTitleField;
            *fieldP = (FieldType *)focusP;
            return true;
        }
        if (focusP == PSObject(formP, NoteBodyField)) {
            *fieldID = NoteBodyField;
            *fieldP = (FieldType *)focusP;
            return true;
        }
    }
    *fieldID = NoteBodyField;
    *fieldP = (FieldType *)PSObject(formP, NoteBodyField);
    return true;
}

static void PSSyncFieldAfterEdit(FieldType *fieldP, UInt16 fieldID)
{
    FormType *formP;
    ScrollBarPtr barP;

    formP = FrmGetFormPtr(NoteForm);
    FrmSetActiveForm(formP);
    FldRecalculateField(fieldP, true);
    if (fieldID == NoteBodyField) {
        barP = (ScrollBarPtr)PSObject(formP, NoteBodyScrollBar);
        PSUpdateBodyScrollBar(fieldP, barP);
        SclDrawScrollBar(barP);
    }
    PSSetNoteFocus(formP, fieldID);
}

static void PSFocusFieldAt(FieldType *fieldP, UInt16 fieldID, UInt16 pos)
{
    FormType *formP;

    formP = FrmGetFormPtr(NoteForm);
    FrmSetActiveForm(formP);
    PSSetNoteFocus(formP, fieldID);
    FldSetInsPtPosition(fieldP, pos);
    FldGrabFocus(fieldP);
    InsPtEnable(true);
    FldDrawField(fieldP);
}

static void PSFocusFieldSelection(FieldType *fieldP, UInt16 fieldID,
    UInt16 start, UInt16 end)
{
    FormType *formP;

    formP = FrmGetFormPtr(NoteForm);
    FrmSetActiveForm(formP);
    PSSetNoteFocus(formP, fieldID);
    FldGrabFocus(fieldP);
    InsPtEnable(true);
    FldSetSelection(fieldP, start, end);
    FldSetInsPtPosition(fieldP, end);
    FldDrawField(fieldP);
}

static void PSDrawLinkHighlight(FormType *formP, FieldType *bodyP)
{
    (void)formP;
    if (bodyP == NULL) {
        return;
    }
    if (sLinkCursor.active && sLinkCursor.index < sLinkSpanCount) {
        FldSetSelection(bodyP, sLinkSpans[sLinkCursor.index].start,
            sLinkSpans[sLinkCursor.index].end);
    } else {
        FldSetSelection(bodyP, 0, 0);
    }
    FldDrawField(bodyP);
    if (sLinkCursor.active) {
        InsPtEnable(false);
    }
}

static void PSDeactivateLinkCursor(FormType *formP, Boolean redraw)
{
    FieldType *bodyP;

    if (!sLinkCursor.active) {
        return;
    }
    PSLinkCursorReset(&sLinkCursor);
    sLinkSpanCount = 0;
    if (formP == NULL) {
        return;
    }
    bodyP = (FieldType *)PSObject(formP, NoteBodyField);
    if (bodyP == NULL) {
        return;
    }
    FldSetSelection(bodyP, 0, 0);
    InsPtEnable(true);
    if (redraw) {
        FldDrawField(bodyP);
    }
}

static Boolean PSEnterFieldEdit(FormType *formP, UInt16 fieldID)
{
    FieldType *fieldP;

    if (sLinkCursor.active) {
        PSDeactivateLinkCursor(formP, false);
    }
    fieldP = (FieldType *)PSObject(formP, fieldID);
    PSSetNoteFocus(formP, fieldID);
    FldGrabFocus(fieldP);
    InsPtEnable(true);
    FldDrawField(fieldP);
    return true;
}

static void PSScrollToLinkCursor(FormType *formP, FieldType *bodyP,
    ScrollBarPtr barP);

static Boolean PSActivateLinkCursor(FormType *formP, FieldType *bodyP)
{
    ScrollBarPtr barP;
    UInt16 anchor;
    UInt16 selStart;
    UInt16 selEnd;

    PSCaptureBodySnapshot(formP, bodyP);
    PSReadField(bodyP, gNewBody, sizeof(gNewBody));
    sLinkSpanCount = PSEngCollectLinkSpans(gNewBody, sLinkSpans,
        PS_MAX_LINK_SPANS);
    if (sLinkSpanCount == 0) {
        PSLinkCursorReset(&sLinkCursor);
        PSEnterFieldEdit(formP, NoteBodyField);
        return false;
    }
    /* A highlighted match (such as a global Find result) chooses its link
     * without requiring a stylus tap to move the insertion point first. */
    FldGetSelection(bodyP, &selStart, &selEnd);
    if (selStart < selEnd) {
        anchor = selStart;
    } else {
        anchor = FldGetInsPtPosition(bodyP);
    }
    PSLinkCursorActivate(&sLinkCursor, sLinkSpans, sLinkSpanCount, anchor);
    PSSetNoteFocus(formP, NoteBodyField);
    FldGrabFocus(bodyP);
    InsPtEnable(false);
    barP = (ScrollBarPtr)PSObject(formP, NoteBodyScrollBar);
    PSScrollToLinkCursor(formP, bodyP, barP);
    return true;
}

static void PSScrollToLinkCursor(FormType *formP, FieldType *bodyP,
    ScrollBarPtr barP)
{
    PSLinkSpan span;

    if (!sLinkCursor.active || sLinkCursor.index >= sLinkSpanCount) {
        return;
    }
    span = sLinkSpans[sLinkCursor.index];
    FldSetScrollPosition(bodyP, span.start);
    PSUpdateBodyScrollBar(bodyP, barP);
    SclDrawScrollBar(barP);
    PSDrawLinkHighlight(formP, bodyP);
}

static void PSFollowLinkCursor(FormType *formP, FieldType *bodyP)
{
    PSLinkSpan span;
    Char target[PS_TITLE_MAX + 1];
    Boolean wasObjectFocus;
    Err err;

    (void)formP;
    PSReadField(bodyP, gNewBody, sizeof(gNewBody));
    if (!sLinkCursor.active || sLinkCursor.index >= sLinkSpanCount) {
        return;
    }
    span = sLinkSpans[sLinkCursor.index];
    err = PSEngLinkSpanTarget(gNewBody, &span, target, sizeof(target));
    wasObjectFocus = sObjectFocus;
    PSLinkCursorReset(&sLinkCursor);
    sLinkSpanCount = 0;
    PSNoteCursorSnapshotReset(&sBodySnapshot);
    FldSetSelection(bodyP, 0, 0);
    FldDrawField(bodyP);
    InsPtEnable(true);
    if (err == errNone) {
        if (wasObjectFocus) {
            PSExitNoteBodyObjectFocus(formP, bodyP);
        }
        PSFollowLink(target);
    }
}

void PSNoteResetLinkCursor(void)
{
    FormType *formP;
    FieldType *bodyP;

    PSLinkCursorReset(&sLinkCursor);
    sLinkSpanCount = 0;
    PSNoteCursorSnapshotReset(&sBodySnapshot);
    formP = FrmGetFormPtr(NoteForm);
    if (formP != NULL) {
        bodyP = (FieldType *)PSObject(formP, NoteBodyField);
        if (bodyP != NULL) {
            FldSetSelection(bodyP, 0, 0);
            InsPtEnable(true);
        }
    }
    if (sObjectFocus) {
        sFocusedObject = NoteBodyField;
    }
}

static void PSActivateNoteControl(UInt16 controlID)
{
    EventType event;

    MemSet(&event, sizeof(EventType), 0);
    event.eType = ctlSelectEvent;
    event.data.ctlSelect.controlID = controlID;
    (void)PSNoteFormHandleEvent(&event);
}

static Boolean PSActivateNoteFocused(FormType *formP)
{
    FieldType *bodyP;

    switch (sFocusedObject) {
    case NoteBodyField:
        bodyP = (FieldType *)PSObject(formP, NoteBodyField);
        if (sLinkCursor.active) {
            PSFollowLinkCursor(formP, bodyP);
        } else {
            PSActivateLinkCursor(formP, bodyP);
        }
        return true;
    case NoteTitleField:
        PSEnterFieldEdit(formP, NoteTitleField);
        return true;
    case NoteDoneCommand:
    case NoteCategoryTrigger:
    case NoteLinkButton:
    case NoteBackButton:
        PSActivateNoteControl(sFocusedObject);
        return true;
    default:
        return false;
    }
}

void PSApplyEditCommand(UInt16 command)
{
    FieldType *fieldP;
    FormType *formP;
    UInt16 fieldID;
    UInt16 start;
    UInt16 end;
    UInt16 length;

    if (!PSActiveField(&fieldP, &fieldID)) {
        return;
    }
    if (sLinkCursor.active) {
        PSDeactivateLinkCursor(FrmGetFormPtr(NoteForm), true);
    }
    FldGetSelection(fieldP, &start, &end);
    switch (command) {
    case MenuUndo:
        FldUndo(fieldP);
        break;
    case MenuCut:
        if (start == end) {
            return;
        }
        FldCut(fieldP);
        break;
    case MenuCopy:
        if (start == end) {
            return;
        }
        FldCopy(fieldP);
        break;
    case MenuPaste:
        FldPaste(fieldP);
        break;
    case MenuSelectAll:
        length = FldGetTextLength(fieldP);
        if (length == 0) {
            return;
        }
        FldSetSelection(fieldP, 0, length);
        break;
    default:
        return;
    }
    if (command == MenuCopy || command == MenuSelectAll) {
        formP = FrmGetFormPtr(NoteForm);
        PSSetNoteFocus(formP, fieldID);
        FldDrawField(fieldP);
    } else {
        PSSyncFieldAfterEdit(fieldP, fieldID);
    }
}

void PSInsertLinkPlaceholder(void)
{
    enum { linkCursorOffset = 2 };
    FieldType *fieldP;
    UInt16 fieldID;
    UInt16 start;
    UInt16 end;
    UInt16 selectionLen;
    UInt16 newLen;
    UInt16 oldLen;
    UInt16 insertLen;
    Char *insertP;

    if (!PSActiveField(&fieldP, &fieldID)) {
        return;
    }
    if (sLinkCursor.active) {
        PSDeactivateLinkCursor(FrmGetFormPtr(NoteForm), true);
    }
    FldGetSelection(fieldP, &start, &end);
    PSReadField(fieldP, gNewBody, sizeof(gNewBody));
    if (start < end) {
        if (PSEngValidateLinkSelection(gNewBody, start, end) != errNone) {
            FrmAlert(AlertInvalidLink);
            return;
        }
    }
    selectionLen = (UInt16)(end - start);
    newLen = (UInt16)(selectionLen + 4);
    oldLen = FldGetTextLength(fieldP);
    if ((UInt16)(oldLen - selectionLen + newLen) > FldGetMaxChars(fieldP)) {
        FrmAlert(AlertInsertFailed);
        return;
    }
    insertP = (Char *)MemPtrNew((UInt32)newLen + 1);
    insertLen = 0;
    if (insertP != NULL) {
        insertLen = PSEngNewLinkText(gNewBody, start, end, insertP,
            (UInt16)(newLen + 1));
    }
    if (insertLen == 0 || !FldInsert(fieldP, insertP, insertLen)) {
        if (insertP != NULL) {
            MemPtrFree(insertP);
        }
        FrmAlert(AlertInsertFailed);
        return;
    }
    MemPtrFree(insertP);
    PSSyncFieldAfterEdit(fieldP, fieldID);
    if (start < end) {
        PSFocusFieldSelection(fieldP, fieldID, (UInt16)(start + 2),
            (UInt16)(start + 2 + selectionLen));
    } else {
        PSFocusFieldAt(fieldP, fieldID, (UInt16)(start + linkCursorOffset));
    }
}

static UInt16 PSFillInsertLinkChoices(UInt16 category)
{
    UInt16 skipped;
    UInt16 collected;
    UInt16 source;
    UInt16 count;
    Char *title;

    skipped = 0;
    collected = PSDBCollectTitles(category, sInsertLinkTitles,
        PS_TITLE_MAX + 1, sInsertLinkIndices, sInsertLinkTotal, &skipped);
    count = 0;
    for (source = 0; source < collected; source++) {
        title = sInsertLinkTitles + (UInt32)source * (PS_TITLE_MAX + 1);
        if (PSWikilinkUnsafeTitle(title)) {
            continue;
        }
        if (count != source) {
            StrCopy(sInsertLinkTitles + (UInt32)count * (PS_TITLE_MAX + 1),
                title);
        }
        sInsertLinkChoices[count] =
            sInsertLinkTitles + (UInt32)count * (PS_TITLE_MAX + 1);
        count++;
    }
    sInsertLinkCount = count;
    return count;
}

static void PSFreeInsertLinkChoices(void)
{
    if (sInsertLinkIndices != NULL) {
        MemPtrFree(sInsertLinkIndices);
        sInsertLinkIndices = NULL;
    }
    if (sInsertLinkChoices != NULL) {
        MemPtrFree(sInsertLinkChoices);
        sInsertLinkChoices = NULL;
    }
    if (sInsertLinkTitles != NULL) {
        MemPtrFree(sInsertLinkTitles);
        sInsertLinkTitles = NULL;
    }
    sInsertLinkTotal = 0;
    sInsertLinkCount = 0;
}

static void PSInsertLinkRefresh(FormType *formP)
{
    ListType *listP;

    listP = (ListType *)PSObject(formP, InsertLinkList);
    if (listP == NULL) {
        return;
    }
    PSFillInsertLinkChoices(sInsertLinkCategory);
    LstSetListChoices(listP, sInsertLinkChoices, (Int16)sInsertLinkCount);
    LstSetSelection(listP, -1);
    LstSetTopItem(listP, 0);
    LstDrawList(listP);
}

static Boolean PSInsertLinkDialogHandleEvent(EventType *eventP)
{
    FormType *formP;
    UInt16 category;
    Boolean categoryEdited;

    if (eventP == NULL) {
        return false;
    }
    if (eventP->eType == ctlSelectEvent &&
        eventP->data.ctlSelect.controlID == InsertLinkCategoryTrigger) {
        formP = FrmGetFormPtr(InsertLinkForm);
        if (formP == NULL) {
            return PSModalListDialogHandleEvent(eventP);
        }
        category = sInsertLinkCategory;
        categoryEdited = PSDBSelectCategory(formP, InsertLinkCategoryTrigger,
            InsertLinkCategoryList, true, &category, sInsertLinkCategoryName,
            1, categoryDefaultEditCategoryString);
        if (category != dmAllCategories && !PSDBCategoryIsValid(category)) {
            category = dmAllCategories;
        }
        if (categoryEdited || category != sInsertLinkCategory) {
            sInsertLinkCategory = category;
            PSModalListDialogReset(formP);
            PSSetCategoryTriggerLabel(formP, InsertLinkCategoryTrigger,
                category, sInsertLinkCategoryName);
            PSInsertLinkRefresh(formP);
        }
        return true;
    }
    return PSModalListDialogHandleEvent(eventP);
}

void PSInsertLinkMenu(void)
{
    FieldType *fieldP;
    FormType *formP;
    FormType *dialogP;
    ListType *listP;
    Char link[PS_TITLE_MAX + 5];
    UInt16 fieldID;
    UInt16 total;
    UInt16 button;
    UInt16 start;
    UInt16 end;
    UInt16 length;
    UInt16 maxChars;
    Int16 selection;

    if (!PSActiveField(&fieldP, &fieldID)) {
        return;
    }
    if (sLinkCursor.active) {
        PSDeactivateLinkCursor(FrmGetFormPtr(NoteForm), true);
    }
    PSFreeInsertLinkChoices();
    total = PSDBCount();
    if (total == 0) {
        FrmAlert(AlertNoNotes);
        return;
    }
    sInsertLinkTitles = (Char *)MemPtrNew((UInt32)total * (PS_TITLE_MAX + 1));
    sInsertLinkChoices = (Char **)MemPtrNew((UInt32)total * sizeof(Char *));
    sInsertLinkIndices = (UInt16 *)MemPtrNew((UInt32)total * sizeof(UInt16));
    if (sInsertLinkTitles == NULL || sInsertLinkChoices == NULL ||
        sInsertLinkIndices == NULL) {
        PSFreeInsertLinkChoices();
        FrmAlert(AlertSaveFailed);
        return;
    }
    sInsertLinkTotal = total;
    if (PSFillInsertLinkChoices(dmAllCategories) == 0) {
        PSFreeInsertLinkChoices();
        FrmAlert(AlertNoLinkableNotes);
        return;
    }
    dialogP = FrmInitForm(InsertLinkForm);
    listP = (ListType *)PSObject(dialogP, InsertLinkList);
    sInsertLinkCategory = PSDBCategoryOrUnfiled(gNoteCategory);
    PSSetCategoryTriggerLabel(dialogP, InsertLinkCategoryTrigger,
        sInsertLinkCategory, sInsertLinkCategoryName);
    PSInsertLinkRefresh(dialogP);
    PSModalListDialogSetup(dialogP);
    FrmSetEventHandler(dialogP, PSInsertLinkDialogHandleEvent);
    button = FrmDoDialog(dialogP);
    selection = LstGetSelection(listP);
    FrmDeleteForm(dialogP);
    formP = FrmGetFormPtr(NoteForm);
    FrmSetActiveForm(formP);
    FrmUpdateForm(FrmGetFormId(formP), frmRedrawUpdateCode);
    fieldP = (FieldType *)PSObject(formP, fieldID);
    if (!(button == InsertLinkSelectButton || button == InsertLinkList) ||
        selection < 0 || selection >= (Int16)sInsertLinkCount) {
        PSFreeInsertLinkChoices();
        return;
    }
    link[0] = '[';
    link[1] = '[';
    StrCopy(link + 2, sInsertLinkChoices[selection]);
    StrCat(link, "]]");
    PSFreeInsertLinkChoices();
    length = (UInt16)StrLen(link);
    FldGetSelection(fieldP, &start, &end);
    maxChars = FldGetMaxChars(fieldP);
    if ((UInt16)(FldGetTextLength(fieldP) - (end - start) + length) > maxChars) {
        FrmAlert(AlertInsertFailed);
        return;
    }
    if (!FldInsert(fieldP, link, length)) {
        FrmAlert(AlertInsertFailed);
        return;
    }
    PSSyncFieldAfterEdit(fieldP, fieldID);
    PSFocusFieldAt(fieldP, fieldID, (UInt16)(start + length));
}

void PSDeleteCurrent(void)
{
    FormType *formP;
    Err err;

    if (!gCurrentValid) {
        return;
    }
    if (FrmAlert(AlertDeleteConfirm) != 0) {
        return;
    }
    formP = FrmGetFormPtr(NoteForm);
    if (formP != NULL && sLinkCursor.active) {
        PSDeactivateLinkCursor(formP, true);
    }
    PSLinkCursorReset(&sLinkCursor);
    sLinkSpanCount = 0;
    PSNoteCursorSnapshotReset(&sBodySnapshot);
    sObjectFocus = false;
    sFocusedObject = 0;
    err = PSDBDeleteNote(gCurrentIndex);
    if (err != errNone) {
        PSShowError(err);
        return;
    }
    gCurrentValid = false;
    gTitle[0] = '\0';
    gBody[0] = '\0';
    gNoteFresh = false;
    gNoteFreshTitle[0] = '\0';
    PSNavReset();
    PSResetMainState();
    FrmGotoForm(MainForm);
}

static void PSHandleLinkButton(void)
{
    FormType *formP;
    FieldType *bodyP;
    ListType *listP;
    Char target[PS_TITLE_MAX + 1];
    UInt16 cursor;
    UInt16 selStart;
    UInt16 selEnd;
    UInt16 index;
    Int16 selection;
    UInt16 button;

    if (!gCurrentValid) {
        return;
    }
    formP = FrmGetFormPtr(NoteForm);
    if (formP == NULL) {
        return;
    }
    bodyP = (FieldType *)PSObject(formP, NoteBodyField);
    if (bodyP == NULL) {
        return;
    }
    if (sLinkCursor.active) {
        PSDeactivateLinkCursor(formP, true);
    }
    PSReadField(bodyP, gNewBody, sizeof(gNewBody));
    FldGetSelection(bodyP, &selStart, &selEnd);
    if (selStart < selEnd &&
        PSEngLinkSpanAtSelection(gNewBody, selStart, selEnd, target,
            sizeof(target)) == errNone) {
        PSFollowLink(target);
        return;
    }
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
    LstSetSelection(listP, -1);
    LstSetTopItem(listP, 0);
    PSModalListDialogSetup(formP);
    button = FrmDoDialog(formP);
    selection = LstGetSelection(listP);
    FrmDeleteForm(formP);
    formP = FrmGetFormPtr(NoteForm);
    FrmSetActiveForm(formP);
    FrmUpdateForm(FrmGetFormId(formP), frmRedrawUpdateCode);
    if ((button == LinkOpenButton || button == LinkList) &&
        selection >= 0 && selection < (Int16)gLinkCount) {
        PSFollowLink(gLinkTargets[selection]);
    }
}

void PSNewNote(void)
{
    Char candidate[PS_TITLE_MAX + 2];
    UInt16 newIndex;
    Err err;

    err = PSDBNextUntitledTitle(candidate, sizeof(candidate));
    if (err != errNone) {
        PSShowError(err);
        return;
    }
    err = PSDBCreateNote(candidate, "", &newIndex);
    if (err != errNone) {
        PSShowError(err);
        return;
    }
    err = PSDBSetCategory(newIndex, PSDBCategoryOrUnfiled(gMainCategory));
    if (err != errNone) {
        (void)PSDBDeleteNote(newIndex);
        PSShowError(err);
        return;
    }
    PSOpenNote(newIndex);
    StrCopy(gNoteFreshTitle, candidate);
    gNoteFresh = true;
}

Boolean PSNoteFormHandleEvent(EventType *eventP)
{
    FormType *formP;
    FieldType *fieldP;
    FieldType *bodyP;
    ScrollBarPtr barP;
    UInt16 fieldID;
    UInt16 matchPos;
    UInt16 matchLen;
    UInt16 matchEnd;
    UInt16 textLen;
    UInt16 newIndex;
    UInt16 focus;
    Int16 pageLines;
    Int16 step;
    Boolean navEvent;
    PSNavKey navKey;
    Err err;

    switch (eventP->eType) {
    case frmOpenEvent:
        sObjectFocus = false;
        sFocusedObject = 0;
        PSNoteResetLinkCursor();
        formP = FrmGetActiveForm();
        FrmDrawForm(formP);
        PSPopulateNoteForm(formP);
        return true;
    case frmGotoEvent:
        sObjectFocus = false;
        sFocusedObject = 0;
        PSNoteResetLinkCursor();
        formP = FrmGetActiveForm();
        FrmDrawForm(formP);
        if (!PSLoadNote(eventP->data.frmGoto.recordNum, true)) {
            return true;
        }
        fieldID = eventP->data.frmGoto.matchFieldNum == 0 ? NoteTitleField : NoteBodyField;
        fieldP = (FieldType *)PSObject(formP, fieldID);
        matchPos = eventP->data.frmGoto.matchPos;
        matchLen = eventP->data.frmGoto.matchLen;
        textLen = FldGetTextLength(fieldP);
        if (matchPos < textLen) {
            matchEnd = (UInt16)(matchPos + matchLen);
            if (matchEnd > textLen) {
                matchEnd = textLen;
            }
            FldSetSelection(fieldP, matchPos, matchEnd);
        }
        if (fieldID == NoteBodyField) {
            bodyP = fieldP;
            barP = (ScrollBarPtr)PSObject(formP, NoteBodyScrollBar);
            FldSetScrollPosition(bodyP, matchPos);
            PSUpdateBodyScrollBar(bodyP, barP);
            SclDrawScrollBar(barP);
        }
        FrmSetFocus(formP, FrmGetObjectIndex(formP, fieldID));
        FldDrawField(fieldP);
        return true;
    case penDownEvent:
        if (sLinkCursor.active) {
            PSDeactivateLinkCursor(FrmGetActiveForm(), true);
        }
        return false;
    case frmUpdateEvent:
        formP = FrmGetActiveForm();
        FrmDrawForm(formP);
        WinDrawLine(PS_SEPARATOR_X1, PS_SEPARATOR_Y, PS_SEPARATOR_X2, PS_SEPARATOR_Y);
        if (sLinkCursor.active) {
            bodyP = (FieldType *)PSObject(formP, NoteBodyField);
            barP = (ScrollBarPtr)PSObject(formP, NoteBodyScrollBar);
            PSUpdateBodyScrollBar(bodyP, barP);
            SclDrawScrollBar(barP);
            PSDrawLinkHighlight(formP, bodyP);
        }
        return true;
    case frmObjectFocusTakeEvent:
        if (PSNavFocusEvent(eventP)->formID == NoteForm) {
            sObjectFocus = true;
            sFocusedObject = PSNavFocusEvent(eventP)->objectID;
            if (sFocusedObject == NoteBodyField) {
                formP = PSNoteFormIfActive();
                if (formP != NULL) {
                    bodyP = (FieldType *)PSObject(formP, NoteBodyField);
                    PSCaptureBodySnapshot(formP, bodyP);
                } else {
                    PSCaptureBodySnapshot(NULL, NULL);
                }
            } else if (sLinkCursor.active) {
                formP = PSNoteFormIfActive();
                if (formP != NULL) {
                    PSDeactivateLinkCursor(formP, true);
                } else {
                    PSDeactivateLinkCursor(NULL, false);
                }
            }
        }
        return false;
    case frmObjectFocusLostEvent:
        if (PSNavFocusEvent(eventP)->formID != NoteForm ||
            !sObjectFocus ||
            PSNavFocusEvent(eventP)->objectID != sFocusedObject) {
            return false;
        }
        formP = PSNoteFormIfActive();
        if (formP != NULL) {
            focus = FrmGetFocus(formP);
            if (focus != noFocus &&
                focus == FrmGetObjectIndex(formP,
                    PSNavFocusEvent(eventP)->objectID)) {
                return false;
            }
        }
        sObjectFocus = false;
        sFocusedObject = 0;
        if (formP != NULL) {
            PSDeactivateLinkCursor(formP, true);
        } else {
            PSDeactivateLinkCursor(NULL, false);
        }
        return false;
    case ctlSelectEvent:
        switch (eventP->data.ctlSelect.controlID) {
        case NoteDoneCommand:
            formP = PSNoteFormIfActive();
            if (formP != NULL && sLinkCursor.active) {
                PSDeactivateLinkCursor(formP, true);
            }
            PSLinkCursorReset(&sLinkCursor);
            sLinkSpanCount = 0;
            PSNoteCursorSnapshotReset(&sBodySnapshot);
            sObjectFocus = false;
            sFocusedObject = 0;
            err = PSSaveCurrent(&newIndex);
            if (err != errNone) {
                PSShowError(err);
                return true;
            }
            PSNavReset();
            FrmGotoForm(MainForm);
            return true;
        case NoteCategoryTrigger:
            PSSelectNoteCategory();
            return true;
        case NoteLinkButton:
            PSHandleLinkButton();
            return true;
        case NoteBackButton:
            formP = PSNoteFormIfActive();
            if (formP != NULL && sLinkCursor.active) {
                PSDeactivateLinkCursor(formP, true);
            }
            PSLinkCursorReset(&sLinkCursor);
            sLinkSpanCount = 0;
            PSNoteCursorSnapshotReset(&sBodySnapshot);
            sObjectFocus = false;
            sFocusedObject = 0;
            PSGoBack();
            return true;
        default:
            break;
        }
        break;
    case keyDownEvent:
        formP = FrmGetActiveForm();
        bodyP = (FieldType *)PSObject(formP, NoteBodyField);
        barP = (ScrollBarPtr)PSObject(formP, NoteBodyScrollBar);
        pageLines = (Int16)FldGetVisibleLines(bodyP);
        if (pageLines > 1) {
            pageLines--;
        }
        navKey = PSNavDecodeKey((UInt16)eventP->data.keyDown.chr,
            eventP->data.keyDown.keyCode, eventP->data.keyDown.modifiers);
        navEvent = PSNavIsNavEvent((UInt16)eventP->data.keyDown.chr,
            eventP->data.keyDown.keyCode, eventP->data.keyDown.modifiers);
        if (!sObjectFocus && navKey == PS_NAV_KEY_CENTER) {
            if (PSNavFocusObject(formP, NoteBodyField)) {
                sObjectFocus = true;
                sFocusedObject = NoteBodyField;
                PSCaptureBodySnapshot(formP, bodyP);
                return PSActivateNoteFocused(formP);
            }
            break;
        }
        if (sObjectFocus && navKey == PS_NAV_KEY_CENTER) {
            return PSActivateNoteFocused(formP);
        }
        if (sLinkCursor.active &&
            (navKey == PS_NAV_KEY_UP || navKey == PS_NAV_KEY_DOWN)) {
            step = (Int16)(navKey == PS_NAV_KEY_UP ? -1 : 1);
            if (PSLinkCursorStep(&sLinkCursor, step)) {
                PSScrollToLinkCursor(formP, bodyP, barP);
            }
            return true;
        }
        if (sObjectFocus && sFocusedObject == NoteBodyField &&
            !sLinkCursor.active &&
            (navKey == PS_NAV_KEY_UP || navKey == PS_NAV_KEY_DOWN)) {
            PSScrollBodyByLines(bodyP, barP,
                (Int16)(navKey == PS_NAV_KEY_UP ? -1 : 1));
            return true;
        }
        if (sObjectFocus && sFocusedObject == NoteBodyField &&
            navKey == PS_NAV_KEY_LEFT) {
            if (PSNavIsRepeat(eventP->data.keyDown.modifiers)) {
                return true;
            }
            PSExitNoteBodyObjectFocus(formP, bodyP);
            return true;
        }
        if (sLinkCursor.active &&
            (navKey == PS_NAV_KEY_LEFT || navKey == PS_NAV_KEY_RIGHT)) {
            return true;
        }
        if (sLinkCursor.active && navEvent) {
            return true;
        }
        if (sObjectFocus && navEvent) {
            break;
        }
        if (!sObjectFocus && navKey == PS_NAV_KEY_LEFT) {
            if (PSNavIsRepeat(eventP->data.keyDown.modifiers)) {
                return true;
            }
            if (PSNavCanGoBack()) {
                PSActivateNoteControl(NoteBackButton);
            } else {
                PSActivateNoteControl(NoteDoneCommand);
            }
            return true;
        }
        if (!sObjectFocus && navEvent &&
            (navKey == PS_NAV_KEY_LEFT || navKey == PS_NAV_KEY_RIGHT ||
            navKey == PS_NAV_KEY_NONE)) {
            return true;
        }
        switch (eventP->data.keyDown.chr) {
        case chrUpArrow:
            if (sLinkCursor.active) {
                if (PSLinkCursorStep(&sLinkCursor, -1)) {
                    PSScrollToLinkCursor(formP, bodyP, barP);
                }
                return true;
            }
            PSScrollBodyByLines(bodyP, barP, -1);
            return true;
        case chrDownArrow:
            if (sLinkCursor.active) {
                if (PSLinkCursorStep(&sLinkCursor, 1)) {
                    PSScrollToLinkCursor(formP, bodyP, barP);
                }
                return true;
            }
            PSScrollBodyByLines(bodyP, barP, 1);
            return true;
        case vchrPageUp:
            PSScrollBodyByLines(bodyP, barP, (Int16)(-pageLines));
            if (sLinkCursor.active) {
                PSDrawLinkHighlight(formP, bodyP);
            }
            return true;
        case vchrPageDown:
            PSScrollBodyByLines(bodyP, barP, pageLines);
            if (sLinkCursor.active) {
                PSDrawLinkHighlight(formP, bodyP);
            }
            return true;
        default:
            break;
        }
        break;
    case fldChangedEvent:
        if (eventP->data.fldChanged.fieldID != NoteBodyField) {
            break;
        }
        formP = FrmGetActiveForm();
        if (formP == NULL) {
            break;
        }
        if (sLinkCursor.active) {
            PSDeactivateLinkCursor(formP, true);
        }
        bodyP = (FieldType *)PSObject(formP, NoteBodyField);
        barP = (ScrollBarPtr)PSObject(formP, NoteBodyScrollBar);
        PSUpdateBodyScrollBar(bodyP, barP);
        return true;
    case sclRepeatEvent:
        formP = FrmGetActiveForm();
        bodyP = (FieldType *)PSObject(formP, NoteBodyField);
        barP = (ScrollBarPtr)PSObject(formP, NoteBodyScrollBar);
        PSScrollBodyToLine(bodyP, barP, eventP->data.sclRepeat.newValue);
        SclHandleEvent(barP, eventP);
        return true;
    default:
        break;
    }
    return false;
}
