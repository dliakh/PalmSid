#include <PalmOS.h>

#include "app.h"
#include "alerts.h"
#include "db.h"
#include "engine.h"
#include "navigation.h"
#include "resource_ids.h"

static Char gTitle[PS_TITLE_MAX + 2];
static Char gBody[PS_BODY_MAX + 1];
static Char gNewTitle[PS_TITLE_MAX + 2];
static Char gNewBody[PS_BODY_MAX + 1];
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
static Boolean gMainHasSelection;
static UInt16 gMainSelectedIndex;
static UInt16 gMainCategory = dmAllCategories;
static UInt16 gNoteCategory = dmUnfiledCategory;
static Char gMainCategoryName[dmCategoryLength];
static Char gNoteCategoryName[dmCategoryLength];

static void *PSObject(FormType *formP, UInt16 objectID)
{
    return FrmGetObjectPtr(formP, FrmGetObjectIndex(formP, objectID));
}

static void PSSetCategoryTriggerLabel(FormType *formP, UInt16 triggerID, UInt16 category,
    Char *nameP)
{
    ControlType *ctlP;

    if (formP == NULL || nameP == NULL) {
        return;
    }
    if (category == dmAllCategories) {
        StrCopy(nameP, "All");
    } else if (category >= dmRecNumCategories) {
        nameP[0] = '\0';
    } else {
        CategoryGetName(PSDBDatabaseRef(), category, nameP);
    }
    ctlP = (ControlType *)PSObject(formP, triggerID);
    CategorySetTriggerLabel(ctlP, nameP);
    CtlDrawControl(ctlP);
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
    switch (PSAlertForError(err)) {
    case PS_ALERT_DUPLICATE_TITLE:
        FrmAlert(AlertDuplicateTitle);
        break;
    case PS_ALERT_INVALID_TITLE:
        FrmAlert(AlertInvalidTitle);
        break;
    case PS_ALERT_BODY_TOO_LONG:
        FrmAlert(AlertBodyTooLong);
        break;
    case PS_ALERT_NOTE_NOT_FOUND:
        FrmAlert(AlertNoteNotFound);
        break;
    case PS_ALERT_DATABASE:
        FrmAlert(AlertDatabaseError);
        break;
    case PS_ALERT_NO_LINKS:
        FrmAlert(AlertNoLinks);
        break;
    case PS_ALERT_INVALID_LINK:
        FrmAlert(AlertInvalidLink);
        break;
    case PS_ALERT_INVALID_CATEGORY:
        FrmAlert(AlertInvalidCategory);
        break;
    case PS_ALERT_UNSUPPORTED_DATABASE:
        FrmAlert(AlertUnsupportedDatabase);
        break;
    case PS_ALERT_CORRUPT_DATABASE:
        FrmAlert(AlertCorruptDatabase);
        break;
    case PS_ALERT_RESTORE_FAILED:
        FrmAlert(AlertRestoreFailed);
        break;
    case PS_ALERT_SAVE_FAILED:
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
    FrmSetFocus(formP, FrmGetObjectIndex(formP, fieldID));
}

static void PSFocusFieldAt(FieldType *fieldP, UInt16 fieldID, UInt16 pos)
{
    FormType *formP;

    formP = FrmGetFormPtr(NoteForm);
    FrmSetActiveForm(formP);
    FrmSetFocus(formP, FrmGetObjectIndex(formP, fieldID));
    FldSetInsPtPosition(fieldP, pos);
    FldGrabFocus(fieldP);
    InsPtEnable(true);
    FldDrawField(fieldP);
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
    PSSetCategoryTriggerLabel(formP, NoteCategoryTrigger, gNoteCategory, gNoteCategoryName);
    WinDrawLine(PS_SEPARATOR_X1, PS_SEPARATOR_Y, PS_SEPARATOR_X2, PS_SEPARATOR_Y);
    PSUpdateBodyScrollBar(bodyP, barP);
    SclDrawScrollBar(barP);
    FrmSetFocus(formP, FrmGetObjectIndex(formP, NoteBodyField));
}

static void PSDrawMainList(FormType *formP, ListType *listP)
{
    RectangleType listBounds;

    FrmGetObjectBounds(formP, FrmGetObjectIndex(formP, MainNoteList), &listBounds);
    WinEraseRectangle(&listBounds, 0);
    LstDrawList(listP);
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

static void PSResetMainState(void)
{
    gMainTopItem = 0;
    gMainHasSelection = false;
    gMainSelectedIndex = 0;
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

    formP = FrmGetFormPtr(MainForm);
    if (formP == NULL) {
        return;
    }
    listP = (ListType *)PSObject(formP, MainNoteList);
    barP = (ScrollBarPtr)PSObject(formP, MainListScrollBar);
    listP->attr.hasScrollBar = 1;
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
    selectedRow = PSFindMainRow(gMainSelectedIndex);
    if (gMainHasSelection && selectedRow < 0) {
        gMainHasSelection = false;
        gMainSelectedIndex = 0;
    }
    if (gMainHasSelection) {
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
    LstSetSelection(listP, gMainHasSelection ? selectedRow : -1);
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
    categoryEdited = CategorySelect(PSDBDatabaseRef(), formP, MainCategoryTrigger,
        MainCategoryList, true, &category, gMainCategoryName, 1,
        categoryDefaultEditCategoryString);
    if (category != dmAllCategories && category >= dmRecNumCategories) {
        category = dmAllCategories;
    }
    if (categoryEdited || category != gMainCategory) {
        gMainCategory = category;
        PSResetMainState();
        PSRefreshMain();
    }
}

static Boolean PSLoadNote(UInt16 index, Boolean inNoteForm)
{
    UInt16 category;
    Err err;

    err = PSDBLoadNote(index, gTitle, sizeof(gTitle), gBody, sizeof(gBody));
    if (err != errNone) {
        PSShowError(err);
        return false;
    }
    if (PSDBGetCategory(index, &category) != errNone || category >= dmRecNumCategories) {
        category = dmUnfiledCategory;
    }
    gNoteCategory = category;
    gCurrentIndex = index;
    gCurrentValid = true;
    gMainHasSelection = true;
    gMainSelectedIndex = index;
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
    PSDBReset();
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
        gMainHasSelection = true;
        gMainSelectedIndex = *indexP;
        StrCopy(gTitle, gNewTitle);
        StrCopy(gBody, gNewBody);
    }
    return err;
}

static void PSSelectNoteCategory(void)
{
    FormType *formP;
    UInt16 category;
    Boolean categoryEdited;
    Err err;

    formP = FrmGetActiveForm();
    if (formP == NULL || !gCurrentValid) {
        return;
    }
    category = gNoteCategory;
    categoryEdited = CategorySelect(PSDBDatabaseRef(), formP, NoteCategoryTrigger,
        NoteCategoryList, false, &category, gNoteCategoryName, 1,
        categoryDefaultEditCategoryString);
    if (category >= dmRecNumCategories) {
        category = dmUnfiledCategory;
    }
    if (categoryEdited || category != gNoteCategory) {
        err = PSDBSetCategory(gCurrentIndex, category);
        if (err == errNone) {
            gNoteCategory = category;
        } else {
            PSShowError(err);
        }
    }
    PSSetCategoryTriggerLabel(formP, NoteCategoryTrigger, gNoteCategory, gNoteCategoryName);
}

static Boolean PSConfirmCreateNote(const Char *target)
{
    return (Boolean)(FrmCustomAlert(AlertCreateNote, target, NULL, NULL) == 0);
}

static Err PSCreateNoteForNavigation(const Char *target, UInt16 *indexP)
{
    return PSDBCreateNote(target, "", indexP);
}

static Err PSLoadNoteForNavigation(UInt16 index)
{
    return PSLoadNote(index, true) ? errNone : PS_ERR_DATABASE;
}

static const PSNavLinkOps gNavLinkOps = {
    PSEngResolveLink,
    PSConfirmCreateNote,
    PSCreateNoteForNavigation,
    PSLoadNoteForNavigation,
    PSNavPush
};

static void PSFollowLink(const Char *target)
{
    Char targetCopy[PS_TITLE_MAX + 1];
    UInt16 savedIndex;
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
    err = PSNavFollowLink(&gNavLinkOps, targetCopy, gTitle, NULL);
    if (err != errNone) {
        PSShowError(err);
    }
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

static void PSApplyEditCommand(UInt16 command)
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
        FrmSetFocus(formP, FrmGetObjectIndex(formP, fieldID));
        FldDrawField(fieldP);
    } else {
        PSSyncFieldAfterEdit(fieldP, fieldID);
    }
}

static void PSInsertLinkPlaceholder(void)
{
    enum { linkCursorOffset = 2 };
    static const Char placeholder[] = "[[]]";
    FieldType *fieldP;
    UInt16 fieldID;
    UInt16 start;
    UInt16 end;
    UInt16 length;

    if (!PSActiveField(&fieldP, &fieldID)) {
        return;
    }
    length = (UInt16)(sizeof(placeholder) - 1);
    FldGetSelection(fieldP, &start, &end);
    if ((UInt16)(FldGetTextLength(fieldP) - (end - start) + length) >
        FldGetMaxChars(fieldP)) {
        FrmAlert(AlertInsertFailed);
        return;
    }
    if (!FldInsert(fieldP, placeholder, length)) {
        FrmAlert(AlertInsertFailed);
        return;
    }
    PSSyncFieldAfterEdit(fieldP, fieldID);
    PSFocusFieldAt(fieldP, fieldID, (UInt16)(start + linkCursorOffset));
}

static void PSInsertLinkMenu(void)
{
    FieldType *fieldP;
    FormType *formP;
    FormType *dialogP;
    ListType *listP;
    Char title[PS_TITLE_MAX + 2];
    Char link[PS_TITLE_MAX + 5];
    Char *titles;
    Char **choices;
    UInt16 fieldID;
    UInt16 total;
    UInt16 index;
    UInt16 count;
    UInt16 button;
    UInt16 start;
    UInt16 end;
    UInt16 length;
    UInt16 maxChars;
    Int16 selection;

    if (!PSActiveField(&fieldP, &fieldID)) {
        return;
    }
    total = PSDBCount();
    if (total == 0) {
        FrmAlert(AlertNoNotes);
        return;
    }
    titles = (Char *)MemPtrNew((UInt32)total * (PS_TITLE_MAX + 1));
    choices = (Char **)MemPtrNew((UInt32)total * sizeof(Char *));
    if (titles == NULL || choices == NULL) {
        if (choices != NULL) {
            MemPtrFree(choices);
        }
        if (titles != NULL) {
            MemPtrFree(titles);
        }
        FrmAlert(AlertSaveFailed);
        return;
    }
    count = 0;
    for (index = 0; index < total; index++) {
        if (PSDBGetTitle(index, title, sizeof(title)) != errNone) {
            continue;
        }
        StrCopy(titles + (UInt32)count * (PS_TITLE_MAX + 1), title);
        choices[count] = titles + (UInt32)count * (PS_TITLE_MAX + 1);
        count++;
    }
    if (count == 0) {
        MemPtrFree(choices);
        MemPtrFree(titles);
        FrmAlert(AlertNoNotes);
        return;
    }
    dialogP = FrmInitForm(InsertLinkForm);
    listP = (ListType *)PSObject(dialogP, InsertLinkList);
    LstSetListChoices(listP, choices, (Int16)count);
    LstSetSelection(listP, -1);
    LstSetTopItem(listP, 0);
    button = FrmDoDialog(dialogP);
    selection = LstGetSelection(listP);
    FrmDeleteForm(dialogP);
    formP = FrmGetFormPtr(NoteForm);
    FrmSetActiveForm(formP);
    fieldP = (FieldType *)PSObject(formP, fieldID);
    if (button != InsertLinkSelectButton || selection < 0 || selection >= (Int16)count) {
        MemPtrFree(choices);
        MemPtrFree(titles);
        return;
    }
    link[0] = '[';
    link[1] = '[';
    StrCopy(link + 2, choices[selection]);
    StrCat(link, "]]");
    length = (UInt16)StrLen(link);
    FldGetSelection(fieldP, &start, &end);
    maxChars = FldGetMaxChars(fieldP);
    if ((UInt16)(FldGetTextLength(fieldP) - (end - start) + length) > maxChars) {
        FrmAlert(AlertInsertFailed);
        MemPtrFree(choices);
        MemPtrFree(titles);
        return;
    }
    if (!FldInsert(fieldP, link, length)) {
        FrmAlert(AlertInsertFailed);
        MemPtrFree(choices);
        MemPtrFree(titles);
        return;
    }
    PSSyncFieldAfterEdit(fieldP, fieldID);
    PSFocusFieldAt(fieldP, fieldID, (UInt16)(start + length));
    MemPtrFree(choices);
    MemPtrFree(titles);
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
    PSResetMainState();
    FrmGotoForm(MainForm);
}

static void PSDeleteListSelection(void)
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
    Boolean upward;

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
        if (gMainHasSelection) {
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
        return true;
    default:
        break;
    }
    return false;
}

static Boolean NoteFormHandleEvent(EventType *eventP)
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
    Err err;

    switch (eventP->eType) {
    case frmOpenEvent:
        formP = FrmGetActiveForm();
        FrmDrawForm(formP);
        PSPopulateNoteForm(formP);
        return true;
    case frmGotoEvent:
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
        case NoteCategoryTrigger:
            PSSelectNoteCategory();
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
        case MenuNewLinkPlaceholder:
            if (FrmGetActiveFormID() == NoteForm) {
                PSInsertLinkPlaceholder();
            }
            return true;
        case MenuInsertLink:
            if (FrmGetActiveFormID() == NoteForm) {
                PSInsertLinkMenu();
            }
            return true;
        case MenuUndo:
        case MenuCut:
        case MenuCopy:
        case MenuPaste:
        case MenuSelectAll:
            if (FrmGetActiveFormID() == NoteForm) {
                PSApplyEditCommand(eventP->data.menu.itemID);
            }
            return true;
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

static Boolean PSFindIsSpace(UInt8 c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == 0x0b;
}

static Boolean PSFindIsWordByte(UInt8 c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c >= 0x80;
}

static Boolean PSFindIsBoundary(const Char *textP, UInt32 pos)
{
    if (pos == 0) {
        return true;
    }
    return !PSFindIsWordByte((UInt8)textP[pos - 1]);
}

static UInt16 PSFindParseWords(const Char *sourceP,
    Char words[][maxFindStrLen + 1], UInt16 maxWords)
{
    UInt16 count;
    UInt16 index;
    UInt16 length;
    UInt8 c;

    count = 0;
    index = 0;
    length = 0;
    if (sourceP == NULL) {
        return 0;
    }
    while (sourceP[index] != '\0' && count < maxWords) {
        c = (UInt8)sourceP[index++];
        if (PSFindIsSpace(c)) {
            if (length > 0) {
                words[count][length] = '\0';
                count++;
                length = 0;
            }
        } else if (length < maxFindStrLen) {
            words[count][length++] = (Char)c;
        }
    }
    if (length > 0 && count < maxWords) {
        words[count][length] = '\0';
        count++;
    }
    return count;
}

static UInt16 PSFindTitleLength(const Char *recordP, UInt32 recordSize)
{
    UInt32 length;

    for (length = 0; length < recordSize && recordP[length] != '\0'; length++) {
    }
    return (UInt16)length;
}

static Boolean PSFindWordInField(const Char *fieldP, const Char *wordP,
    UInt16 *posP, UInt16 *lenP)
{
    UInt32 fieldLen;
    UInt32 base;
    UInt32 found;
    UInt32 pos;
    UInt16 length;

    if (fieldP == NULL || wordP == NULL || wordP[0] == '\0' || posP == NULL || lenP == NULL) {
        return false;
    }
    fieldLen = (UInt32)StrLen(fieldP);
    base = 0;
    while (base < fieldLen) {
        if (!TxtFindString(fieldP + base, wordP, &found, &length)) {
            return false;
        }
        if (found > fieldLen - base || length > fieldLen - base - found) {
            return false;
        }
        pos = base + found;
        if (PSFindIsBoundary(fieldP, pos)) {
            *posP = (UInt16)pos;
            *lenP = length;
            return true;
        }
        if (pos >= fieldLen) {
            return false;
        }
        base = pos + 1;
    }
    return false;
}

static Boolean PSFindMatchRecord(const Char *titleP, const Char *bodyP,
    Char words[][maxFindStrLen + 1], UInt16 wordCount, UInt16 *posP,
    UInt16 *fieldP, UInt16 *lenP)
{
    UInt16 wordIndex;
    UInt16 pos;
    UInt16 length;
    UInt16 field;

    for (wordIndex = 0; wordIndex < wordCount; wordIndex++) {
        if (PSFindWordInField(titleP, words[wordIndex], &pos, &length)) {
            field = 0;
        } else if (PSFindWordInField(bodyP, words[wordIndex], &pos, &length)) {
            field = 1;
        } else {
            return false;
        }
        if (wordIndex == 0) {
            *posP = pos;
            *fieldP = field;
            *lenP = length;
        }
    }
    return true;
}

static void PSSearch(FindParamsPtr findParamsP)
{
    Char words[maxFindStrLen + 1][maxFindStrLen + 1];
    Char emptyBody[1];
    DmSearchStateType searchState;
    RectangleType bounds;
    UInt16 cardNo;
    LocalID dbID;
    UInt16 recordNum;
    UInt16 wordCount;
    UInt16 matchPos;
    UInt16 matchField;
    UInt16 matchLen;
    UInt16 titleLen;
    UInt32 recordSize;
    Boolean done;
    Boolean stopped;
    Err err;
    DmOpenRef dbP;
    MemHandle recordH;
    Char *recordP;
    Char *titleP;
    Char *bodyP;

    if (findParamsP == NULL) {
        return;
    }
    wordCount = PSFindParseWords(findParamsP->strToFind, words,
        (UInt16)(sizeof(words) / sizeof(words[0])));
    if (wordCount == 0) {
        findParamsP->more = false;
        return;
    }
    err = DmGetNextDatabaseByTypeCreator(true, &searchState, PS_DB_TYPE, PS_DB_CREATOR,
        true, &cardNo, &dbID);
    if (err != errNone) {
        findParamsP->more = false;
        return;
    }
    dbP = DmOpenDatabase(cardNo, dbID, findParamsP->dbAccesMode);
    if (dbP == NULL) {
        findParamsP->more = false;
        return;
    }
    done = FindDrawHeader(findParamsP, "PalmSid");
    stopped = false;
    emptyBody[0] = '\0';
    recordNum = findParamsP->recordNum;
    while (!done) {
        if ((recordNum & 0x000f) == 0 && EvtSysEventAvail(true)) {
            findParamsP->more = true;
            stopped = true;
            break;
        }
        recordH = DmQueryNextInCategory(dbP, &recordNum, dmAllCategories);
        if (recordH == NULL) {
            break;
        }
        recordP = (Char *)MemHandleLock(recordH);
        if (recordP != NULL) {
            recordSize = (UInt32)MemHandleSize(recordH);
            titleLen = PSFindTitleLength(recordP, recordSize);
            titleP = recordP;
            bodyP = titleLen + 1 < recordSize ? recordP + titleLen + 1 : emptyBody;
            if (PSFindMatchRecord(titleP, bodyP, words, wordCount,
                    &matchPos, &matchField, &matchLen)) {
                done = FindSaveMatch(findParamsP, recordNum, matchPos, matchField,
                    matchLen, cardNo, dbID);
                if (!done) {
                    FindGetLineBounds(findParamsP, &bounds);
                    WinDrawTruncChars(titleP, (Int16)StrLen(titleP),
                        (Coord)(bounds.topLeft.x + 1), bounds.topLeft.y,
                        (Coord)(bounds.extent.x - 2));
                    findParamsP->lineNumber++;
                }
            }
            MemHandleUnlock(recordH);
        }
        recordNum++;
    }
    if (!done && !stopped) {
        findParamsP->more = false;
    }
    DmCloseDatabase(dbP);
}

static Err PSStartApplication(void)
{
    Err err;

    err = PSDBOpen();
    if (err != errNone) {
        PSShowError(err);
        return err;
    }
    gCurrentValid = false;
    gMainCategory = dmAllCategories;
    gNoteCategory = dmUnfiledCategory;
    PSResetMainState();
    PSNavReset();
    return errNone;
}

static void PSStopApplication(void)
{
    FrmCloseAllForms();
    PSFreeList();
    PSDBClose();
}

static void PSGoToRecord(GoToParamsPtr goToP)
{
    UInt16 cardNo;
    LocalID dbID;
    UInt16 recordNum;
    UInt16 attributes;
    UInt16 index;
    UInt16 category;
    UInt16 savedIndex;
    UInt32 uniqueID;
    EventType event;
    Err err;

    if (goToP == NULL) {
        return;
    }
    err = DmOpenDatabaseInfo(PSDBDatabaseRef(), &dbID, NULL, NULL, &cardNo, NULL);
    if (err != errNone || goToP->dbID != dbID || goToP->dbCardNo != cardNo) {
        FrmAlert(AlertGoToInvalid);
        FrmGotoForm(MainForm);
        return;
    }
    recordNum = goToP->recordNum;
    err = DmRecordInfo(PSDBDatabaseRef(), recordNum, &attributes, &uniqueID, NULL);
    if (err != errNone) {
        FrmAlert(AlertGoToInvalid);
        FrmGotoForm(MainForm);
        return;
    }
    if (gCurrentValid && FrmGetActiveFormID() == NoteForm) {
        err = PSSaveCurrent(&savedIndex);
        if (err != errNone) {
            PSShowError(err);
            return;
        }
    }
    err = DmFindRecordByID(PSDBDatabaseRef(), uniqueID, &index);
    if (err != errNone || index >= PSDBCount()) {
        FrmAlert(AlertGoToInvalid);
        FrmGotoForm(MainForm);
        return;
    }
    if (gMainCategory != dmAllCategories) {
        err = DmRecordInfo(PSDBDatabaseRef(), index, &attributes, NULL, NULL);
        if (err == errNone) {
            category = (UInt16)(attributes & dmRecAttrCategoryMask);
            gMainCategory = category < dmRecNumCategories ? category : dmAllCategories;
        }
    }
    FrmCloseAllForms();
    MemSet(&event, sizeof(EventType), 0);
    event.eType = frmLoadEvent;
    event.data.frmLoad.formID = NoteForm;
    EvtAddEventToQueue(&event);
    event.eType = frmGotoEvent;
    event.data.frmGoto.formID = NoteForm;
    event.data.frmGoto.recordNum = index;
    event.data.frmGoto.matchPos = goToP->matchPos;
    event.data.frmGoto.matchLen = (UInt16)goToP->matchCustom;
    event.data.frmGoto.matchFieldNum = goToP->matchFieldNum;
    event.data.frmGoto.matchCustom = goToP->matchCustom;
    EvtAddEventToQueue(&event);
}

UInt32 PilotMain(UInt16 cmd, MemPtr cmdPBP, UInt16 launchFlags)
{
    Err err;

    if (cmd == sysAppLaunchCmdNormalLaunch) {
        err = PSStartApplication();
        if (err != errNone) {
            return err;
        }
        FrmGotoForm(MainForm);
        PSEventLoop();
        PSStopApplication();
    } else if (cmd == sysAppLaunchCmdFind) {
        PSSearch((FindParamsPtr)cmdPBP);
    } else if (cmd == sysAppLaunchCmdGoTo) {
        if (launchFlags & sysAppLaunchFlagNewGlobals) {
            err = PSStartApplication();
            if (err != errNone) {
                return err;
            }
            PSGoToRecord((GoToParamsPtr)cmdPBP);
            PSEventLoop();
            PSStopApplication();
        } else if (PSDBIsOpen()) {
            PSGoToRecord((GoToParamsPtr)cmdPBP);
        }
    }
    return 0;
}
