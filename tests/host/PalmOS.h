#ifndef PALMOS_H
#define PALMOS_H

#include <stddef.h>

typedef char Char;
typedef unsigned char UInt8;
typedef signed char Int8;
typedef unsigned short UInt16;
typedef signed short Int16;
typedef unsigned int UInt32;
typedef signed int Int32;
typedef unsigned char Boolean;
typedef unsigned long LocalID;
typedef void *MemHandle;
typedef void *MemPtr;
typedef void *DmOpenRef;

#define true 1
#define false 0

typedef UInt32 Err;
#define errNone 0
#define appErrorClass 0x8000
#define dmErrorClass 0x0200
#define dmMaxRecordIndex 0xffff
#define dmErrMemError (dmErrorClass | 1)
#define dmErrNotFound (dmErrorClass | 7)
#define dmErrAlreadyExists (dmErrorClass | 25)
#define dmRecNumCategories 16
#define dmCategoryLength 16
#define dmRecAttrCategoryMask 0x000f
#define dmUnfiledCategory 0
#define dmAllCategories 0xff
#define dmHdrAttrAppInfoDirty 0x0004
#define dmModeReadWrite 0x0003
#define dmModeReadOnly 0x0001
#define memIDHandle 1
#define maxFindStrLen 16

typedef struct AppInfoTag {
    UInt16 renamedCategories;
    Char categoryLabels[dmRecNumCategories][dmCategoryLength];
    UInt8 categoryUniqIDs[dmRecNumCategories];
    UInt8 lastUniqID;
    UInt8 padding;
} AppInfoType;

typedef AppInfoType *AppInfoPtr;

typedef struct SortRecordInfoType {
    UInt16 dummy;
} SortRecordInfoType;

typedef SortRecordInfoType *SortRecordInfoPtr;

typedef Int16 DmComparF(void *, void *, Int16, SortRecordInfoPtr,
    SortRecordInfoPtr, MemHandle);

extern UInt16 StrLen(const Char *string);
extern Int16 StrCompare(const Char *first, const Char *second);
extern Char *StrCopy(Char *target, const Char *source);
extern Char *StrNCopy(Char *target, const Char *source, Int16 count);
extern Char *StrIToA(Char *string, Int32 value);
extern void *MemMove(void *target, const void *source, size_t count);
extern void *MemSet(void *target, UInt32 size, UInt8 value);
extern Boolean TxtFindString(const Char *inSourceStr, const Char *inTargetStr,
    UInt32 *outPos, UInt16 *outLength);

extern MemHandle MemHandleNew(UInt32 size);
extern void MemHandleFree(MemHandle handle);
extern MemHandle MemHandleResize(MemHandle handle, UInt32 size);
extern MemPtr MemHandleLock(MemHandle handle);
extern Err MemHandleUnlock(MemHandle handle);
extern UInt32 MemHandleSize(MemHandle handle);
extern UInt32 MemPtrSize(const void *pointer);
extern Err MemPtrUnlock(MemPtr pointer);
extern MemPtr MemPtrNew(UInt32 size);
extern void MemPtrFree(MemPtr pointer);

extern DmOpenRef DmOpenDatabaseByTypeCreator(UInt32 type, UInt32 creator, UInt16 mode);
extern Err DmCreateDatabase(UInt16 cardNo, const Char *nameP, UInt32 creator,
    UInt32 type, Boolean resDB);
extern Err DmCloseDatabase(DmOpenRef dbP);
extern Err DmOpenDatabaseInfo(DmOpenRef dbP, LocalID *dbIDP, UInt16 *openCountP,
    UInt16 *modeP, UInt16 *cardNoP, Boolean *resDBP);
extern Err DmDatabaseInfo(UInt16 cardNo, LocalID dbID, Char *nameP,
    UInt16 *attributesP, UInt16 *versionP, UInt32 *crDateP, UInt32 *modDateP,
    UInt32 *bckUpDateP, UInt32 *modNumP, LocalID *appInfoIDP,
    LocalID *sortInfoIDP, UInt32 *typeP, UInt32 *creatorP);
extern Err DmSetDatabaseInfo(UInt16 cardNo, LocalID dbID, const Char *nameP,
    UInt16 *attributesP, UInt16 *versionP, UInt32 *crDateP, UInt32 *modDateP,
    UInt32 *bckUpDateP, UInt32 *modNumP, LocalID *appInfoIDP,
    LocalID *sortInfoIDP, UInt32 *typeP, UInt32 *creatorP);
extern UInt16 DmNumRecords(DmOpenRef dbP);
extern Err DmRecordInfo(DmOpenRef dbP, UInt16 index, UInt16 *attrP,
    UInt32 *uniqueIDP, LocalID *chunkIDP);
extern Err DmSetRecordInfo(DmOpenRef dbP, UInt16 index, UInt16 *attrP,
    UInt32 *uniqueIDP);
extern MemHandle DmQueryRecord(DmOpenRef dbP, UInt16 index);
extern MemHandle DmGetRecord(DmOpenRef dbP, UInt16 index);
extern MemHandle DmResizeRecord(DmOpenRef dbP, UInt16 index, UInt32 newSize);
extern MemHandle DmNewRecord(DmOpenRef dbP, UInt16 *atP, UInt32 size);
extern Err DmReleaseRecord(DmOpenRef dbP, UInt16 index, Boolean dirty);
extern Err DmRemoveRecord(DmOpenRef dbP, UInt16 index);
extern Err DmQuickSort(DmOpenRef dbP, DmComparF *compar, Int16 other);
extern Err DmFindRecordByID(DmOpenRef dbP, UInt32 uniqueID, UInt16 *indexP);
extern MemHandle DmQueryNextInCategory(DmOpenRef dbP, UInt16 *indexP, UInt16 category);
extern Err DmWrite(void *recordP, UInt32 offset, const void *srcP, UInt32 bytes);
extern Err DmSet(void *recordP, UInt32 offset, UInt32 bytes, UInt8 value);
extern MemHandle DmNewHandle(DmOpenRef dbP, UInt32 size);
extern UInt8 MemLocalIDKind(LocalID id);
extern MemHandle MemLocalIDToGlobal(LocalID id, UInt16 cardNo);
extern LocalID MemHandleToLocalID(MemHandle handle);
extern void CategoryInitialize(AppInfoPtr appInfoP, UInt16 nameID);
extern void CategoryGetName(DmOpenRef dbP, UInt16 index, Char *name);
typedef struct { int dummy; } FormType;
extern Boolean CategorySelect(DmOpenRef dbP, const FormType *formP, UInt16 ctlID, UInt16 lstID,
    Boolean showAll, UInt16 *categoryP, Char *categoryName, UInt8 numUneditable, UInt32 editingStrID);
extern void *MemMove(void *target, const void *source, size_t count);
extern void *MemSet(void *target, UInt32 size, UInt8 value);
extern Boolean TxtFindString(const Char *inSourceStr, const Char *inTargetStr,
    UInt32 *outPos, UInt16 *outLength);

#endif
