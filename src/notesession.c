#include <PalmOS.h>
#include "notesession.h"

#include "uistate.h"
#include "uihelp.h"
#include "db.h"
#include "engine.h"
#include "navigation.h"
#include "navstate.h"
#include "noteform.h"
#include "resource_ids.h"

void PSPopulateNoteForm(FormType *formP)
{
    FieldType *titleP;
    FieldType *bodyP;
    ScrollBarPtr barP;

    if (formP == NULL) {
        return;
    }
    PSNoteResetLinkCursor();
    titleP = (FieldType *)PSObject(formP, NoteTitleField);
    bodyP = (FieldType *)PSObject(formP, NoteBodyField);
    barP = (ScrollBarPtr)PSObject(formP, NoteBodyScrollBar);
    FldSetMaxChars(titleP, PS_TITLE_MAX);
    FldSetMaxChars(bodyP, PS_BODY_MAX);
    PSSetField(titleP, gTitle, sizeof(gTitle));
    PSSetField(bodyP, gBody, sizeof(gBody));
    FldSetInsPtPosition(bodyP, 0);
    if (FrmGetFocus(formP) != FrmGetObjectIndex(formP, NoteBodyField)) {
        FrmSetFocus(formP, FrmGetObjectIndex(formP, NoteBodyField));
    }
    FldDrawField(titleP);
    FldDrawField(bodyP);
    PSSetCategoryTriggerLabel(formP, NoteCategoryTrigger, gNoteCategory, gNoteCategoryName);
    WinDrawLine(PS_SEPARATOR_X1, PS_SEPARATOR_Y, PS_SEPARATOR_X2, PS_SEPARATOR_Y);
    PSUpdateBodyScrollBar(bodyP, barP);
    SclDrawScrollBar(barP);
}

Boolean PSLoadNote(UInt16 index, Boolean inNoteForm)
{
    UInt16 category;
    Err err;

    err = PSDBLoadNote(index, gTitle, sizeof(gTitle), gBody, sizeof(gBody));
    if (err != errNone) {
        PSShowError(err);
        return false;
    }
    if (PSDBGetCategory(index, &category) != errNone) {
        category = dmUnfiledCategory;
    }
    gNoteCategory = PSDBCategoryOrUnfiled(category);
    gCurrentIndex = index;
    gCurrentValid = true;
    gNoteFresh = false;
    gMainHasSelection = true;
    gMainSelectedIndex = index;
    if (inNoteForm) {
        PSPopulateNoteForm(FrmGetFormPtr(NoteForm));
    }
    return true;
}

void PSOpenNote(UInt16 index)
{
    if (!PSLoadNote(index, false)) {
        return;
    }
    PSDBReset();
    PSNavReset();
    FrmGotoForm(NoteForm);
}

Err PSSaveCurrent(UInt16 *indexP)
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
        gNoteFresh = false;
    }
    return err;
}

static void PSFlushCopyTitle(Char *titleBuf, UInt16 titleCap, const Char *title)
{
    UInt16 length;

    if (titleBuf == NULL || titleCap == 0) {
        return;
    }
    length = StrLen(title);
    if (length >= titleCap) {
        length = (UInt16)(titleCap - 1);
    }
    if (length > 0) {
        MemMove(titleBuf, title, length);
    }
    titleBuf[length] = '\0';
}

PSFlushResult PSFlushActiveNote(Boolean allowDelete, Char *titleBuf, UInt16 titleCap)
{
    FormType *formP;
    Char storedTitle[PS_TITLE_MAX + 2];
    UInt16 existingIndex;
    UInt16 newIndex;
    Boolean titleValid;
    Boolean titleUnique;
    Err err;

    if (FrmGetActiveFormID() != NoteForm || !gCurrentValid) {
        if (titleBuf != NULL && titleCap > 0) {
            titleBuf[0] = '\0';
        }
        return PS_FLUSH_NONE;
    }
    formP = FrmGetFormPtr(NoteForm);
    if (formP == NULL) {
        if (titleBuf != NULL && titleCap > 0) {
            titleBuf[0] = '\0';
        }
        return PS_FLUSH_NONE;
    }
    PSReadField((FieldType *)PSObject(formP, NoteTitleField), gNewTitle,
        sizeof(gNewTitle));
    PSReadField((FieldType *)PSObject(formP, NoteBodyField), gNewBody,
        sizeof(gNewBody));
    PSFlushCopyTitle(titleBuf, titleCap, gNewTitle);

    if (allowDelete && gNoteFresh && gNewBody[0] == '\0') {
        err = PSDBGetTitle(gCurrentIndex, storedTitle, sizeof(storedTitle));
        if (err != errNone) {
            return PS_FLUSH_NONE;
        }
        if (gNewTitle[0] == '\0' || StrCompare(gNewTitle, storedTitle) == 0) {
            err = PSDBDeleteNote(gCurrentIndex);
            if (err == errNone) {
                gCurrentValid = false;
                gTitle[0] = '\0';
                gBody[0] = '\0';
                gNoteFresh = false;
                gMainHasSelection = false;
                gMainSelectedIndex = 0;
                return PS_FLUSH_DELETED;
            }
            return PS_FLUSH_NONE;
        }
    }

    titleValid = (Boolean)(PSEngValidateTitle(gNewTitle) == errNone);
    titleUnique = false;
    if (titleValid) {
        err = PSDBFindByTitle(gNewTitle, &existingIndex);
        if (err == PS_ERR_NOT_FOUND ||
            (err == errNone && existingIndex == gCurrentIndex)) {
            titleUnique = true;
        }
    }
    if (titleValid && titleUnique) {
        err = PSDBSaveNote(gCurrentIndex, gNewTitle, gNewBody, &newIndex);
        if (err == errNone) {
            gCurrentIndex = newIndex;
            gMainHasSelection = true;
            gMainSelectedIndex = newIndex;
            StrCopy(gTitle, gNewTitle);
            StrCopy(gBody, gNewBody);
            return PS_FLUSH_SAVED;
        }
        return PS_FLUSH_NONE;
    }

    err = PSDBSaveBody(gCurrentIndex, gNewBody);
    if (err == errNone) {
        StrCopy(gBody, gNewBody);
        return PS_FLUSH_DRAFT;
    }
    return PS_FLUSH_NONE;
}

/* Navigation and GoTo must use the title produced by this save: PSSaveCurrent
   refreshes gTitle from the active form before those callers read it. */
Err PSCommitCurrentNote(UInt16 *indexP)
{
    if (indexP != NULL) {
        *indexP = gCurrentIndex;
    }
    if (!gCurrentValid || FrmGetActiveFormID() != NoteForm) {
        return errNone;
    }
    return PSSaveCurrent(indexP);
}

void PSSelectNoteCategory(void)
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
    categoryEdited = PSDBSelectCategory(formP, NoteCategoryTrigger,
        NoteCategoryList, false, &category, gNoteCategoryName, 1,
        categoryDefaultEditCategoryString);
    category = PSDBCategoryOrUnfiled(category);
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

void PSFollowLink(const Char *target)
{
    Char targetCopy[PS_TITLE_MAX + 1];
    UInt16 savedIndex;
    Err err;

    if (target == NULL) {
        return;
    }
    StrNCopy(targetCopy, target, PS_TITLE_MAX);
    targetCopy[PS_TITLE_MAX] = '\0';
    err = PSCommitCurrentNote(&savedIndex);
    if (err != errNone) {
        PSShowError(err);
        return;
    }
    err = PSNavFollowLink(&gNavLinkOps, targetCopy, gTitle, NULL);
    if (err != errNone) {
        PSShowError(err);
    }
}

void PSGoBack(void)
{
    UInt16 savedIndex;
    UInt16 targetIndex;
    Err err;

    err = PSCommitCurrentNote(&savedIndex);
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
