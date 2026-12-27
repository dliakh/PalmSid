#include <PalmOS.h>
#include "app.h"
#include "db.h"
#include "canonicalize.h"

static DmOpenRef gNoteDB = NULL;

typedef struct {
    UInt32 magic;
    UInt16 version;
    UInt16 reserved;
} PSAppInfoExtensionType;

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

UInt32 PSDBTitleLength(const void *recordP, UInt32 recordSize)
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
    Err err;

    if (keyBuf == NULL || keyCap == 0) {
        return PS_ERR_BAD_TITLE;
    }
    MemSet(keyBuf, keyCap, 0);
    PSDBTitleFromRecord(recordP, recordSize, titleBuf, sizeof(titleBuf));
    err = PSEngCanonicalize(titleBuf, keyBuf, keyCap);
    if (err != errNone) {
        keyBuf[0] = '\0';
    }
    return err;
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

static Err PSDBReadAppInfo(UInt16 cardNo, LocalID appInfoID, UInt16 *versionP)
{
    MemHandle appInfoH;
    void *appInfoP;
    UInt32 magic;
    UInt16 version;
    UInt16 reserved;

    if (MemLocalIDKind(appInfoID) != memIDHandle) {
        return PS_ERR_CORRUPT_DATABASE;
    }
    appInfoH = (MemHandle)MemLocalIDToGlobal(appInfoID, cardNo);
    if (appInfoH == NULL || MemHandleSize(appInfoH) <
        (UInt32)(sizeof(AppInfoType) + PS_APP_INFO_EXT_SIZE)) {
        return PS_ERR_CORRUPT_DATABASE;
    }
    appInfoP = MemHandleLock(appInfoH);
    if (appInfoP == NULL) {
        return dmErrMemError;
    }
    MemMove(&magic, (Char *)appInfoP + PS_APP_INFO_MAGIC_OFFSET, sizeof(magic));
    MemMove(&version, (Char *)appInfoP + PS_APP_INFO_VERSION_OFFSET, sizeof(version));
    MemMove(&reserved, (Char *)appInfoP + PS_APP_INFO_VERSION_OFFSET +
        sizeof(version), sizeof(reserved));
    MemHandleUnlock(appInfoH);
    if (magic != PS_APP_INFO_MAGIC) {
        return PS_ERR_CORRUPT_DATABASE;
    }
    if (version == 0 || version > PS_DB_SCHEMA_CURRENT) {
        return PS_ERR_UNSUPPORTED_SCHEMA;
    }
    if (reserved != 0) {
        return PS_ERR_CORRUPT_DATABASE;
    }
    *versionP = version;
    return errNone;
}

static Err PSDBMigrateRecordCategories(void)
{
    UInt16 count;
    UInt16 index;
    UInt16 attributes;
    UInt16 newAttributes;
    Err err;

    count = DmNumRecords(gNoteDB);
    for (index = 0; index < count; index++) {
        err = DmRecordInfo(gNoteDB, index, &attributes, NULL, NULL);
        if (err != errNone) {
            return err;
        }
        newAttributes = (UInt16)((attributes & ~dmRecAttrCategoryMask) | dmUnfiledCategory);
        if (newAttributes != attributes) {
            err = DmSetRecordInfo(gNoteDB, index, &newAttributes, NULL);
            if (err != errNone) {
                return err;
            }
        }
    }
    return errNone;
}

static Err PSDBCreateCategoriesAppInfo(UInt16 cardNo, LocalID dbID, UInt16 attributes)
{
    MemHandle appInfoH;
    void *appInfoP;
    UInt32 appInfoSize;
    LocalID appInfoID;
    UInt32 magic;
    UInt16 version;
    UInt16 reserved;
    Err err;

    appInfoSize = (UInt32)(sizeof(AppInfoType) + PS_APP_INFO_EXT_SIZE);
    appInfoH = DmNewHandle(gNoteDB, appInfoSize);
    if (appInfoH == NULL) {
        return dmErrMemError;
    }
    appInfoP = MemHandleLock(appInfoH);
    if (appInfoP == NULL) {
        MemHandleFree(appInfoH);
        return dmErrMemError;
    }
    err = DmSet(appInfoP, 0, appInfoSize, 0);
    if (err == errNone) {
        CategoryInitialize((AppInfoPtr)appInfoP, PS_CATEGORY_STRINGS);
        magic = PS_APP_INFO_MAGIC;
        version = PS_DB_SCHEMA_CURRENT;
        reserved = 0;
        err = DmWrite(appInfoP, PS_APP_INFO_MAGIC_OFFSET, &magic, sizeof(magic));
        if (err == errNone) {
            err = DmWrite(appInfoP, PS_APP_INFO_VERSION_OFFSET, &version, sizeof(version));
        }
        if (err == errNone) {
            err = DmWrite(appInfoP, (UInt32)(PS_APP_INFO_VERSION_OFFSET + sizeof(version)),
                &reserved, sizeof(reserved));
        }
    }
    MemHandleUnlock(appInfoH);
    if (err != errNone) {
        MemHandleFree(appInfoH);
        return err;
    }
    appInfoID = MemHandleToLocalID(appInfoH);
    attributes = (UInt16)(attributes | dmHdrAttrAppInfoDirty);
    version = PS_DB_SCHEMA_CURRENT;
    err = DmSetDatabaseInfo(cardNo, dbID, NULL, &attributes, &version,
        NULL, NULL, NULL, NULL, &appInfoID, NULL, NULL, NULL);
    if (err != errNone) {
        MemHandleFree(appInfoH);
    }
    return err;
}

static Err PSDBValidateDatabase(DmOpenRef dbP, Boolean allowMigration)
{
    Char name[32];
    UInt16 cardNo;
    LocalID dbID;
    LocalID appInfoID;
    UInt16 attributes;
    UInt16 headerVersion;
    UInt16 appInfoVersion;
    Err err;

    err = DmOpenDatabaseInfo(dbP, &dbID, NULL, NULL, &cardNo, NULL);
    if (err != errNone) {
        return err;
    }
    err = DmDatabaseInfo(cardNo, dbID, name, &attributes, &headerVersion,
        NULL, NULL, NULL, NULL, &appInfoID, NULL, NULL, NULL);
    if (err != errNone) {
        return err;
    }
    if (StrCompare(name, PS_DB_NAME) != 0) {
        return PS_ERR_DATABASE;
    }
    if (headerVersion > PS_DB_SCHEMA_CURRENT) {
        return PS_ERR_UNSUPPORTED_SCHEMA;
    }
    if (headerVersion == PS_DB_VERSION_LEGACY) {
        if (appInfoID != 0) {
            return PS_ERR_CORRUPT_DATABASE;
        }
        if (!allowMigration) {
            return errNone;
        }
        err = PSDBMigrateRecordCategories();
        if (err != errNone) {
            return err;
        }
        return PSDBCreateCategoriesAppInfo(cardNo, dbID, attributes);
    }
    if (appInfoID == 0) {
        return PS_ERR_CORRUPT_DATABASE;
    }
    err = PSDBReadAppInfo(cardNo, appInfoID, &appInfoVersion);
    if (err != errNone) {
        return err;
    }
    if (headerVersion != appInfoVersion) {
        return PS_ERR_CORRUPT_DATABASE;
    }
    return errNone;
}

static Err PSDBCheckSchema(void)
{
    return PSDBValidateDatabase(gNoteDB, true);
}

Err PSDBOpen(void)
{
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
    err = PSDBCheckSchema();
    if (err != errNone) {
        PSDBClose();
        return err;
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

Err PSDBReset(void)
{
    if (gNoteDB != NULL) {
        PSDBClose();
    }
    PSDBOpen();
    return errNone;
}

Boolean PSDBSelectCategory(const void *formP, UInt16 ctlID, UInt16 lstID,
    Boolean showAll, UInt16 *categoryP, Char *categoryName,
    UInt8 numUneditable, UInt32 editingStrID)
{
    if (gNoteDB == NULL || formP == NULL || categoryP == NULL || categoryName == NULL) {
        return false;
    }
    return CategorySelect(gNoteDB, (const FormType *)formP, ctlID, lstID, showAll, categoryP,
        categoryName, numUneditable, editingStrID);
}

Err PSDBGetCategoryName(UInt16 category, Char *nameBuf, UInt16 nameCap)
{
    Char label[dmCategoryLength];
    UInt16 copyLen;

    if (gNoteDB == NULL || nameBuf == NULL || nameCap == 0) {
        return PS_ERR_DATABASE;
    }
    CategoryGetName(gNoteDB, category, label);
    copyLen = StrLen(label);
    if (copyLen >= nameCap) {
        copyLen = (UInt16)(nameCap - 1);
    }
    MemMove(nameBuf, label, copyLen);
    nameBuf[copyLen] = '\0';
    return errNone;
}

Err PSDBGetDatabaseIdentity(LocalID *dbIDP, UInt16 *cardNoP)
{
    if (gNoteDB == NULL || dbIDP == NULL || cardNoP == NULL) {
        return PS_ERR_DATABASE;
    }
    return DmOpenDatabaseInfo(gNoteDB, dbIDP, NULL, NULL, cardNoP, NULL);
}

Err PSDBGetRecordInfo(UInt16 index, UInt16 *attributesP, UInt32 *uniqueIDP)
{
    if (gNoteDB == NULL) {
        return PS_ERR_DATABASE;
    }
    if (index >= DmNumRecords(gNoteDB)) {
        return PS_ERR_NOT_FOUND;
    }
    return DmRecordInfo(gNoteDB, index, attributesP, uniqueIDP, NULL);
}

Err PSDBFindRecordByID(UInt32 uniqueID, UInt16 *indexP)
{
    if (gNoteDB == NULL || indexP == NULL) {
        return PS_ERR_DATABASE;
    }
    return DmFindRecordByID(gNoteDB, uniqueID, indexP);
}

typedef struct {
    UInt16 cardNo;
    LocalID dbID;
} PSSearchDbInfo;

static Err PSDBOpenForSearchInternal(DmOpenRef *dbPP, PSSearchDbInfo *infoP)
{
    DmOpenRef dbP;
    Err err;

    if (dbPP == NULL || infoP == NULL) {
        return PS_ERR_DATABASE;
    }
    *dbPP = NULL;
    dbP = DmOpenDatabaseByTypeCreator(PS_DB_TYPE, PS_DB_CREATOR, dmModeReadOnly);
    if (dbP == NULL) {
        return PS_ERR_DATABASE;
    }
    err = PSDBValidateDatabase(dbP, false);
    if (err != errNone) {
        DmCloseDatabase(dbP);
        return err;
    }
    err = DmOpenDatabaseInfo(dbP, &infoP->dbID, NULL, NULL, &infoP->cardNo, NULL);
    if (err != errNone) {
        DmCloseDatabase(dbP);
        return err;
    }
    *dbPP = dbP;
    return errNone;
}

static Err PSDBCloseForSearch(DmOpenRef dbP)
{
    if (dbP != NULL) {
        DmCloseDatabase(dbP);
    }
    return errNone;
}

Err PSDBVisitSearchRecords(Boolean reuseOpenDB, UInt16 startRecord,
    PSDBSearchRecordFn visitor, void *context, Boolean *stoppedP)
{
    DmOpenRef dbP;
    PSSearchDbInfo info;
    UInt16 recordNum;
    MemHandle recordH;
    Char *recordP;
    Boolean stop;
    Boolean openedHere;
    Err err;

    if (visitor == NULL) {
        return PS_ERR_DATABASE;
    }
    if (stoppedP != NULL) {
        *stoppedP = false;
    }
    /* Globals and an open application handle are valid only for an active
     * launch (Find subcall); otherwise ignore gNoteDB and open read-only. */
    if (reuseOpenDB && gNoteDB != NULL) {
        dbP = gNoteDB;
        openedHere = false;
        err = DmOpenDatabaseInfo(dbP, &info.dbID, NULL, NULL, &info.cardNo,
            NULL);
        if (err != errNone) {
            return err;
        }
    } else {
        err = PSDBOpenForSearchInternal(&dbP, &info);
        if (err != errNone) {
            return err;
        }
        openedHere = true;
    }
    recordNum = startRecord;
    for (;;) {
        recordH = DmQueryNextInCategory(dbP, &recordNum, dmAllCategories);
        if (recordH == NULL) {
            break;
        }
        recordP = (Char *)MemHandleLock(recordH);
        if (recordP != NULL) {
            stop = visitor(recordNum, recordP, (UInt32)MemHandleSize(recordH),
                info.cardNo, info.dbID, context);
            MemHandleUnlock(recordH);
            if (stop) {
                if (stoppedP != NULL) {
                    *stoppedP = true;
                }
                if (openedHere) {
                    PSDBCloseForSearch(dbP);
                }
                return errNone;
            }
        }
        recordNum++;
    }
    if (openedHere) {
        PSDBCloseForSearch(dbP);
    }
    return errNone;
}

UInt16 PSDBCount(void)
{
    if (gNoteDB == NULL) {
        return 0;
    }
    return DmNumRecords(gNoteDB);
}

Boolean PSDBCategoryIsValid(UInt16 category)
{
    return category < dmRecNumCategories;
}

UInt16 PSDBCategoryOrUnfiled(UInt16 category)
{
    return PSDBCategoryIsValid(category) ? category : dmUnfiledCategory;
}

Err PSDBGetCategory(UInt16 index, UInt16 *categoryP)
{
    UInt16 attributes;
    Err err;

    if (gNoteDB == NULL || categoryP == NULL) {
        return PS_ERR_DATABASE;
    }
    if (index >= DmNumRecords(gNoteDB)) {
        return PS_ERR_NOT_FOUND;
    }
    err = DmRecordInfo(gNoteDB, index, &attributes, NULL, NULL);
    if (err != errNone) {
        return err;
    }
    *categoryP = (UInt16)(attributes & dmRecAttrCategoryMask);
    return errNone;
}

Err PSDBSetCategory(UInt16 index, UInt16 category)
{
    UInt16 attributes;
    UInt16 newAttributes;
    Err err;

    if (gNoteDB == NULL) {
        return PS_ERR_DATABASE;
    }
    if (!PSDBCategoryIsValid(category)) {
        return PS_ERR_INVALID_CATEGORY;
    }
    if (index >= DmNumRecords(gNoteDB)) {
        return PS_ERR_NOT_FOUND;
    }
    err = DmRecordInfo(gNoteDB, index, &attributes, NULL, NULL);
    if (err != errNone) {
        return err;
    }
    newAttributes = (UInt16)((attributes & ~dmRecAttrCategoryMask) | category);
    if (newAttributes == attributes) {
        return errNone;
    }
    return DmSetRecordInfo(gNoteDB, index, &newAttributes, NULL);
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

UInt16 PSDBCollectTitles(UInt16 category, Char *titles, UInt16 titleStride,
    UInt16 *indices, UInt16 capacity, UInt16 *skippedP)
{
    UInt16 total;
    UInt16 index;
    UInt16 count;
    UInt16 skipped;
    UInt16 recordCategory;
    Err err;

    if (skippedP != NULL) {
        *skippedP = 0;
    }
    if (titles == NULL || indices == NULL || titleStride == 0) {
        return 0;
    }
    total = PSDBCount();
    count = 0;
    skipped = 0;
    for (index = 0; index < total && count < capacity; index++) {
        if (category != dmAllCategories) {
            err = PSDBGetCategory(index, &recordCategory);
            if (err != errNone) {
                skipped++;
                continue;
            }
            if (recordCategory != category) {
                continue;
            }
        }
        err = PSDBGetTitle(index, titles + (UInt32)count * titleStride, titleStride);
        if (err != errNone) {
            skipped++;
            continue;
        }
        indices[count] = index;
        count++;
    }
    if (skippedP != NULL) {
        *skippedP = skipped;
    }
    return count;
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

Err PSDBNextUntitledTitle(Char *titleBuf, UInt16 titleCap)
{
    Char candidate[PS_TITLE_MAX + 2];
    UInt16 existingIndex;
    UInt16 suffix;

    if (titleBuf == NULL || titleCap == 0) {
        return PS_ERR_DATABASE;
    }
    StrCopy(candidate, "Untitled");
    suffix = 1;
    while (PSDBFindByTitle(candidate, &existingIndex) == errNone) {
        suffix++;
        StrCopy(candidate, "Untitled ");
        StrIToA(candidate + StrLen(candidate), (Int32)suffix);
        if (StrLen(candidate) > PS_TITLE_MAX) {
            return PS_ERR_TITLE_TOO_LONG;
        }
    }
    if ((UInt32)StrLen(candidate) + 1UL > (UInt32)titleCap) {
        return PS_ERR_TITLE_TOO_LONG;
    }
    StrCopy(titleBuf, candidate);
    return errNone;
}

Err PSDBCreateNote(const Char *title, const Char *body, UInt16 *indexP)
{
    Err err;
    UInt16 index;
    UInt16 attributes;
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
    attributes = dmUnfiledCategory;
    err = DmSetRecordInfo(gNoteDB, index, &attributes, NULL);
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

static Err PSDBRenameWithBody(UInt16 index, const Char *newTitle,
    const Char *newBody, UInt16 *indexP)
{
    Char oldTitle[PS_TITLE_MAX + 2];
    Char *oldBodyBuf;
    UInt16 category;
    Err err;

    if (gNoteDB == NULL || indexP == NULL) {
        return PS_ERR_DATABASE;
    }
    err = PSDBValidateNote(newTitle, newBody != NULL ? newBody : "");
    if (err != errNone) {
        return err;
    }
    oldBodyBuf = (Char *)MemPtrNew(PS_BODY_MAX + 1);
    if (oldBodyBuf == NULL) {
        return dmErrMemError;
    }
    err = PSDBLoadNote(index, oldTitle, sizeof(oldTitle), oldBodyBuf, PS_BODY_MAX + 1);
    if (err == errNone) {
        err = PSDBGetCategory(index, &category);
    }
    if (err != errNone) {
        MemPtrFree(oldBodyBuf);
        return err;
    }
    err = PSDBDeleteNote(index);
    if (err == errNone) {
        err = PSDBCreateNote(newTitle, newBody != NULL ? newBody : oldBodyBuf, indexP);
        if (err == errNone) {
            err = PSDBSetCategory(*indexP, category);
            if (err != errNone) {
                PSDBDeleteNote(*indexP);
            }
        }
        if (err != errNone) {
            UInt16 restoredIndex;
            Err restoreErr;

            restoreErr = PSDBCreateNote(oldTitle, oldBodyBuf, &restoredIndex);
            if (restoreErr == errNone) {
                restoreErr = PSDBSetCategory(restoredIndex, category);
            }
            if (restoreErr != errNone) {
                err = PS_ERR_RESTORE_FAILED;
            }
        }
    }
    MemPtrFree(oldBodyBuf);
    return err;
}

Err PSDBRenameNote(UInt16 index, const Char *newTitle, UInt16 *indexP)
{
    return PSDBRenameWithBody(index, newTitle, NULL, indexP);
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
        return PSDBRenameWithBody(index, title, body, indexP);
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

Err PSDBSaveBody(UInt16 index, const Char *body)
{
    Char title[PS_TITLE_MAX + 2];
    MemHandle recordH;
    Err err;

    if (gNoteDB == NULL) {
        return PS_ERR_DATABASE;
    }
    if (body == NULL) {
        return PS_ERR_BAD_TITLE;
    }
    if (StrLen(body) > PS_BODY_MAX) {
        return PS_ERR_BODY_TOO_LONG;
    }
    if (index >= DmNumRecords(gNoteDB)) {
        return PS_ERR_NOT_FOUND;
    }
    err = PSDBGetTitle(index, title, sizeof(title));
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
    return err;
}
