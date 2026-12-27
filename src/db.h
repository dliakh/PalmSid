#ifndef PS_DB_H
#define PS_DB_H

#include "app.h"

Err PSDBOpen(void);
void PSDBClose(void);
Boolean PSDBIsOpen(void);
Err PSDBReset(void);
Err PSDBGetCategoryName(UInt16 category, Char *nameBuf, UInt16 nameCap);
Boolean PSDBCategoryIsValid(UInt16 category);
UInt16 PSDBCategoryOrUnfiled(UInt16 category);
Boolean PSDBSelectCategory(const void *formP, UInt16 ctlID, UInt16 lstID,
    Boolean showAll, UInt16 *categoryP, Char *categoryName,
    UInt8 numUneditable, UInt32 editingStrID);
Err PSDBGetDatabaseIdentity(LocalID *dbIDP, UInt16 *cardNoP);
Err PSDBGetRecordInfo(UInt16 index, UInt16 *attributesP, UInt32 *uniqueIDP);
Err PSDBFindRecordByID(UInt32 uniqueID, UInt16 *indexP);
typedef Boolean (*PSDBSearchRecordFn)(UInt16 recordNum, const Char *recordP, UInt32 recordSize,
    UInt16 cardNo, LocalID dbID, void *context);
Err PSDBVisitSearchRecords(Boolean reuseOpenDB, UInt16 startRecord,
    PSDBSearchRecordFn visitor, void *context, Boolean *stoppedP);
UInt16 PSDBCount(void);
Err PSDBGetCategory(UInt16 index, UInt16 *categoryP);
Err PSDBSetCategory(UInt16 index, UInt16 category);
Err PSDBGetTitle(UInt16 index, Char *titleBuf, UInt16 titleCap);
UInt16 PSDBCollectTitles(UInt16 category, Char *titles, UInt16 titleStride,
    UInt16 *indices, UInt16 capacity, UInt16 *skippedP);
UInt32 PSDBTitleLength(const void *recordP, UInt32 recordSize);
Err PSDBLoadNote(UInt16 index, Char *titleBuf, UInt16 titleCap, Char *bodyBuf, UInt16 bodyCap);
Err PSDBFindByTitle(const Char *title, UInt16 *indexP);
Err PSDBNextUntitledTitle(Char *titleBuf, UInt16 titleCap);
Err PSDBCreateNote(const Char *title, const Char *body, UInt16 *indexP);
Err PSDBSaveNote(UInt16 index, const Char *title, const Char *body, UInt16 *indexP);
Err PSDBSaveBody(UInt16 index, const Char *body);
Err PSDBDeleteNote(UInt16 index);
Err PSDBRenameNote(UInt16 index, const Char *newTitle, UInt16 *indexP);

#endif
