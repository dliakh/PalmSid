#include <stdlib.h>
#include <string.h>

#include "fake_dm.h"

typedef struct FakeMemHeaderTag {
    UInt32 size;
} FakeMemHeader;

FakeDB gFakeDB;

static void *fake_alloc(UInt32 size)
{
    FakeMemHeader *header;

    if (size == 0) {
        size = 1;
    }
    header = (FakeMemHeader *)malloc(sizeof(FakeMemHeader) + (size_t)size);
    if (header == NULL) {
        return NULL;
    }
    header->size = size;
    return (void *)(header + 1);
}

static FakeMemHeader *fake_header(const void *pointer)
{
    return ((FakeMemHeader *)pointer) - 1;
}

static void fake_free(void *pointer)
{
    if (pointer != NULL) {
        free(fake_header(pointer));
    }
}

static void fake_db_clear(void)
{
    UInt16 index;

    for (index = 0; index < gFakeDB.recordCount; index++) {
        fake_free(gFakeDB.records[index].data);
    }
    if (gFakeDB.appInfoID != 0) {
        fake_free((void *)(unsigned long)gFakeDB.appInfoID);
    }
    memset(&gFakeDB, 0, sizeof(gFakeDB));
    gFakeDB.failNewRecordAfter = -1;
    gFakeDB.failNextNewRecord = 0;
    gFakeDB.failNewHandleAfter = -1;
    gFakeDB.failResizeAfter = -1;
    gFakeDB.failSetRecordInfoAfter = -1;
    gFakeDB.failQueryAfter = -1;
}

void fake_dm_reset(void)
{
    fake_db_clear();
}

void fake_dm_create(const char *name, UInt32 creator, UInt32 type)
{
    fake_db_clear();
    gFakeDB.exists = true;
    gFakeDB.open = true;
    strncpy(gFakeDB.name, name, sizeof(gFakeDB.name) - 1);
    gFakeDB.name[sizeof(gFakeDB.name) - 1] = '\0';
    gFakeDB.creator = creator;
    gFakeDB.type = type;
    gFakeDB.uniqueIDSeed = 1;
}

void fake_dm_set_version(UInt16 version)
{
    gFakeDB.version = version;
}

void fake_dm_set_app_info_id(LocalID appInfoID)
{
    gFakeDB.appInfoID = appInfoID;
}

MemHandle fake_dm_add_raw_record(const void *data, UInt32 size, UInt16 attributes)
{
    FakeRecord *record;
    MemHandle handle;
    UInt16 index;

    if (!gFakeDB.exists || gFakeDB.recordCount >= FAKE_DM_MAX_RECORDS) {
        return NULL;
    }
    handle = fake_alloc(size);
    if (handle == NULL) {
        return NULL;
    }
    if (size > 0) {
        memcpy(handle, data, (size_t)size);
    }
    index = gFakeDB.recordCount;
    record = &gFakeDB.records[index];
    record->data = handle;
    record->attributes = attributes;
    record->uniqueID = gFakeDB.uniqueIDSeed++;
    gFakeDB.recordCount++;
    return handle;
}

void fake_dm_fail_new_record_after(int count)
{
    gFakeDB.failNewRecordAfter = count;
}

void fake_dm_fail_next_new_record(void)
{
    gFakeDB.failNextNewRecord = 1;
}

void fake_dm_fail_new_handle_after(int count)
{
    gFakeDB.failNewHandleAfter = count;
}

void fake_dm_fail_resize_after(int count)
{
    gFakeDB.failResizeAfter = count;
}

void fake_dm_fail_set_record_info_after(int count)
{
    gFakeDB.failSetRecordInfoAfter = count;
}

void fake_dm_fail_query_after(int count)
{
    gFakeDB.failQueryAfter = count;
}

UInt16 StrLen(const Char *string)
{
    UInt16 length;

    for (length = 0; string[length] != '\0'; length++) {
    }
    return length;
}

Int16 StrCompare(const Char *first, const Char *second)
{
    while (*first != '\0' && *first == *second) {
        first++;
        second++;
    }
    if ((UInt8)*first < (UInt8)*second) {
        return -1;
    }
    if ((UInt8)*first > (UInt8)*second) {
        return 1;
    }
    return 0;
}

Char *StrCopy(Char *target, const Char *source)
{
    Char *result;

    result = target;
    while ((*target = *source) != '\0') {
        target++;
        source++;
    }
    return result;
}

Char *StrIToA(Char *string, Int32 value)
{
    Char digits[12];
    UInt16 count;
    UInt32 magnitude;
    Boolean negative;

    count = 0;
    negative = value < 0;
    if (negative) {
        magnitude = (UInt32)(-(value + 1)) + 1U;
    } else {
        magnitude = (UInt32)value;
    }
    do {
        digits[count++] = (Char)('0' + (magnitude % 10U));
        magnitude /= 10U;
    } while (magnitude != 0U);
    if (negative) {
        *string++ = '-';
    }
    while (count > 0) {
        *string++ = digits[--count];
    }
    *string = '\0';
    return string;
}

Char *StrNCopy(Char *target, const Char *source, Int16 count)
{
    Int16 index;

    for (index = 0; index < count && source[index] != '\0'; index++) {
        target[index] = source[index];
    }
    target[index] = '\0';
    return target;
}

void *MemMove(void *target, const void *source, size_t count)
{
    return memmove(target, source, count);
}

void *MemSet(void *target, UInt32 size, UInt8 value)
{
    return memset(target, value, (size_t)size);
}

MemHandle MemHandleNew(UInt32 size)
{
    return fake_alloc(size);
}

void MemHandleFree(MemHandle handle)
{
    fake_free(handle);
}

MemHandle MemHandleResize(MemHandle handle, UInt32 size)
{
    FakeMemHeader *header;
    FakeMemHeader *resized;

    if (size == 0) {
        size = 1;
    }
    if (handle == NULL) {
        return fake_alloc(size);
    }
    header = fake_header(handle);
    resized = (FakeMemHeader *)realloc(header, sizeof(FakeMemHeader) + (size_t)size);
    if (resized == NULL) {
        return NULL;
    }
    resized->size = size;
    return (void *)(resized + 1);
}

MemPtr MemHandleLock(MemHandle handle)
{
    return handle;
}

Err MemHandleUnlock(MemHandle handle)
{
    (void)handle;
    return errNone;
}

UInt32 MemHandleSize(MemHandle handle)
{
    if (handle == NULL) {
        return 0;
    }
    return fake_header(handle)->size;
}

UInt32 MemPtrSize(const void *pointer)
{
    if (pointer == NULL) {
        return 0;
    }
    return fake_header(pointer)->size;
}

Err MemPtrUnlock(MemPtr pointer)
{
    (void)pointer;
    return errNone;
}

MemPtr MemPtrNew(UInt32 size)
{
    return fake_alloc(size);
}

void MemPtrFree(MemPtr pointer)
{
    fake_free(pointer);
}

DmOpenRef DmOpenDatabaseByTypeCreator(UInt32 type, UInt32 creator, UInt16 mode)
{
    (void)mode;

    if (!gFakeDB.exists || gFakeDB.type != type || gFakeDB.creator != creator) {
        return NULL;
    }
    gFakeDB.openDatabaseCount++;
    gFakeDB.open = true;
    return &gFakeDB;
}

Err DmCreateDatabase(UInt16 cardNo, const Char *nameP, UInt32 creator,
    UInt32 type, Boolean resDB)
{
    (void)cardNo;
    (void)resDB;

    if (gFakeDB.exists) {
        return dmErrAlreadyExists;
    }
    fake_dm_create(nameP, creator, type);
    return errNone;
}

Err DmCloseDatabase(DmOpenRef dbP)
{
    if (dbP != &gFakeDB) {
        return dmErrNotFound;
    }
    gFakeDB.open = false;
    return errNone;
}

Err DmOpenDatabaseInfo(DmOpenRef dbP, LocalID *dbIDP, UInt16 *openCountP,
    UInt16 *modeP, UInt16 *cardNoP, Boolean *resDBP)
{
    if (dbP != &gFakeDB) {
        return dmErrNotFound;
    }
    if (dbIDP != NULL) {
        *dbIDP = 1;
    }
    if (openCountP != NULL) {
        *openCountP = 1;
    }
    if (modeP != NULL) {
        *modeP = 2;
    }
    if (cardNoP != NULL) {
        *cardNoP = 0;
    }
    if (resDBP != NULL) {
        *resDBP = false;
    }
    return errNone;
}

Err DmDatabaseInfo(UInt16 cardNo, LocalID dbID, Char *nameP,
    UInt16 *attributesP, UInt16 *versionP, UInt32 *crDateP, UInt32 *modDateP,
    UInt32 *bckUpDateP, UInt32 *modNumP, LocalID *appInfoIDP,
    LocalID *sortInfoIDP, UInt32 *typeP, UInt32 *creatorP)
{
    (void)cardNo;
    (void)dbID;
    (void)crDateP;
    (void)modDateP;
    (void)bckUpDateP;
    (void)modNumP;

    if (!gFakeDB.exists) {
        return dmErrNotFound;
    }
    if (nameP != NULL) {
        strncpy(nameP, gFakeDB.name, sizeof(gFakeDB.name) - 1);
        nameP[sizeof(gFakeDB.name) - 1] = '\0';
    }
    if (attributesP != NULL) {
        *attributesP = gFakeDB.attributes;
    }
    if (versionP != NULL) {
        *versionP = gFakeDB.version;
    }
    if (appInfoIDP != NULL) {
        *appInfoIDP = gFakeDB.appInfoID;
    }
    if (sortInfoIDP != NULL) {
        *sortInfoIDP = 0;
    }
    if (typeP != NULL) {
        *typeP = gFakeDB.type;
    }
    if (creatorP != NULL) {
        *creatorP = gFakeDB.creator;
    }
    return errNone;
}

Err DmSetDatabaseInfo(UInt16 cardNo, LocalID dbID, const Char *nameP,
    UInt16 *attributesP, UInt16 *versionP, UInt32 *crDateP, UInt32 *modDateP,
    UInt32 *bckUpDateP, UInt32 *modNumP, LocalID *appInfoIDP,
    LocalID *sortInfoIDP, UInt32 *typeP, UInt32 *creatorP)
{
    (void)cardNo;
    (void)dbID;
    (void)crDateP;
    (void)modDateP;
    (void)bckUpDateP;
    (void)modNumP;
    (void)sortInfoIDP;

    if (!gFakeDB.exists) {
        return dmErrNotFound;
    }
    if (nameP != NULL) {
        strncpy(gFakeDB.name, nameP, sizeof(gFakeDB.name) - 1);
        gFakeDB.name[sizeof(gFakeDB.name) - 1] = '\0';
    }
    if (attributesP != NULL) {
        gFakeDB.attributes = *attributesP;
    }
    if (versionP != NULL) {
        gFakeDB.version = *versionP;
    }
    if (appInfoIDP != NULL) {
        gFakeDB.appInfoID = *appInfoIDP;
    }
    if (typeP != NULL) {
        gFakeDB.type = *typeP;
    }
    if (creatorP != NULL) {
        gFakeDB.creator = *creatorP;
    }
    return errNone;
}

UInt16 DmNumRecords(DmOpenRef dbP)
{
    if (dbP != &gFakeDB) {
        return 0;
    }
    return gFakeDB.recordCount;
}

Err DmRecordInfo(DmOpenRef dbP, UInt16 index, UInt16 *attrP,
    UInt32 *uniqueIDP, LocalID *chunkIDP)
{
    if (dbP != &gFakeDB || index >= gFakeDB.recordCount) {
        return dmErrNotFound;
    }
    if (attrP != NULL) {
        *attrP = gFakeDB.records[index].attributes;
    }
    if (uniqueIDP != NULL) {
        *uniqueIDP = gFakeDB.records[index].uniqueID;
    }
    if (chunkIDP != NULL) {
        *chunkIDP = 0;
    }
    return errNone;
}

Err DmSetRecordInfo(DmOpenRef dbP, UInt16 index, UInt16 *attrP,
    UInt32 *uniqueIDP)
{
    if (gFakeDB.failSetRecordInfoAfter == 0) {
        return dmErrMemError;
    }
    if (gFakeDB.failSetRecordInfoAfter > 0) {
        gFakeDB.failSetRecordInfoAfter--;
    }
    if (dbP != &gFakeDB || index >= gFakeDB.recordCount) {
        return dmErrNotFound;
    }
    if (attrP != NULL) {
        gFakeDB.records[index].attributes = *attrP;
    }
    if (uniqueIDP != NULL) {
        gFakeDB.records[index].uniqueID = *uniqueIDP;
    }
    return errNone;
}

MemHandle DmQueryRecord(DmOpenRef dbP, UInt16 index)
{
    if (gFakeDB.failQueryAfter == 0) {
        return NULL;
    }
    if (gFakeDB.failQueryAfter > 0) {
        gFakeDB.failQueryAfter--;
    }
    if (dbP != &gFakeDB || index >= gFakeDB.recordCount) {
        return NULL;
    }
    return gFakeDB.records[index].data;
}

MemHandle DmQueryNextInCategory(DmOpenRef dbP, UInt16 *indexP, UInt16 category)
{
    UInt16 index;

    if (dbP != &gFakeDB || indexP == NULL) {
        return NULL;
    }
    index = *indexP;
    if (index >= gFakeDB.recordCount) {
        return NULL;
    }
    if (category == dmAllCategories) {
        *indexP = index;
        return gFakeDB.records[index].data;
    }
    while (index < gFakeDB.recordCount) {
        if ((gFakeDB.records[index].attributes & dmRecAttrCategoryMask) == category) {
            *indexP = index;
            return gFakeDB.records[index].data;
        }
        index++;
    }
    return NULL;
}

MemHandle DmGetRecord(DmOpenRef dbP, UInt16 index)
{
    return DmQueryRecord(dbP, index);
}

MemHandle DmResizeRecord(DmOpenRef dbP, UInt16 index, UInt32 newSize)
{
    MemHandle resized;

    if (gFakeDB.failResizeAfter == 0) {
        return NULL;
    }
    if (gFakeDB.failResizeAfter > 0) {
        gFakeDB.failResizeAfter--;
    }
    if (dbP != &gFakeDB || index >= gFakeDB.recordCount) {
        return NULL;
    }
    resized = MemHandleResize(gFakeDB.records[index].data, newSize);
    if (resized == NULL) {
        return NULL;
    }
    gFakeDB.records[index].data = resized;
    return resized;
}

MemHandle DmNewRecord(DmOpenRef dbP, UInt16 *atP, UInt32 size)
{
    MemHandle handle;
    UInt16 at;
    UInt16 index;

    if (gFakeDB.failNewRecordAfter == 0) {
        return NULL;
    }
    if (gFakeDB.failNextNewRecord) {
        gFakeDB.failNextNewRecord = 0;
        return NULL;
    }
    if (gFakeDB.failNewRecordAfter > 0) {
        gFakeDB.failNewRecordAfter--;
    }
    if (dbP != &gFakeDB || atP == NULL ||
        gFakeDB.recordCount >= FAKE_DM_MAX_RECORDS) {
        return NULL;
    }
    at = *atP;
    if (at == dmMaxRecordIndex || at >= gFakeDB.recordCount) {
        at = gFakeDB.recordCount;
    }
    handle = fake_alloc(size);
    if (handle == NULL) {
        return NULL;
    }
    for (index = gFakeDB.recordCount; index > at; index--) {
        gFakeDB.records[index] = gFakeDB.records[index - 1];
    }
    gFakeDB.records[at].data = handle;
    gFakeDB.records[at].attributes = 0;
    gFakeDB.records[at].uniqueID = gFakeDB.uniqueIDSeed++;
    if (gFakeDB.uniqueIDSeed == 0) {
        gFakeDB.uniqueIDSeed = 1;
    }
    gFakeDB.recordCount++;
    *atP = at;
    return handle;
}

Err DmReleaseRecord(DmOpenRef dbP, UInt16 index, Boolean dirty)
{
    (void)dirty;

    if (dbP != &gFakeDB || index >= gFakeDB.recordCount) {
        return dmErrNotFound;
    }
    return errNone;
}

Err DmRemoveRecord(DmOpenRef dbP, UInt16 index)
{
    UInt16 position;

    if (dbP != &gFakeDB || index >= gFakeDB.recordCount) {
        return dmErrNotFound;
    }
    fake_free(gFakeDB.records[index].data);
    for (position = index; position + 1 < gFakeDB.recordCount; position++) {
        gFakeDB.records[position] = gFakeDB.records[position + 1];
    }
    gFakeDB.recordCount--;
    gFakeDB.records[gFakeDB.recordCount].data = NULL;
    return errNone;
}

Err DmQuickSort(DmOpenRef dbP, DmComparF *compar, Int16 other)
{
    FakeRecord temporary;
    UInt16 index;
    UInt16 position;

    if (dbP != &gFakeDB || compar == NULL) {
        return dmErrNotFound;
    }
    for (index = 1; index < gFakeDB.recordCount; index++) {
        temporary = gFakeDB.records[index];
        position = index;
        while (position > 0 &&
            compar(gFakeDB.records[position - 1].data, temporary.data, other,
                NULL, NULL, NULL) > 0) {
            gFakeDB.records[position] = gFakeDB.records[position - 1];
            position--;
        }
        gFakeDB.records[position] = temporary;
    }
    return errNone;
}

Err DmFindRecordByID(DmOpenRef dbP, UInt32 uniqueID, UInt16 *indexP)
{
    UInt16 index;

    if (dbP != &gFakeDB || indexP == NULL) {
        return dmErrNotFound;
    }
    for (index = 0; index < gFakeDB.recordCount; index++) {
        if (gFakeDB.records[index].uniqueID == uniqueID) {
            *indexP = index;
            return errNone;
        }
    }
    return dmErrNotFound;
}

Err DmWrite(void *recordP, UInt32 offset, const void *srcP, UInt32 bytes)
{
    if (recordP == NULL || (srcP == NULL && bytes > 0)) {
        return dmErrMemError;
    }
    memcpy((UInt8 *)recordP + offset, srcP, (size_t)bytes);
    return errNone;
}

Err DmSet(void *recordP, UInt32 offset, UInt32 bytes, UInt8 value)
{
    if (recordP == NULL) {
        return dmErrMemError;
    }
    memset((UInt8 *)recordP + offset, value, (size_t)bytes);
    return errNone;
}

MemHandle DmNewHandle(DmOpenRef dbP, UInt32 size)
{
    if (gFakeDB.failNewHandleAfter == 0) {
        return NULL;
    }
    if (gFakeDB.failNewHandleAfter > 0) {
        gFakeDB.failNewHandleAfter--;
    }
    if (dbP != &gFakeDB) {
        return NULL;
    }
    return fake_alloc(size);
}

UInt8 MemLocalIDKind(LocalID id)
{
    (void)id;
    return memIDHandle;
}

MemHandle MemLocalIDToGlobal(LocalID id, UInt16 cardNo)
{
    (void)cardNo;
    return (MemHandle)(unsigned long)id;
}

LocalID MemHandleToLocalID(MemHandle handle)
{
    return (LocalID)(unsigned long)handle;
}

void CategoryInitialize(AppInfoPtr appInfoP, UInt16 nameID)
{
    static const char *labels[] = {"Unfiled", "Work", "Personal", "Ideas"};
    UInt16 index;

    (void)nameID;
    memset(appInfoP, 0, sizeof(AppInfoType));
    for (index = 0; index < 4; index++) {
        strncpy(appInfoP->categoryLabels[index], labels[index],
            dmCategoryLength - 1);
        appInfoP->categoryLabels[index][dmCategoryLength - 1] = '\0';
        appInfoP->categoryUniqIDs[index] = (UInt8)(128 + index);
    }
    appInfoP->lastUniqID = 128 + 3;
}

static int fake_fold(int c)
{
    if (c >= 'A' && c <= 'Z') {
        return c + ('a' - 'A');
    }
    return c;
}

Boolean TxtFindString(const Char *inSourceStr, const Char *inTargetStr,
    UInt32 *outPos, UInt16 *outLength)
{
    size_t sourceLen;
    size_t targetLen;
    size_t offset;

    if (inSourceStr == NULL || inTargetStr == NULL ||
            outPos == NULL || outLength == NULL) {
        return false;
    }
    sourceLen = strlen(inSourceStr);
    targetLen = strlen(inTargetStr);
    if (targetLen == 0 || targetLen > sourceLen) {
        return false;
    }
    for (offset = 0; offset + targetLen <= sourceLen; offset++) {
        size_t index;

        for (index = 0; index < targetLen; index++) {
            if (fake_fold((unsigned char)inSourceStr[offset + index]) !=
                    fake_fold((unsigned char)inTargetStr[index])) {
                break;
            }
        }
        if (index == targetLen) {
            *outPos = (UInt32)offset;
            *outLength = (UInt16)targetLen;
            return true;
        }
    }
    return false;
}

void CategoryGetName(DmOpenRef dbP, UInt16 index, Char *name)
{
    AppInfoPtr appInfoP;

    if (name == NULL) {
        return;
    }
    if (dbP != &gFakeDB || index >= dmRecNumCategories || gFakeDB.appInfoID == 0) {
        name[0] = '\0';
        return;
    }
    appInfoP = (AppInfoPtr)(unsigned long)gFakeDB.appInfoID;
    strncpy(name, appInfoP->categoryLabels[index], dmCategoryLength - 1);
    name[dmCategoryLength - 1] = '\0';
}

Boolean CategorySelect(DmOpenRef dbP, const FormType *formP, UInt16 ctlID, UInt16 lstID,
    Boolean showAll, UInt16 *categoryP, Char *categoryName, UInt8 numUneditable, UInt32 editingStrID)
{
    (void)dbP;
    (void)formP;
    (void)ctlID;
    (void)lstID;
    (void)showAll;
    (void)numUneditable;
    (void)editingStrID;
    if (categoryName != NULL && categoryP != NULL) {
        CategoryGetName(&gFakeDB, *categoryP, categoryName);
    }
    return false;
}
