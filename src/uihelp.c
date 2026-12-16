#include <PalmOS.h>
#include "uihelp.h"

#include "alerts.h"
#include "db.h"
#include "resource_ids.h"

void *PSObject(FormType *formP, UInt16 objectID)
{
    return FrmGetObjectPtr(formP, FrmGetObjectIndex(formP, objectID));
}

void PSSetCategoryTriggerLabel(FormType *formP, UInt16 triggerID, UInt16 category,
    Char *nameP)
{
    ControlType *ctlP;

    if (formP == NULL || nameP == NULL) {
        return;
    }
    if (category == dmAllCategories) {
        StrCopy(nameP, "All");
    } else if (!PSDBCategoryIsValid(category)) {
        nameP[0] = '\0';
    } else {
        PSDBGetCategoryName(category, nameP, dmCategoryLength);
    }
    ctlP = (ControlType *)PSObject(formP, triggerID);
    CategorySetTriggerLabel(ctlP, nameP);
    CtlDrawControl(ctlP);
}

void PSReadField(FieldType *fieldP, Char *buffer, UInt16 bufferCap)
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

void PSSetField(FieldType *fieldP, const Char *text, UInt16 bufferCap)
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

void PSShowError(Err err)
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

static Int16 PSBodyMaxTop(UInt16 textHeight, UInt16 fieldHeight)
{
    return textHeight > fieldHeight ? (Int16)(textHeight - fieldHeight) : 0;
}

static void PSSetBodyScrollBarVisible(FormType *formP, Boolean visible)
{
    RectangleType bounds;
    UInt16 index;

    if (formP == NULL) {
        return;
    }
    index = FrmGetObjectIndex(formP, NoteBodyScrollBar);
    FrmGetObjectBounds(formP, index, &bounds);
    if (visible) {
        FrmShowObject(formP, index);
    } else {
        FrmHideObject(formP, index);
        WinEraseRectangle(&bounds, 0);
    }
}

void PSUpdateBodyScrollBar(FieldType *bodyP, ScrollBarPtr barP)
{
    FormType *formP;
    UInt16 scrollPos;
    UInt16 textHeight;
    UInt16 fieldHeight;
    Int16 maxValue;

    if (bodyP == NULL || barP == NULL) {
        return;
    }
    FldGetScrollValues(bodyP, &scrollPos, &textHeight, &fieldHeight);
    maxValue = PSBodyMaxTop(textHeight, fieldHeight);
    formP = FrmGetFormPtr(NoteForm);
    if (maxValue > 0) {
        SclSetScrollBar(barP, (Int16)scrollPos, 0, maxValue,
            (Int16)FldGetVisibleLines(bodyP));
        PSSetBodyScrollBarVisible(formP, true);
    } else {
        SclSetScrollBar(barP, 0, 0, 0, (Int16)FldGetVisibleLines(bodyP));
        PSSetBodyScrollBarVisible(formP, false);
    }
}

void PSScrollBodyToLine(FieldType *bodyP, ScrollBarPtr barP, Int16 line)
{
    UInt16 scrollPos;
    UInt16 textHeight;
    UInt16 fieldHeight;
    Int16 maxValue;
    Int16 delta;

    if (bodyP == NULL || barP == NULL) {
        return;
    }
    FldGetScrollValues(bodyP, &scrollPos, &textHeight, &fieldHeight);
    maxValue = PSBodyMaxTop(textHeight, fieldHeight);
    if (line < 0) {
        line = 0;
    } else if (line > maxValue) {
        line = maxValue;
    }
    delta = (Int16)(line - (Int16)scrollPos);
    if (delta > 0) {
        FldScrollField(bodyP, (UInt16)delta, winDown);
    } else if (delta < 0) {
        FldScrollField(bodyP, (UInt16)(-delta), winUp);
    }
    PSUpdateBodyScrollBar(bodyP, barP);
}

void PSScrollBodyByLines(FieldType *bodyP, ScrollBarPtr barP, Int16 deltaLines)
{
    UInt16 scrollPos;
    UInt16 textHeight;
    UInt16 fieldHeight;

    if (bodyP == NULL || barP == NULL) {
        return;
    }
    FldGetScrollValues(bodyP, &scrollPos, &textHeight, &fieldHeight);
    PSScrollBodyToLine(bodyP, barP, (Int16)((Int16)scrollPos + deltaLines));
}
