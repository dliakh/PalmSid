#include <PalmOS.h>
#include "app.h"

#include "db.h"
#include "find.h"
#include "mainform.h"
#include "noteform.h"
#include "notesession.h"
#include "navstate.h"
#include "resource_ids.h"
#include "uihelp.h"
#include "uistate.h"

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
        FrmSetEventHandler(formP, PSMainFormHandleEvent);
        break;
    case NoteForm:
        FrmSetEventHandler(formP, PSNoteFormHandleEvent);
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

typedef struct {
    FindParamsPtr findParamsP;
    Char (*words)[maxFindStrLen + 1];
    UInt16 wordCount;
    Boolean done;
    Boolean stopped;
} PSSearchCtx;

static Boolean PSSearchVisit(UInt16 recordNum, const Char *recordP, UInt32 recordSize,
    UInt16 cardNo, LocalID dbID, void *context)
{
    PSSearchCtx *ctx;
    RectangleType bounds;
    UInt16 matchPos;
    UInt16 matchField;
    UInt16 matchLen;
    UInt16 titleLen;

    ctx = (PSSearchCtx *)context;
    if ((recordNum & 0x000f) == 0 && EvtSysEventAvail(true)) {
        ctx->findParamsP->more = true;
        ctx->stopped = true;
        return true;
    }
    if (PSFindRecordMatches(recordP, recordSize, ctx->words, ctx->wordCount,
            &matchPos, &matchField, &matchLen)) {
        ctx->done = FindSaveMatch(ctx->findParamsP, recordNum, matchPos, matchField,
            matchLen, cardNo, dbID);
        if (!ctx->done) {
            titleLen = PSDBTitleLength(recordP, recordSize);
            FindGetLineBounds(ctx->findParamsP, &bounds);
            WinDrawTruncChars(recordP, (Int16)titleLen,
                (Coord)(bounds.topLeft.x + 1), bounds.topLeft.y,
                (Coord)(bounds.extent.x - 2));
            ctx->findParamsP->lineNumber++;
        }
    }
    return ctx->done;
}

static void PSSearch(FindParamsPtr findParamsP)
{
    Char words[maxFindStrLen + 1][maxFindStrLen + 1];
    PSSearchCtx ctx;
    Err err;
    Boolean stopped;

    if (findParamsP == NULL) {
        return;
    }
    ctx.words = words;
    ctx.wordCount = PSFindParseWords(findParamsP->strToFind, words,
        (UInt16)(sizeof(words) / sizeof(words[0])));
    if (ctx.wordCount == 0) {
        findParamsP->more = false;
        return;
    }
    ctx.findParamsP = findParamsP;
    ctx.done = FindDrawHeader(findParamsP, "PalmSid");
    ctx.stopped = false;
    stopped = false;
    err = PSDBVisitSearchRecords(PSSearchVisit, &ctx, &stopped);
    if (err != errNone) {
        findParamsP->more = false;
        return;
    }
    ctx.stopped = stopped;
    if (!ctx.done && !ctx.stopped) {
        findParamsP->more = false;
    }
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
    err = PSDBGetDatabaseIdentity(&dbID, &cardNo);
    if (err != errNone || goToP->dbID != dbID || goToP->dbCardNo != cardNo) {
        FrmAlert(AlertGoToInvalid);
        FrmGotoForm(MainForm);
        return;
    }
    recordNum = goToP->recordNum;
    err = PSDBGetRecordInfo(recordNum, &attributes, &uniqueID);
    if (err != errNone) {
        FrmAlert(AlertGoToInvalid);
        FrmGotoForm(MainForm);
        return;
    }
    err = PSCommitCurrentNote(&savedIndex);
    if (err != errNone) {
        PSShowError(err);
        return;
    }
    err = PSDBFindRecordByID(uniqueID, &index);
    if (err != errNone || index >= PSDBCount()) {
        FrmAlert(AlertGoToInvalid);
        FrmGotoForm(MainForm);
        return;
    }
    if (gMainCategory != dmAllCategories) {
        err = PSDBGetCategory(index, &category);
        if (err == errNone) {
            gMainCategory = PSDBCategoryIsValid(category) ? category : dmAllCategories;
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
        } else {
            if (!PSDBIsOpen()) {
                err = PSDBOpen();
                if (err != errNone) {
                    PSShowError(err);
                    return err;
                }
            }
            PSGoToRecord((GoToParamsPtr)cmdPBP);
        }
    }
    return 0;
}
