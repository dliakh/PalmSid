#ifndef FAKE_DM_H
#define FAKE_DM_H

#include "PalmOS.h"

#define FAKE_DM_MAX_RECORDS 64

typedef struct FakeRecordTag {
    MemHandle data;
    UInt16 attributes;
    UInt32 uniqueID;
} FakeRecord;

typedef struct FakeDBTag {
    Boolean exists;
    Boolean open;
    Char name[32];
    UInt32 creator;
    UInt32 type;
    UInt16 attributes;
    UInt16 version;
    LocalID appInfoID;
    UInt32 uniqueIDSeed;
    UInt16 recordCount;
    int openDatabaseCount;
    FakeRecord records[FAKE_DM_MAX_RECORDS];
    int failNewRecordAfter;
    int failNextNewRecord;
    int failNewHandleAfter;
    int failResizeAfter;
    int failSetRecordInfoAfter;
    int failQueryAfter;
} FakeDB;

extern FakeDB gFakeDB;

void fake_dm_reset(void);
void fake_dm_create(const char *name, UInt32 creator, UInt32 type);
void fake_dm_set_version(UInt16 version);
void fake_dm_set_app_info_id(LocalID appInfoID);
MemHandle fake_dm_add_raw_record(const void *data, UInt32 size, UInt16 attributes);
void fake_dm_fail_new_record_after(int count);
void fake_dm_fail_next_new_record(void);
void fake_dm_fail_new_handle_after(int count);
void fake_dm_fail_resize_after(int count);
void fake_dm_fail_set_record_info_after(int count);
void fake_dm_fail_query_after(int count);

#endif
