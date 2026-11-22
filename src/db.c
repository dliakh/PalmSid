#include "app.h"
#include "db.h"
#include "engine.h"

static DmOpenRef gNoteDB = NULL;

static Err PSDBValidateNote(const Char *title, const Char *body)
{
    Err err;

    if (title == NULL || body == NULL) {
        return PS_ERR_BAD_TITLE;
    }
    err = PSEngValidateTitle(title);
    if (err != errNone) {
        return err;
    }
    if (StrLen(body) > PS_BODY_MAX) {
        return PS_ERR_BODY_TOO_LONG;
    }
    return errNone;
}

static UInt32 PSDBRecordSize(const Char *title, const Char *body)
{
    return (UInt32)StrLen(title) + 1UL + (UInt32)StrLen(body) + 1UL;
}

static Err PSDBWriteRecord(MemHandle recordH, const Char *title, const Char *body)
{
    Char *dataP;
    UInt16 titleLen;
    UInt16 bodyLen;
    Err err;

    dataP = (Char *)MemHandleLock(recordH);
    if (dataP == NULL) {
        return dmErrMemError;
    }
    titleLen = (UInt16)StrLen(title);
    bodyLen = (UInt16)StrLen(body);
    err = errNone;
    if (titleLen > 0) {
        err = DmWrite(dataP, 0, title, titleLen);
    }
    if (err == errNone) {
        err = DmSet(dataP, titleLen, 1, 0);
    }
    if (err == errNone && bodyLen > 0) {
        err = DmWrite(dataP, (UInt32)titleLen + 1, body, bodyLen);
    }
    if (err == errNone) {
        err = DmSet(dataP, (UInt32)titleLen + 1 + bodyLen, 1, 0);
    }
    MemHandleUnlock(recordH);
    return err;
}

static UInt32 PSDBTitleLength(const void *recordP, UInt32 recordSize)
{
    const Char *dataP;
    UInt32 length;

    dataP = (const Char *)recordP;
    for (length = 0; length < recordSize && dataP[length] != '\0'; length++) {
    }
    return length;
}

static void PSDBTitleFromRecord(const void *recordP, UInt32 recordSize, Char *titleBuf, UInt16 titleCap)
{
    UInt32 titleLen;

    if (titleCap == 0) {
        return;
    }
    titleLen = PSDBTitleLength(recordP, recordSize);
    if (titleLen >= titleCap) {
        titleLen = titleCap - 1;
    }
    MemMove(titleBuf, recordP, titleLen);
    titleBuf[titleLen] = '\0';
}

static void PSDBBodyFromRecord(const void *recordP, UInt32 recordSize, Char *bodyBuf, UInt16 bodyCap)
{
    UInt32 titleLen;
    UInt32 bodyLen;
    UInt32 index;
    const Char *bodyP;

    if (bodyCap == 0) {
        return;
    }
    titleLen = PSDBTitleLength(recordP, recordSize);
    if (recordSize <= titleLen + 1) {
        bodyBuf[0] = '\0';
        return;
    }
    bodyP = (const Char *)recordP + titleLen + 1;
    bodyLen = recordSize - titleLen - 1;
    if (bodyP[bodyLen - 1] == '\0') {
        bodyLen--;
    }
    for (index = 0; index < bodyLen && bodyP[index] != '\0'; index++) {
    }
    bodyLen = index;
    if (bodyLen >= bodyCap) {
        bodyLen = bodyCap - 1;
    }
    MemMove(bodyBuf, bodyP, bodyLen);
    bodyBuf[bodyLen] = '\0';
}

static Err PSDBCanonicalFromRecord(const void *recordP, UInt32 recordSize, Char *keyBuf, UInt16 keyCap)
{
    Char titleBuf[PS_TITLE_MAX + 2];

    PSDBTitleFromRecord(recordP, recordSize, titleBuf, sizeof(titleBuf));
    return PSEngCanonicalize(titleBuf, keyBuf, keyCap);
}

static Int16 PSDBCompareRecords(void *record1, void *record2, Int16 other,
    SortRecordInfoPtr info1, SortRecordInfoPtr info2, MemHandle appInfoH)
{
    Char key1[PS_TITLE_MAX + 1];
    Char key2[PS_TITLE_MAX + 1];

    (void)other;
    (void)info1;
    (void)info2;
    (void)appInfoH;
    PSDBCanonicalFromRecord(record1, MemPtrSize(record1), key1, sizeof(key1));
    PSDBCanonicalFromRecord(record2, MemPtrSize(record2), key2, sizeof(key2));
    return StrCompare(key1, key2);
}

static Err PSDBSort(void)
{
    if (gNoteDB == NULL) {
        return PS_ERR_DATABASE;
    }
    return DmQuickSort(gNoteDB, PSDBCompareRecords, 0);
}

static Int16 PSDBCompareKeyToRecord(const Char *key, UInt16 index)
{
    Char recordKey[PS_TITLE_MAX + 1];
    MemHandle recordH;
    void *recordP;
    Int16 result;

    recordH = DmQueryRecord(gNoteDB, index);
    if (recordH == NULL) {
        return 1;
    }
    recordP = MemHandleLock(recordH);
    if (recordP == NULL) {
        return 1;
    }
    PSDBCanonicalFromRecord(recordP, MemHandleSize(recordH), recordKey, sizeof(recordKey));
    result = StrCompare(key, recordKey);
    MemPtrUnlock(recordP);
    return result;
}

static Err PSDBCheckDuplicate(const Char *title, UInt16 skipIndex)
{
    Char key[PS_TITLE_MAX + 1];
    Char recordKey[PS_TITLE_MAX + 1];
    MemHandle recordH;
    void *recordP;
    UInt16 count;
    UInt16 index;
    Err err;

    err = PSEngCanonicalize(title, key, sizeof(key));
    if (err != errNone) {
        return err;
    }
    count = DmNumRecords(gNoteDB);
    for (index = 0; index < count; index++) {
        if (index == skipIndex) {
            continue;
        }
        recordH = DmQueryRecord(gNoteDB, index);
        if (recordH == NULL) {
            continue;
        }
        recordP = MemHandleLock(recordH);
        if (recordP == NULL) {
            continue;
        }
        PSDBCanonicalFromRecord(recordP, MemHandleSize(recordH), recordKey, sizeof(recordKey));
        MemPtrUnlock(recordP);
        if (StrCompare(key, recordKey) == 0) {
            return PS_ERR_DUPLICATE_TITLE;
        }
    }
    return errNone;
}

Err PSDBOpen(void)
{
    LocalID dbID;
    Char name[32];
    Err err;

    if (gNoteDB != NULL) {
        return errNone;
    }
    gNoteDB = DmOpenDatabaseByTypeCreator(PS_DB_TYPE, PS_DB_CREATOR, dmModeReadWrite);
    if (gNoteDB == NULL) {
        err = DmCreateDatabase(0, PS_DB_NAME, PS_DB_CREATOR, PS_DB_TYPE, false);
        if (err != errNone) {
            return err;
        }
        gNoteDB = DmOpenDatabaseByTypeCreator(PS_DB_TYPE, PS_DB_CREATOR, dmModeReadWrite);
        if (gNoteDB == NULL) {
            return PS_ERR_DATABASE;
        }
    }
    err = DmOpenDatabaseInfo(gNoteDB, &dbID, NULL, NULL, NULL, NULL);
    if (err != errNone) {
        PSDBClose();
        return err;
    }
    err = DmDatabaseInfo(0, dbID, name, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
    if (err != errNone) {
        PSDBClose();
        return err;
    }
    if (StrCompare(name, PS_DB_NAME) != 0) {
        PSDBClose();
        return PS_ERR_DATABASE;
    }
    return PSDBSort();
}

void PSDBClose(void)
{
    if (gNoteDB != NULL) {
        DmCloseDatabase(gNoteDB);
        gNoteDB = NULL;
    }
}

Boolean PSDBIsOpen(void)
{
    return gNoteDB != NULL;
}

UInt16 PSDBCount(void)
{
    if (gNoteDB == NULL) {
        return 0;
    }
    return DmNumRecords(gNoteDB);
}

Err PSDBGetTitle(UInt16 index, Char *titleBuf, UInt16 titleCap)
{
    MemHandle recordH;
    void *recordP;

    if (gNoteDB == NULL || titleBuf == NULL || titleCap == 0) {
        return PS_ERR_DATABASE;
    }
    if (index >= DmNumRecords(gNoteDB)) {
        return PS_ERR_NOT_FOUND;
    }
    recordH = DmQueryRecord(gNoteDB, index);
    if (recordH == NULL) {
        return PS_ERR_DATABASE;
    }
    recordP = MemHandleLock(recordH);
    if (recordP == NULL) {
        return dmErrMemError;
    }
    PSDBTitleFromRecord(recordP, MemHandleSize(recordH), titleBuf, titleCap);
    MemPtrUnlock(recordP);
    return errNone;
}

Err PSDBLoadNote(UInt16 index, Char *titleBuf, UInt16 titleCap, Char *bodyBuf, UInt16 bodyCap)
{
    MemHandle recordH;
    void *recordP;

    if (gNoteDB == NULL || titleBuf == NULL || titleCap == 0 || bodyBuf == NULL || bodyCap == 0) {
        return PS_ERR_DATABASE;
    }
    if (index >= DmNumRecords(gNoteDB)) {
        return PS_ERR_NOT_FOUND;
    }
    recordH = DmQueryRecord(gNoteDB, index);
    if (recordH == NULL) {
        return PS_ERR_DATABASE;
    }
    recordP = MemHandleLock(recordH);
    if (recordP == NULL) {
        return dmErrMemError;
    }
    PSDBTitleFromRecord(recordP, MemHandleSize(recordH), titleBuf, titleCap);
    PSDBBodyFromRecord(recordP, MemHandleSize(recordH), bodyBuf, bodyCap);
    MemPtrUnlock(recordP);
    return errNone;
}

Err PSDBFindByTitle(const Char *title, UInt16 *indexP)
{
    Char key[PS_TITLE_MAX + 1];
    UInt16 low;
    UInt16 high;
    UInt16 middle;
    Int16 result;
    Err err;

    if (gNoteDB == NULL || title == NULL || indexP == NULL) {
        return PS_ERR_DATABASE;
    }
    err = PSEngCanonicalize(title, key, sizeof(key));
    if (err != errNone) {
        return err;
    }
    low = 0;
    high = DmNumRecords(gNoteDB);
    while (low < high) {
        middle = low + (high - low) / 2;
        result = PSDBCompareKeyToRecord(key, middle);
        if (result < 0) {
            high = middle;
        } else if (result > 0) {
            low = middle + 1;
        } else {
            *indexP = middle;
            return errNone;
        }
    }
    return PS_ERR_NOT_FOUND;
}

Err PSDBCreateNote(const Char *title, const Char *body, UInt16 *indexP)
{
    Err err;
    UInt16 index;
    MemHandle recordH;

    if (gNoteDB == NULL || indexP == NULL) {
        return PS_ERR_DATABASE;
    }
    err = PSDBValidateNote(title, body);
    if (err != errNone) {
        return err;
    }
    err = PSDBCheckDuplicate(title, dmMaxRecordIndex);
    if (err != errNone) {
        return err;
    }
    index = dmMaxRecordIndex;
    recordH = DmNewRecord(gNoteDB, &index, PSDBRecordSize(title, body));
    if (recordH == NULL) {
        return dmErrMemError;
    }
    err = PSDBWriteRecord(recordH, title, body);
    DmReleaseRecord(gNoteDB, index, err == errNone);
    if (err != errNone) {
        DmRemoveRecord(gNoteDB, index);
        return err;
    }
    err = PSDBSort();
    if (err != errNone) {
        return err;
    }
    return PSDBFindByTitle(title, indexP);
}

Err PSDBDeleteNote(UInt16 index)
{
    if (gNoteDB == NULL || index >= DmNumRecords(gNoteDB)) {
        return PS_ERR_NOT_FOUND;
    }
    return DmRemoveRecord(gNoteDB, index);
}

Err PSDBRenameNote(UInt16 index, const Char *newTitle, UInt16 *indexP)
{
    Char oldTitle[PS_TITLE_MAX + 2];
    Char *bodyBuf;
    Err err;

    if (gNoteDB == NULL || indexP == NULL) {
        return PS_ERR_DATABASE;
    }
    err = PSDBValidateNote(newTitle, "");
    if (err != errNone) {
        return err;
    }
    bodyBuf = (Char *)MemPtrNew(PS_BODY_MAX + 1);
    if (bodyBuf == NULL) {
        return dmErrMemError;
    }
    err = PSDBLoadNote(index, oldTitle, sizeof(oldTitle), bodyBuf, PS_BODY_MAX + 1);
    if (err != errNone) {
        MemPtrFree(bodyBuf);
        return err;
    }
    err = PSDBDeleteNote(index);
    if (err == errNone) {
        err = PSDBCreateNote(newTitle, bodyBuf, indexP);
        if (err != errNone) {
            UInt16 restoredIndex;
            PSDBCreateNote(oldTitle, bodyBuf, &restoredIndex);
        }
    }
    MemPtrFree(bodyBuf);
    return err;
}

Err PSDBSaveNote(UInt16 index, const Char *title, const Char *body, UInt16 *indexP)
{
    Char currentTitle[PS_TITLE_MAX + 2];
    Char oldKey[PS_TITLE_MAX + 1];
    Char newKey[PS_TITLE_MAX + 1];
    MemHandle recordH;
    Err err;

    if (gNoteDB == NULL || indexP == NULL) {
        return PS_ERR_DATABASE;
    }
    err = PSDBValidateNote(title, body);
    if (err != errNone) {
        return err;
    }
    if (index >= DmNumRecords(gNoteDB)) {
        return PS_ERR_NOT_FOUND;
    }
    err = PSDBGetTitle(index, currentTitle, sizeof(currentTitle));
    if (err != errNone) {
        return err;
    }
    err = PSEngCanonicalize(currentTitle, oldKey, sizeof(oldKey));
    if (err != errNone) {
        return err;
    }
    err = PSEngCanonicalize(title, newKey, sizeof(newKey));
    if (err != errNone) {
        return err;
    }
    if (StrCompare(oldKey, newKey) != 0) {
        return PSDBRenameNote(index, title, indexP);
    }
    err = PSDBCheckDuplicate(title, index);
    if (err != errNone) {
        return err;
    }
    recordH = DmGetRecord(gNoteDB, index);
    if (recordH == NULL) {
        return dmErrMemError;
    }
    recordH = DmResizeRecord(gNoteDB, index, PSDBRecordSize(title, body));
    if (recordH == NULL) {
        DmReleaseRecord(gNoteDB, index, false);
        return PS_ERR_DATABASE;
    }
    err = PSDBWriteRecord(recordH, title, body);
    DmReleaseRecord(gNoteDB, index, err == errNone);
    if (err != errNone) {
        return err;
    }
    *indexP = index;
    return PSDBSort();
}
