#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "db.h"
#include "fake_dm.h"

static void reset_database(void)
{
    PSDBClose();
    fake_dm_reset();
    fake_dm_create(PS_DB_NAME, PS_DB_CREATOR, PS_DB_TYPE);
}

static void open_database(void)
{
    reset_database();
    assert(PSDBOpen() == errNone);
}

static void add_raw_note(const char *title, const char *body)
{
    char packed[PS_TITLE_MAX + PS_BODY_MAX + 2];
    UInt16 titleLength;
    UInt16 bodyLength;

    titleLength = StrLen(title);
    bodyLength = StrLen(body);
    memcpy(packed, title, titleLength);
    packed[titleLength] = '\0';
    memcpy(packed + titleLength + 1, body, bodyLength);
    packed[titleLength + 1 + bodyLength] = '\0';
    assert(fake_dm_add_raw_record(packed, (UInt32)titleLength + 1U +
        (UInt32)bodyLength + 1U, dmUnfiledCategory) != NULL);
}

static void test_title_length_stops_at_terminator(void)
{
    static const Char record[] = "Title\0Body\0";

    assert(PSDBTitleLength(record, sizeof(record) - 1) == 5);
}

static void test_title_length_is_bounded(void)
{
    static const Char record[] = "NoTerminator";

    assert(PSDBTitleLength(record, 5) == 5);
}

static void test_open_creates_schema(void)
{
    open_database();

    assert(PSDBIsOpen());
    assert(PSDBCount() == 0);
    assert(gFakeDB.version == PS_DB_SCHEMA_CURRENT);
    assert(gFakeDB.appInfoID != 0);

    PSDBClose();
    assert(!PSDBIsOpen());
}

static void test_open_reuses_existing_database(void)
{
    UInt16 index;
    LocalID appInfoID;

    open_database();
    assert(PSDBCreateNote("Persist", "body", &index) == errNone);
    appInfoID = gFakeDB.appInfoID;
    PSDBClose();

    assert(PSDBOpen() == errNone);
    assert(PSDBCount() == 1);
    assert(gFakeDB.appInfoID == appInfoID);
}

static void test_legacy_database_is_migrated(void)
{
    Char title[PS_TITLE_MAX + 2];

    reset_database();
    add_raw_note("Legacy", "old");
    assert(gFakeDB.version == PS_DB_VERSION_LEGACY);
    assert(gFakeDB.appInfoID == 0);

    assert(PSDBOpen() == errNone);
    assert(PSDBCount() == 1);
    assert(gFakeDB.version == PS_DB_SCHEMA_CURRENT);
    assert(gFakeDB.appInfoID != 0);
    assert(PSDBGetTitle(0, title, sizeof(title)) == errNone);
    assert(strcmp(title, "Legacy") == 0);
}

static void test_unsupported_header_is_refused(void)
{
    reset_database();
    fake_dm_set_version(PS_DB_SCHEMA_CURRENT + 1);

    assert(PSDBOpen() == PS_ERR_UNSUPPORTED_SCHEMA);
    assert(!PSDBIsOpen());
}

static void test_create_and_load_note(void)
{
    UInt16 index;
    Char title[PS_TITLE_MAX + 2];
    Char body[PS_BODY_MAX + 1];

    open_database();
    assert(PSDBCreateNote("Hello", "world", &index) == errNone);
    assert(index == 0);
    assert(PSDBCount() == 1);
    assert(PSDBLoadNote(0, title, sizeof(title), body, sizeof(body)) == errNone);
    assert(strcmp(title, "Hello") == 0);
    assert(strcmp(body, "world") == 0);
}

static void test_category_read_write_and_validation(void)
{
    UInt16 index;
    UInt16 category;

    open_database();
    assert(PSDBCreateNote("Category", "body", &index) == errNone);
    assert(PSDBGetCategory(index, &category) == errNone);
    assert(category == dmUnfiledCategory);

    assert(PSDBSetCategory(index, 1) == errNone);
    assert(PSDBGetCategory(index, &category) == errNone);
    assert(category == 1);

    assert(PSDBSetCategory(index, dmRecNumCategories) == PS_ERR_INVALID_CATEGORY);
    assert(PSDBGetCategory(index, &category) == errNone);
    assert(category == 1);

    assert(PSDBCategoryIsValid(0));
    assert(PSDBCategoryIsValid(dmRecNumCategories - 1));
    assert(!PSDBCategoryIsValid(dmRecNumCategories));
    assert(!PSDBCategoryIsValid(dmAllCategories));
    assert(PSDBCategoryOrUnfiled(1) == 1);
    assert(PSDBCategoryOrUnfiled(dmRecNumCategories) == dmUnfiledCategory);
    assert(PSDBCategoryOrUnfiled(dmAllCategories) == dmUnfiledCategory);
}

static void test_sort_and_find_are_canonical(void)
{
    UInt16 index;

    open_database();
    assert(PSDBCreateNote("banana", "b", &index) == errNone);
    assert(PSDBCreateNote("Apple", "a", &index) == errNone);
    assert(PSDBCreateNote("cherry", "c", &index) == errNone);

    assert(PSDBFindByTitle("  APPLE ", &index) == errNone);
    assert(index == 0);
    assert(PSDBFindByTitle("BANANA", &index) == errNone);
    assert(index == 1);
    assert(PSDBFindByTitle("missing", &index) == PS_ERR_NOT_FOUND);
}

static void test_duplicate_title_is_rejected(void)
{
    UInt16 index;

    open_database();
    assert(PSDBCreateNote("Note", "body", &index) == errNone);
    assert(PSDBCreateNote("  note ", "other", &index) == PS_ERR_DUPLICATE_TITLE);
    assert(PSDBCount() == 1);
}

static void test_invalid_titles_and_oversized_body(void)
{
    UInt16 index;
    Char title[PS_TITLE_MAX + 2];
    Char body[PS_BODY_MAX + 2];

    open_database();
    assert(PSDBCreateNote("   ", "body", &index) == PS_ERR_BAD_TITLE);

    memset(title, 'x', PS_TITLE_MAX + 1);
    title[PS_TITLE_MAX + 1] = '\0';
    assert(PSDBCreateNote(title, "body", &index) == PS_ERR_TITLE_TOO_LONG);

    memset(body, 'x', PS_BODY_MAX + 1);
    body[PS_BODY_MAX + 1] = '\0';
    assert(PSDBCreateNote("Too Long", body, &index) == PS_ERR_BODY_TOO_LONG);
    assert(PSDBCount() == 0);
}

static void test_save_rename_preserves_category(void)
{
    UInt16 index;
    UInt16 renamedIndex;
    UInt16 category;
    Char title[PS_TITLE_MAX + 2];
    Char body[PS_BODY_MAX + 1];

    open_database();
    assert(PSDBCreateNote("Old Name", "same body", &index) == errNone);
    assert(PSDBSetCategory(index, 2) == errNone);

    assert(PSDBSaveNote(index, "New Name", "same body", &renamedIndex) == errNone);
    assert(renamedIndex == index);
    assert(PSDBCount() == 1);
    assert(PSDBFindByTitle("old name", &index) == PS_ERR_NOT_FOUND);
    assert(PSDBFindByTitle("new name", &renamedIndex) == errNone);
    assert(PSDBLoadNote(renamedIndex, title, sizeof(title), body, sizeof(body)) == errNone);
    assert(strcmp(title, "New Name") == 0);
    assert(strcmp(body, "same body") == 0);
    assert(PSDBGetCategory(renamedIndex, &category) == errNone);
    assert(category == 2);
}

static void test_save_with_same_canonical_title_updates_body(void)
{
    UInt16 index;
    UInt16 savedIndex;
    Char title[PS_TITLE_MAX + 2];
    Char body[PS_BODY_MAX + 1];

    open_database();
    assert(PSDBCreateNote("Title", "old", &index) == errNone);
    assert(PSDBSaveNote(index, "  title  ", "new", &savedIndex) == errNone);
    assert(savedIndex == index);
    assert(PSDBCount() == 1);
    assert(PSDBFindByTitle("title", &index) == errNone);
    assert(PSDBLoadNote(index, title, sizeof(title), body, sizeof(body)) == errNone);
    assert(strcmp(title, "  title  ") == 0);
    assert(strcmp(body, "new") == 0);
}

static void test_save_rename_updates_body(void)
{
    UInt16 index;
    UInt16 savedIndex;
    UInt16 category;
    Char title[PS_TITLE_MAX + 2];
    Char body[PS_BODY_MAX + 1];

    open_database();
    assert(PSDBCreateNote("Old Name", "old body", &index) == errNone);
    assert(PSDBSetCategory(index, 2) == errNone);

    assert(PSDBSaveNote(index, "New Name", "new body", &savedIndex) == errNone);
    assert(PSDBCount() == 1);
    assert(PSDBLoadNote(savedIndex, title, sizeof(title), body, sizeof(body)) == errNone);
    assert(strcmp(title, "New Name") == 0);
    assert(strcmp(body, "new body") == 0);
    assert(PSDBGetCategory(savedIndex, &category) == errNone);
    assert(category == 2);
}

static void test_rename_duplicate_keeps_original_note(void)
{
    UInt16 keepIndex;
    UInt16 otherIndex;
    UInt16 renamedIndex;
    Char title[PS_TITLE_MAX + 2];

    open_database();
    assert(PSDBCreateNote("Keep", "keep body", &keepIndex) == errNone);
    assert(PSDBCreateNote("Other", "other body", &otherIndex) == errNone);

    assert(PSDBSaveNote(keepIndex, "Other", "keep body", &renamedIndex) ==
        PS_ERR_DUPLICATE_TITLE);
    assert(PSDBCount() == 2);
    assert(PSDBFindByTitle("Keep", &keepIndex) == errNone);
    assert(PSDBFindByTitle("Other", &otherIndex) == errNone);
    assert(PSDBGetTitle(keepIndex, title, sizeof(title)) == errNone);
    assert(strcmp(title, "Keep") == 0);
}

static void test_delete_note(void)
{
    UInt16 index;

    open_database();
    assert(PSDBCreateNote("Alpha", "a", &index) == errNone);
    assert(PSDBCreateNote("Beta", "b", &index) == errNone);
    assert(PSDBDeleteNote(0) == errNone);
    assert(PSDBCount() == 1);
    assert(PSDBFindByTitle("Alpha", &index) == PS_ERR_NOT_FOUND);
    assert(PSDBFindByTitle("Beta", &index) == errNone);
}

static void test_reopen_preserves_categories(void)
{
    UInt16 index;
    UInt16 category;

    open_database();
    assert(PSDBCreateNote("Categorized", "body", &index) == errNone);
    assert(PSDBSetCategory(index, 3) == errNone);
    PSDBClose();

    assert(PSDBOpen() == errNone);
    assert(PSDBCount() == 1);
    assert(PSDBGetCategory(0, &category) == errNone);
    assert(category == 3);
}

static void test_corrupt_appinfo_guard_is_refused(void)
{
    UInt16 index;
    unsigned char *appInfoP;

    open_database();
    assert(PSDBCreateNote("Guarded", "body", &index) == errNone);
    assert(PSDBSetCategory(index, 3) == errNone);

    appInfoP = (unsigned char *)MemHandleLock((MemHandle)gFakeDB.appInfoID);
    assert(appInfoP != NULL);
    memset(appInfoP + PS_APP_INFO_MAGIC_OFFSET, 0, 4);
    MemHandleUnlock((MemHandle)gFakeDB.appInfoID);
    PSDBClose();

    assert(PSDBOpen() == PS_ERR_CORRUPT_DATABASE);
    assert(!PSDBIsOpen());
    assert((gFakeDB.records[0].attributes & dmRecAttrCategoryMask) == 3);
}

static void test_appinfo_reserved_field_must_be_zero(void)
{
    UInt16 index;
    unsigned char *appInfoP;

    open_database();
    assert(PSDBCreateNote("Reserved", "body", &index) == errNone);
    assert(PSDBSetCategory(index, 3) == errNone);

    appInfoP = (unsigned char *)MemHandleLock((MemHandle)gFakeDB.appInfoID);
    assert(appInfoP != NULL);
    appInfoP[PS_APP_INFO_VERSION_OFFSET + 2] = 1;
    MemHandleUnlock((MemHandle)gFakeDB.appInfoID);
    PSDBClose();

    assert(PSDBOpen() == PS_ERR_CORRUPT_DATABASE);
    assert(!PSDBIsOpen());
    assert((gFakeDB.records[0].attributes & dmRecAttrCategoryMask) == 3);
}

static void test_newer_appinfo_version_is_refused(void)
{
    UInt16 index;
    unsigned char *appInfoP;

    open_database();
    assert(PSDBCreateNote("Newer", "body", &index) == errNone);
    assert(PSDBSetCategory(index, 3) == errNone);

    appInfoP = (unsigned char *)MemHandleLock((MemHandle)gFakeDB.appInfoID);
    assert(appInfoP != NULL);
    appInfoP[PS_APP_INFO_VERSION_OFFSET] =
        (unsigned char)(PS_DB_SCHEMA_CURRENT + 1);
    appInfoP[PS_APP_INFO_VERSION_OFFSET + 1] = 0;
    MemHandleUnlock((MemHandle)gFakeDB.appInfoID);
    PSDBClose();

    assert(PSDBOpen() == PS_ERR_UNSUPPORTED_SCHEMA);
    assert(!PSDBIsOpen());
    assert((gFakeDB.records[0].attributes & dmRecAttrCategoryMask) == 3);
}

static void test_legacy_header_with_appinfo_is_refused(void)
{
    UInt16 index;

    open_database();
    assert(PSDBCreateNote("Mismatch", "body", &index) == errNone);
    assert(PSDBSetCategory(index, 3) == errNone);
    PSDBClose();

    gFakeDB.version = PS_DB_VERSION_LEGACY;
    assert(PSDBOpen() == PS_ERR_CORRUPT_DATABASE);
    assert(!PSDBIsOpen());
    assert((gFakeDB.records[0].attributes & dmRecAttrCategoryMask) == 3);
}

static void test_rename_restores_original_after_transient_failure(void)
{
    UInt16 index;
    UInt16 renamedIndex;
    UInt16 foundIndex;
    UInt16 category;
    Char title[PS_TITLE_MAX + 2];
    Char body[PS_BODY_MAX + 1];

    open_database();
    assert(PSDBCreateNote("Original", "original body", &index) == errNone);
    assert(PSDBSetCategory(index, 3) == errNone);

    fake_dm_fail_next_new_record();
    assert(PSDBRenameNote(index, "Renamed", &renamedIndex) != errNone);
    assert(PSDBCount() == 1);
    assert(PSDBFindByTitle("original", &foundIndex) == errNone);
    assert(PSDBLoadNote(foundIndex, title, sizeof(title), body, sizeof(body)) == errNone);
    assert(strcmp(title, "Original") == 0);
    assert(strcmp(body, "original body") == 0);
    assert(PSDBGetCategory(foundIndex, &category) == errNone);
    assert(category == 3);
}

static void test_rename_reports_lost_original_when_restore_fails(void)
{
    UInt16 index;
    UInt16 renamedIndex;

    open_database();
    assert(PSDBCreateNote("Original", "original body", &index) == errNone);

    fake_dm_fail_new_record_after(0);
    assert(PSDBRenameNote(index, "Renamed", &renamedIndex) == PS_ERR_RESTORE_FAILED);
    assert(PSDBCount() == 0);
}

static void test_operations_reject_missing_database(void)
{
    UInt16 index;

    PSDBClose();
    fake_dm_reset();
    assert(!PSDBIsOpen());
    assert(PSDBCount() == 0);
    assert(PSDBCreateNote("Title", "body", &index) == PS_ERR_DATABASE);
    assert(PSDBFindByTitle("Title", &index) == PS_ERR_DATABASE);
    assert(PSDBDeleteNote(0) == PS_ERR_NOT_FOUND);
}

static void test_db_state_reset_across_operations(void)
{
    /* F-01: Verify global DB handle is properly reset between
       launch paths, simulating the 6 manual reset points in main.c. */
    UInt16 index;
    UInt16 category;
    Char title[PS_TITLE_MAX + 2];
    Char body[PS_BODY_MAX + 1];

    /* First launch path: open, create, load */
    open_database();
    assert(PSDBCreateNote("ResetTest", "body1", &index) == errNone);
    assert(PSDBLoadNote(0, title, sizeof(title), body, sizeof(body)) == errNone);
    assert(strcmp(title, "ResetTest") == 0);
    assert(strcmp(body, "body1") == 0);
    PSDBClose();

    /* Second launch path: open, create different note, load */
    open_database();
    assert(PSDBCreateNote("Different", "body2", &index) == errNone);
    assert(PSDBLoadNote(0, title, sizeof(title), body, sizeof(body)) == errNone);
    assert(strcmp(title, "Different") == 0);
    assert(strcmp(body, "body2") == 0);
    /* Verify no cross-contamination from first path */
    assert(PSDBCount() == 1);
    PSDBClose();

    /* Third launch path: open, create, set category, load, verify category */
    open_database();
    assert(PSDBCreateNote("Categorized", "body3", &index) == errNone);
    assert(PSDBSetCategory(index, 5) == errNone);
    assert(PSDBGetCategory(index, &category) == errNone);
    assert(category == 5);
    assert(PSDBLoadNote(0, title, sizeof(title), body, sizeof(body)) == errNone);
    assert(strcmp(title, "Categorized") == 0);
    assert(strcmp(body, "body3") == 0);
    assert(category == 5);
    PSDBClose();
}

static void test_canonical_roundtrip_through_db(void)
{
    /* F-12: Verify db→engine→db round-trip works correctly.
       DB canonicalization + engine find-by-title must be consistent. */
    UInt16 index;

    open_database();
    /* Create notes with titles that need canonicalization.
       Titles are canonicalized: whitespace collapsed, lowercased. */
    assert(PSDBCreateNote("  Apple ", "a", &index) == errNone);
    assert(PSDBCreateNote("banana", "b", &index) == errNone);
    assert(PSDBCreateNote("Cherry", "c", &index) == errNone);

    /* Find by canonical titles - these should work via PSDBFindByTitle
       which calls PSEngCanonicalize internally */
    assert(PSDBFindByTitle("apple", &index) == errNone);
    assert(index == 0);
    assert(PSDBFindByTitle("BANANA", &index) == errNone);
    assert(index == 1);
    assert(PSDBFindByTitle("cherry", &index) == errNone);
    assert(index == 2);
    assert(PSDBFindByTitle("MISSING", &index) == PS_ERR_NOT_FOUND);

    /* Verify sort is canonical too */
    assert(PSDBFindByTitle("apple", &index) == errNone);
    assert(index == 0);

    PSDBClose();
}

static void test_collect_titles_lists_all_and_filters(void)
{
    UInt16 index;
    UInt16 indices[4];
    UInt16 skipped;
    UInt16 count;
    Char titles[4 * (PS_TITLE_MAX + 1)];

    open_database();
    assert(PSDBCreateNote("Alpha", "a", &index) == errNone);
    assert(PSDBSetCategory(index, 2) == errNone);
    assert(PSDBCreateNote("Beta", "b", &index) == errNone);
    assert(PSDBCreateNote("Gamma", "c", &index) == errNone);
    assert(PSDBSetCategory(index, 3) == errNone);

    skipped = 99;
    count = PSDBCollectTitles(dmAllCategories, titles, PS_TITLE_MAX + 1,
        indices, 4, &skipped);
    assert(count == 3);
    assert(skipped == 0);
    assert(strcmp(titles, "Alpha") == 0);
    assert(strcmp(titles + (PS_TITLE_MAX + 1), "Beta") == 0);
    assert(strcmp(titles + 2 * (PS_TITLE_MAX + 1), "Gamma") == 0);
    assert(indices[0] == 0);
    assert(indices[1] == 1);
    assert(indices[2] == 2);

    count = PSDBCollectTitles(2, titles, PS_TITLE_MAX + 1, indices, 4, &skipped);
    assert(count == 1);
    assert(skipped == 0);
    assert(strcmp(titles, "Alpha") == 0);
    assert(indices[0] == 0);

    count = PSDBCollectTitles(dmAllCategories, titles, PS_TITLE_MAX + 1,
        indices, 2, &skipped);
    assert(count == 2);

    PSDBClose();
}

static void test_collect_titles_counts_unreadable_records(void)
{
    UInt16 index;
    UInt16 indices[2];
    UInt16 skipped;
    UInt16 count;
    Char titles[2 * (PS_TITLE_MAX + 1)];

    open_database();
    assert(PSDBCreateNote("Readable", "a", &index) == errNone);
    assert(PSDBCreateNote("Unreadable", "b", &index) == errNone);

    fake_dm_fail_query_after(1);
    skipped = 0;
    count = PSDBCollectTitles(dmAllCategories, titles, PS_TITLE_MAX + 1,
        indices, 2, &skipped);
    assert(count == 1);
    assert(skipped == 1);
    assert(strcmp(titles, "Readable") == 0);
    assert(indices[0] == 0);

    PSDBClose();
}

static void test_title_length_helper(void)
{
    const Char *record = "Hello\0world\0";
    UInt32 len = PSDBTitleLength(record, 12);
    assert(len == 5);

    const Char *noTerm = "NoNull";
    len = PSDBTitleLength(noTerm, 6);
    assert(len == 6);

    len = PSDBTitleLength("", 1);
    assert(len == 0);
}

static void test_reset_reopens_database(void)
{
    UInt16 index;

    open_database();
    assert(PSDBCreateNote("Reset", "body", &index) == errNone);
    assert(PSDBReset() == errNone);
    assert(PSDBIsOpen());
    assert(PSDBCount() == 1);
    PSDBClose();

    assert(PSDBReset() == errNone);
    assert(PSDBIsOpen());
    assert(PSDBCount() == 1);
    PSDBClose();
}

static void test_next_untitled_title_numbers_around_collisions(void)
{
    Char title[PS_TITLE_MAX + 2];
    UInt16 index;

    open_database();
    assert(PSDBNextUntitledTitle(title, sizeof(title)) == errNone);
    assert(strcmp(title, "Untitled") == 0);
    assert(PSDBCreateNote("Untitled", "one", &index) == errNone);
    assert(PSDBNextUntitledTitle(title, sizeof(title)) == errNone);
    assert(strcmp(title, "Untitled 2") == 0);
    assert(PSDBCreateNote("Untitled 2", "two", &index) == errNone);
    assert(PSDBNextUntitledTitle(title, sizeof(title)) == errNone);
    assert(strcmp(title, "Untitled 3") == 0);
    PSDBClose();
}

static void test_next_untitled_title_prefers_plain_name(void)
{
    Char title[PS_TITLE_MAX + 2];
    UInt16 index;

    open_database();
    assert(PSDBCreateNote("Untitled 2", "two", &index) == errNone);
    assert(PSDBNextUntitledTitle(title, sizeof(title)) == errNone);
    assert(strcmp(title, "Untitled") == 0);
    PSDBClose();
}

static void test_next_untitled_title_requires_room(void)
{
    Char title[4];

    open_database();
    assert(PSDBNextUntitledTitle(title, sizeof(title)) == PS_ERR_TITLE_TOO_LONG);
    PSDBClose();
}

static void test_category_name_helper(void)
{
    Char name[dmCategoryLength];

    open_database();
    assert(PSDBGetCategoryName(0, name, sizeof(name)) == errNone);
    assert(strcmp(name, "Unfiled") == 0);
    assert(PSDBGetCategoryName(1, name, sizeof(name)) == errNone);
    assert(strcmp(name, "Work") == 0);
    PSDBClose();
}

static void test_category_name_helper_respects_capacity(void)
{
    Char name[2];

    open_database();
    assert(PSDBGetCategoryName(1, name, sizeof(name)) == errNone);
    assert(strlen(name) <= 1);
    PSDBClose();
}

static void test_record_info_and_lookup_helpers(void)
{
    UInt16 index;
    UInt16 found;
    UInt16 attributes;
    UInt32 uniqueID;

    open_database();
    assert(PSDBCreateNote("Hello", "world", &index) == errNone);
    assert(PSDBGetRecordInfo(0, &attributes, &uniqueID) == errNone);
    assert((attributes & dmRecAttrCategoryMask) == dmUnfiledCategory);
    assert(PSDBFindRecordByID(uniqueID, &found) == errNone);
    assert(found == 0);
    assert(PSDBGetRecordInfo(1, &attributes, &uniqueID) == PS_ERR_NOT_FOUND);
    assert(PSDBFindRecordByID(uniqueID + 1000, &found) == dmErrNotFound);
    PSDBClose();
}

static void test_database_identity_helper(void)
{
    LocalID dbID;
    UInt16 cardNo;

    open_database();
    assert(PSDBGetDatabaseIdentity(&dbID, &cardNo) == errNone);
    PSDBClose();
}

static void test_helpers_reject_missing_database(void)
{
    Char name[dmCategoryLength];
    LocalID dbID;
    UInt16 cardNo;
    UInt16 attributes;
    UInt32 uniqueID;
    UInt16 index;

    PSDBClose();
    assert(PSDBGetCategoryName(0, name, sizeof(name)) == PS_ERR_DATABASE);
    assert(PSDBGetDatabaseIdentity(&dbID, &cardNo) == PS_ERR_DATABASE);
    assert(PSDBGetRecordInfo(0, &attributes, &uniqueID) == PS_ERR_DATABASE);
    assert(PSDBFindRecordByID(1, &index) == PS_ERR_DATABASE);
}



static void test_save_body_keeps_title_and_allows_unvalidated_content(void)
{
    UInt16 index;
    Char title[PS_TITLE_MAX + 2];
    Char body[PS_BODY_MAX + 1];
    Char longBody[PS_BODY_MAX + 2];

    open_database();
    assert(PSDBCreateNote("Keep title", "old", &index) == errNone);
    assert(PSDBSaveBody(index, "new body") == errNone);
    assert(PSDBLoadNote(index, title, sizeof(title), body, sizeof(body)) == errNone);
    assert(strcmp(title, "Keep title") == 0);
    assert(strcmp(body, "new body") == 0);

    assert(PSDBSaveBody(index, "") == errNone);
    assert(PSDBLoadNote(index, title, sizeof(title), body, sizeof(body)) == errNone);
    assert(strcmp(title, "Keep title") == 0);
    assert(body[0] == '\0');

    memset(longBody, 'x', PS_BODY_MAX + 1);
    longBody[PS_BODY_MAX + 1] = '\0';
    assert(PSDBSaveBody(index, longBody) == PS_ERR_BODY_TOO_LONG);
    assert(PSDBSaveBody(index, NULL) == PS_ERR_BAD_TITLE);
    assert(PSDBSaveBody(99, "body") == PS_ERR_NOT_FOUND);
    PSDBClose();
    assert(PSDBSaveBody(0, "body") == PS_ERR_DATABASE);
}

typedef struct {
    UInt16 visited;
    UInt16 firstRecord;
    UInt16 lastRecord;
    UInt16 cardNo;
    LocalID dbID;
    Boolean stopAfter;
} SearchVisitCtx;

static Boolean count_search_visitor(UInt16 recordNum, const Char *recordP,
    UInt32 recordSize, UInt16 cardNo, LocalID dbID, void *context)
{
    SearchVisitCtx *ctx;

    (void)recordP;
    (void)recordSize;
    ctx = (SearchVisitCtx *)context;
    if (ctx->visited == 0) {
        ctx->firstRecord = recordNum;
    }
    ctx->lastRecord = recordNum;
    ctx->visited++;
    ctx->cardNo = cardNo;
    ctx->dbID = dbID;
    return ctx->stopAfter;
}

static void test_visit_search_records_reuses_open_database(void)
{
    UInt16 index;
    SearchVisitCtx ctx;
    Boolean stopped;

    open_database();
    assert(PSDBCreateNote("Alpha", "first", &index) == errNone);
    assert(PSDBCreateNote("Beta", "second", &index) == errNone);
    memset(&ctx, 0, sizeof(ctx));
    stopped = true;

    assert(PSDBVisitSearchRecords(true, 0, count_search_visitor, &ctx, &stopped)
        == errNone);
    assert(ctx.visited == 2);
    assert(ctx.cardNo == 0);
    assert(ctx.dbID == 1);
    assert(!stopped);
    assert(PSDBIsOpen());
    assert(gFakeDB.open);
    assert(gFakeDB.openDatabaseCount == 1);
    assert(PSDBCount() == 2);
    PSDBClose();
}

static void test_visit_search_records_inactive_ignores_open_database(void)
{
    UInt16 index;
    SearchVisitCtx ctx;
    Boolean stopped;

    open_database();
    assert(PSDBCreateNote("Alpha", "first", &index) == errNone);
    assert(PSDBCreateNote("Beta", "second", &index) == errNone);
    memset(&ctx, 0, sizeof(ctx));
    stopped = true;

    assert(PSDBVisitSearchRecords(false, 0, count_search_visitor, &ctx, &stopped)
        == errNone);
    assert(ctx.visited == 2);
    assert(!stopped);
    assert(PSDBIsOpen());
    assert(gFakeDB.openDatabaseCount == 2);
    assert(PSDBCount() == 2);
    PSDBClose();
}

static void test_visit_search_records_inactive_early_stop_closes_search_db(void)
{
    UInt16 index;
    SearchVisitCtx ctx;
    Boolean stopped;

    open_database();
    assert(PSDBCreateNote("Alpha", "first", &index) == errNone);
    assert(PSDBCreateNote("Beta", "second", &index) == errNone);
    memset(&ctx, 0, sizeof(ctx));
    ctx.stopAfter = true;
    stopped = false;

    assert(PSDBVisitSearchRecords(false, 0, count_search_visitor, &ctx, &stopped)
        == errNone);
    assert(ctx.visited == 1);
    assert(stopped);
    assert(PSDBIsOpen());
    assert(gFakeDB.openDatabaseCount == 2);
    assert(PSDBCount() == 2);
    PSDBClose();
}

static void test_visit_search_records_early_stop_keeps_open_database(void)
{
    UInt16 index;
    SearchVisitCtx ctx;
    Boolean stopped;

    open_database();
    assert(PSDBCreateNote("Alpha", "first", &index) == errNone);
    assert(PSDBCreateNote("Beta", "second", &index) == errNone);
    memset(&ctx, 0, sizeof(ctx));
    ctx.stopAfter = true;
    stopped = false;

    assert(PSDBVisitSearchRecords(true, 0, count_search_visitor, &ctx, &stopped)
        == errNone);
    assert(ctx.visited == 1);
    assert(stopped);
    assert(PSDBIsOpen());
    assert(gFakeDB.open);
    assert(gFakeDB.openDatabaseCount == 1);
    PSDBClose();
}

static void test_visit_search_records_closed_database_opens_and_closes(void)
{
    SearchVisitCtx ctx;
    Boolean stopped;

    reset_database();
    add_raw_note("Closed", "body");
    memset(&ctx, 0, sizeof(ctx));
    stopped = true;

    assert(PSDBVisitSearchRecords(false, 0, count_search_visitor, &ctx, &stopped)
        == errNone);
    assert(ctx.visited == 1);
    assert(!stopped);
    assert(!PSDBIsOpen());
    assert(!gFakeDB.open);
    assert(gFakeDB.openDatabaseCount == 1);
}

static void test_visit_search_records_closed_early_stop_closes_opened_db(void)
{
    SearchVisitCtx ctx;
    Boolean stopped;

    reset_database();
    add_raw_note("Closed", "body");
    memset(&ctx, 0, sizeof(ctx));
    ctx.stopAfter = true;
    stopped = false;

    assert(PSDBVisitSearchRecords(false, 0, count_search_visitor, &ctx, &stopped)
        == errNone);
    assert(ctx.visited == 1);
    assert(stopped);
    assert(!PSDBIsOpen());
    assert(!gFakeDB.open);
    assert(gFakeDB.openDatabaseCount == 1);
}

static void test_visit_search_records_missing_database_fails(void)
{
    SearchVisitCtx ctx;
    Boolean stopped;

    PSDBClose();
    fake_dm_reset();
    memset(&ctx, 0, sizeof(ctx));
    stopped = true;

    assert(PSDBVisitSearchRecords(false, 0, count_search_visitor, &ctx, &stopped)
        == PS_ERR_DATABASE);
    assert(ctx.visited == 0);
    assert(!stopped);
    assert(gFakeDB.openDatabaseCount == 0);
}

static void test_visit_search_records_honors_start_record(void)
{
    UInt16 index;
    SearchVisitCtx ctx;
    Boolean stopped;

    open_database();
    assert(PSDBCreateNote("Alpha", "a", &index) == errNone);
    assert(PSDBCreateNote("Beta", "b", &index) == errNone);
    assert(PSDBCreateNote("Gamma", "c", &index) == errNone);
    assert(PSDBCreateNote("Delta", "d", &index) == errNone);
    memset(&ctx, 0, sizeof(ctx));
    stopped = true;

    assert(PSDBVisitSearchRecords(true, 2, count_search_visitor, &ctx, &stopped)
        == errNone);
    assert(ctx.visited == 2);
    assert(ctx.firstRecord == 2);
    assert(ctx.lastRecord == 3);
    assert(!stopped);

    memset(&ctx, 0, sizeof(ctx));
    stopped = true;
    assert(PSDBVisitSearchRecords(true, 4, count_search_visitor, &ctx, &stopped)
        == errNone);
    assert(ctx.visited == 0);
    assert(!stopped);
    PSDBClose();
}

int main(void)
{
    test_title_length_stops_at_terminator();
    test_title_length_is_bounded();
    test_open_creates_schema();
    test_open_reuses_existing_database();
    test_legacy_database_is_migrated();
    test_unsupported_header_is_refused();
    test_create_and_load_note();
    test_category_read_write_and_validation();
    test_sort_and_find_are_canonical();
    test_duplicate_title_is_rejected();
    test_invalid_titles_and_oversized_body();
    test_save_rename_preserves_category();
    test_save_rename_updates_body();
    test_save_with_same_canonical_title_updates_body();
    test_rename_duplicate_keeps_original_note();
    test_delete_note();
    test_reopen_preserves_categories();
    test_corrupt_appinfo_guard_is_refused();
    test_appinfo_reserved_field_must_be_zero();
    test_newer_appinfo_version_is_refused();
    test_legacy_header_with_appinfo_is_refused();
    test_rename_restores_original_after_transient_failure();
    test_rename_reports_lost_original_when_restore_fails();
    test_operations_reject_missing_database();
    test_db_state_reset_across_operations();
    test_canonical_roundtrip_through_db();
    test_collect_titles_lists_all_and_filters();
    test_collect_titles_counts_unreadable_records();
    test_title_length_helper();
    test_reset_reopens_database();
    test_next_untitled_title_numbers_around_collisions();
    test_next_untitled_title_prefers_plain_name();
    test_next_untitled_title_requires_room();
    test_category_name_helper();
    test_category_name_helper_respects_capacity();
    test_record_info_and_lookup_helpers();
    test_database_identity_helper();
    test_helpers_reject_missing_database();
    test_save_body_keeps_title_and_allows_unvalidated_content();
    test_visit_search_records_reuses_open_database();
    test_visit_search_records_inactive_ignores_open_database();
    test_visit_search_records_inactive_early_stop_closes_search_db();
    test_visit_search_records_early_stop_keeps_open_database();
    test_visit_search_records_closed_database_opens_and_closes();
    test_visit_search_records_closed_early_stop_closes_opened_db();
    test_visit_search_records_missing_database_fails();
    test_visit_search_records_honors_start_record();
    puts("database tests passed");
    return 0;
}
