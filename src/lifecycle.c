#include <PalmOS.h>
#include "app.h"

#include "appstate.h"
#include "db.h"
#include "find.h"
#include "mainform.h"
#include "noteform.h"
#include "notesession.h"
#include "navstate.h"
#include "resource_ids.h"
#include "uihelp.h"
#include "uistate.h"

static UInt16 sStartupFormID = MainForm;
static PSNavPersistState sNavPersist;

/* Builds the About dialog version line ("Version <tver string>"). Reads
 * the same tver resource (ID 1000) that the Launcher shows in Info, so
 * the in-app and launcher versions never diverge. bufferSize must be at
 * least 16; VERSION is enforced as MAJOR.MINOR.PATCH by check-version. */
static void PSBuildAboutVersion(Char *buffer, UInt16 bufferSize)
{
    MemHandle versionH;
    Char *versionP;
    UInt16 dstLen;
    UInt16 srcLen;

    StrCopy(buffer, "Version ");
    dstLen = StrLen(buffer);
    versionH = DmGetResource(PS_TVER_TYPE, PS_TVER_ID);
    if (versionH == NULL) {
        StrCat(buffer, "?");
        return;
    }
    versionP = MemHandleLock(versionH);
    if (versionP != NULL) {
        srcLen = 0;
        while (versionP[srcLen] != '\0'
                && (UInt16)(dstLen + srcLen + 1) < bufferSize) {
            srcLen++;
        }
        MemMove(buffer + dstLen, versionP, srcLen);
        buffer[dstLen + srcLen] = '\0';
        MemHandleUnlock(versionH);
    }
    DmReleaseResource(versionH);
}

/* Standard About dialog: 156x156 at (2,2), title "About PalmSid",
 * centered OK button, no Cancel (UI Guidelines ch. 3 "About Dialogs",
 * Table 3.6). Modal, via the same FrmDoDialog pattern as the pickers. */
static void PSShowAboutDialog(void)
{
    FormType *previousFormP;
    FormType *dialogP;
    FieldType *fieldP;
    Char versionText[32];

    previousFormP = FrmGetActiveForm();
    PSBuildAboutVersion(versionText, sizeof(versionText));
    dialogP = FrmInitForm(AboutForm);
    fieldP = (FieldType *)PSObject(dialogP, AboutVersionField);
    PSSetField(fieldP, versionText, sizeof(versionText));
    FldDrawField(fieldP);
    fieldP = (FieldType *)PSObject(dialogP, AboutCopyrightField);
    PSSetField(fieldP, PS_ABOUT_LICENSE, sizeof(PS_ABOUT_LICENSE));
    FldDrawField(fieldP);
    fieldP = (FieldType *)PSObject(dialogP, AboutSupportField);
    PSSetField(fieldP, PS_ABOUT_SUPPORT, sizeof(PS_ABOUT_SUPPORT));
    FldDrawField(fieldP);
    FrmDoDialog(dialogP);
    FrmDeleteForm(dialogP);
    if (previousFormP != NULL) {
        FrmSetActiveForm(previousFormP);
        FrmUpdateForm(FrmGetFormId(previousFormP), frmRedrawUpdateCode);
    }
}

static Boolean PSAppHandleEvent(EventType *eventP)
{
    FormType *formP;
    UInt16 formID;
    UInt16 focus;

    if (eventP->eType == menuCmdBarOpenEvent) {
        formID = FrmGetActiveFormID();
        if (formID == MainForm || formID == NoteForm) {
            formP = FrmGetActiveForm();
            if (formP != NULL &&
                    !eventP->data.menuCmdBarOpen.preventFieldButtons) {
                focus = FrmGetFocus(formP);
                if (focus != noFocus &&
                        FrmGetObjectType(formP, focus) == frmFieldObj) {
                    /* Let the field manager add its native edit buttons
                     * before Delete is added to their right, then suppress
                     * its later duplicate additions during form dispatch. */
                    FldHandleEvent(
                        (FieldType *)FrmGetObjectPtr(formP, focus), eventP);
                    eventP->data.menuCmdBarOpen.preventFieldButtons = true;
                }
            }
            MenuCmdBarAddButton(menuCmdBarOnRight, BarDeleteBitmap,
                menuCmdBarResultMenuItem, MenuDeleteNote, NULL);
        }
        return false;
    }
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
        case MenuHelp:
            FrmHelp(HelpOverviewText);
            return true;
        case MenuAbout:
            PSShowAboutDialog();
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
    if (PSFindShouldYield(recordNum, EvtSysEventAvail(true))) {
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

static void PSSearch(Boolean reuseOpenDB, FindParamsPtr findParamsP)
{
    Char words[maxFindStrLen + 1][maxFindStrLen + 1];
    PSSearchCtx ctx;
    Err err;
    Boolean stopped;

    if (findParamsP == NULL) {
        return;
    }
    ctx.words = words;
    /* strToFind is preconverted with Palm's caseless-value table, not plain
     * lowercase ASCII; parse strAsTyped so PSFindFold matches stored text. */
    ctx.wordCount = PSFindParseWords(findParamsP->strAsTyped, words,
        (UInt16)(sizeof(words) / sizeof(words[0])));
    if (ctx.wordCount == 0) {
        findParamsP->more = false;
        return;
    }
    ctx.findParamsP = findParamsP;
    ctx.done = FindDrawHeader(findParamsP, "PalmSid");
    if (ctx.done) {
        findParamsP->more = true;
        return;
    }
    ctx.stopped = false;
    stopped = false;
    err = PSDBVisitSearchRecords(reuseOpenDB, findParamsP->recordNum,
        PSSearchVisit, &ctx, &stopped);
    if (err != errNone) {
        findParamsP->more = false;
        return;
    }
    ctx.stopped = stopped;
    if (!ctx.done && !ctx.stopped) {
        findParamsP->more = false;
    }
}

static void PSRestoreNavigationState(void)
{
    UInt16 count;
    UInt16 kept;
    UInt16 index;
    UInt16 foundIndex;
    Char *titleP;

    if (!PSNavPersistLoad(&sNavPersist)) {
        return;
    }
    count = sNavPersist.count;
    kept = 0;
    for (index = 0; index < count; index++) {
        titleP = sNavPersist.titles[index];
        if (PSDBFindByTitle(titleP, &foundIndex) == errNone) {
            if (kept != index) {
                StrCopy(sNavPersist.titles[kept], titleP);
            }
            kept++;
        }
    }
    if (!PSNavStateSet(sNavPersist.titles[0], kept)) {
        PSNavReset();
    }
}

static Err PSStartApplication(Boolean restoreSession)
{
    Err err;
    PSPersistState state;
    UInt16 index;

    err = PSDBOpen();
    if (err != errNone) {
        PSShowError(err);
        return err;
    }
    gCurrentValid = false;
    gNoteFresh = false;
    gNoteFreshTitle[0] = '\0';
    gMainCategory = dmAllCategories;
    gNoteCategory = dmUnfiledCategory;
    PSResetMainState();
    PSNavReset();
    gRestoreCursor = false;
    gRestoreTitleCursor = 0;
    gRestoreBodyCursor = 0;
    gRestoreFocusField = 0;
    sStartupFormID = MainForm;
    if (PSAppStateLoad(&state)) {
        if (state.category == dmAllCategories ||
            PSDBCategoryIsValid(state.category)) {
            gMainCategory = state.category;
        }
        if (state.lastFormID == NoteForm && state.lastNoteID != 0) {
            if (PSDBFindRecordByID(state.lastNoteID, &index) == errNone &&
                index < PSDBCount() && PSLoadNote(index, false)) {
                if (state.hasDraftTitle) {
                    StrCopy(gTitle, state.draftTitle);
                }
                if (restoreSession) {
                    gRestoreTitleCursor = state.titleCursor;
                    gRestoreBodyCursor = state.bodyCursor;
                    gRestoreFocusField = state.focusField;
                    gRestoreCursor = true;
                }
                sStartupFormID = NoteForm;
            }
        }
        if (sStartupFormID == MainForm) {
            if (state.selectedIndex != PS_PERSIST_NO_SELECTION) {
                gMainHasSelection = true;
                gMainSelectedIndex = state.selectedIndex;
            }
            gMainTopItem = state.topItem <= 0x7fff ? (Int16)state.topItem : 0;
        }
    }
    if (restoreSession && sStartupFormID == NoteForm) {
        PSRestoreNavigationState();
    }
    return errNone;
}

static void PSStopApplication(void)
{
    PSPersistState state;
    UInt16 attributes;
    UInt32 noteID;
    Char draftTitle[PS_TITLE_MAX + 1];
    PSFlushResult flushed;

    PSAppStateDefaults(&state);
    PSNavPersistDefaults(&sNavPersist);
    draftTitle[0] = '\0';
    flushed = PS_FLUSH_NONE;
    if (FrmGetActiveFormID() == NoteForm && gCurrentValid) {
        flushed = PSFlushActiveNote(true, draftTitle, sizeof(draftTitle));
    }
    state.category = gMainCategory;
    state.selectedIndex = gMainHasSelection
        ? gMainSelectedIndex : PS_PERSIST_NO_SELECTION;
    state.topItem = gMainTopItem > 0 ? (UInt16)gMainTopItem : 0;
    if (flushed == PS_FLUSH_SAVED || flushed == PS_FLUSH_DRAFT) {
        if (PSDBGetRecordInfo(gCurrentIndex, &attributes, &noteID) == errNone) {
            state.lastFormID = NoteForm;
            state.lastNoteID = noteID;
            PSCaptureNoteCursor(&state.titleCursor, &state.bodyCursor,
                &state.focusField);
            sNavPersist.count = PSNavStateGet(sNavPersist.titles[0],
                PS_HISTORY_DEPTH);
            if (flushed == PS_FLUSH_DRAFT) {
                state.hasDraftTitle = 1;
                StrNCopy(state.draftTitle, draftTitle, PS_TITLE_MAX);
                state.draftTitle[PS_TITLE_MAX] = '\0';
                state.draftTitleLen = StrLen(state.draftTitle);
            }
        }
    }
    PSAppStateSave(&state);
    PSNavPersistSave(&sNavPersist);
    FrmSaveAllForms();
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
    Boolean appIsActive;

    if (cmd == sysAppLaunchCmdNormalLaunch) {
        err = PSStartApplication(true);
        if (err != errNone) {
            return err;
        }
        FrmGotoForm(sStartupFormID);
        PSEventLoop();
        PSStopApplication();
    } else if (cmd == sysAppLaunchCmdSaveData) {
        if (FrmGetActiveFormID() == NoteForm && gCurrentValid) {
            (void)PSFlushActiveNote(false, NULL, 0);
        }
    } else if (cmd == sysAppLaunchCmdFind) {
        appIsActive = (launchFlags & sysAppLaunchFlagSubCall) != 0;
        PSSearch(appIsActive, (FindParamsPtr)cmdPBP);
    } else if (cmd == sysAppLaunchCmdGoTo) {
        if (launchFlags & sysAppLaunchFlagNewGlobals) {
            err = PSStartApplication(false);
            if (err != errNone) {
                return err;
            }
            PSNavReset();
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
