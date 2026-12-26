#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "PalmOS.h"
#include "appstate.h"

static Boolean gPrefExists;
static UInt32 gPrefCreator;
static UInt16 gPrefID;
static Int16 gPrefVersion;
static UInt16 gPrefSize;
static Boolean gPrefSaved;
static union {
    PSPersistState app;
    PSNavPersistState nav;
} gPrefData;
static int gPrefSetCalls;

void *MemSet(void *target, UInt32 size, UInt8 value)
{
    return memset(target, (int)value, (size_t)size);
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

Int16 PrefGetAppPreferences(UInt32 creator, UInt16 id, void *prefs,
    UInt16 *prefsSize, Boolean saved)
{
    UInt16 copySize;

    if (!gPrefExists || creator != gPrefCreator || id != gPrefID ||
        saved != gPrefSaved || prefs == NULL || prefsSize == NULL) {
        return -1;
    }
    copySize = *prefsSize;
    if (copySize > gPrefSize) {
        copySize = gPrefSize;
    }
    if (copySize > (UInt16)sizeof(gPrefData)) {
        copySize = (UInt16)sizeof(gPrefData);
    }
    memcpy(prefs, &gPrefData, copySize);
    *prefsSize = gPrefSize;
    return gPrefVersion;
}

void PrefSetAppPreferences(UInt32 creator, UInt16 id, Int16 version,
    const void *prefs, UInt16 prefsSize, Boolean saved)
{
    UInt16 copySize;

    gPrefSetCalls++;
    if (prefs == NULL || prefsSize == 0) {
        return;
    }
    gPrefCreator = creator;
    gPrefID = id;
    gPrefVersion = version;
    gPrefSize = prefsSize;
    gPrefSaved = saved;
    memset(&gPrefData, 0, sizeof(gPrefData));
    copySize = prefsSize;
    if (copySize > (UInt16)sizeof(gPrefData)) {
        copySize = (UInt16)sizeof(gPrefData);
    }
    memcpy(&gPrefData, prefs, copySize);
    gPrefExists = true;
}

static void reset_prefs(void)
{
    gPrefExists = false;
    gPrefCreator = 0;
    gPrefID = 0;
    gPrefVersion = 0;
    gPrefSize = 0;
    gPrefSaved = false;
    memset(&gPrefData, 0, sizeof(gPrefData));
    gPrefSetCalls = 0;
}

static void seed_raw(const PSPersistState *stateP, UInt16 size, Int16 version)
{
    reset_prefs();
    gPrefExists = true;
    gPrefCreator = PS_DB_CREATOR;
    gPrefID = PS_PERSIST_PREF_ID;
    gPrefVersion = version;
    gPrefSize = size;
    gPrefSaved = true;
    memcpy(&gPrefData.app, stateP, sizeof(*stateP));
}

static void seed_nav_raw(const PSNavPersistState *stateP, UInt16 size,
    Int16 version)
{
    reset_prefs();
    gPrefExists = true;
    gPrefCreator = PS_DB_CREATOR;
    gPrefID = PS_PERSIST_NAV_PREF_ID;
    gPrefVersion = version;
    gPrefSize = size;
    gPrefSaved = true;
    memcpy(&gPrefData.nav, stateP, sizeof(*stateP));
}

static void assert_defaults(const PSPersistState *stateP)
{
    assert(stateP->lastNoteID == 0);
    assert(stateP->version == PS_PERSIST_VERSION);
    assert(stateP->lastFormID == MainForm);
    assert(stateP->category == dmAllCategories);
    assert(stateP->selectedIndex == PS_PERSIST_NO_SELECTION);
    assert(stateP->topItem == 0);
    assert(stateP->hasDraftTitle == 0);
    assert(stateP->draftTitleLen == 0);
    assert(stateP->draftTitle[0] == '\0');
    assert(stateP->titleCursor == 0);
    assert(stateP->bodyCursor == 0);
    assert(stateP->focusField == 0);
}

static void test_defaults(void)
{
    PSPersistState state;

    memset(&state, 0x5a, sizeof(state));
    PSAppStateDefaults(&state);
    assert_defaults(&state);
}

static void test_save_and_load_roundtrip(void)
{
    PSPersistState saved;
    PSPersistState loaded;

    reset_prefs();
    PSAppStateDefaults(&saved);
    saved.lastNoteID = 42UL;
    saved.lastFormID = NoteForm;
    saved.category = 3;
    saved.selectedIndex = 7;
    saved.topItem = 5;
    saved.hasDraftTitle = 1;
    strcpy(saved.draftTitle, "Draft title");
    saved.draftTitleLen = (UInt16)strlen(saved.draftTitle);
    saved.titleCursor = 3;
    saved.bodyCursor = 120;
    saved.focusField = 1;

    PSAppStateSave(&saved);
    assert(gPrefSetCalls == 1);
    assert(gPrefCreator == PS_DB_CREATOR);
    assert(gPrefID == 0x5053);
    assert(gPrefSaved);
    assert(gPrefVersion == PS_PERSIST_VERSION);
    assert(gPrefSize == sizeof(PSPersistState));

    memset(&loaded, 0x5a, sizeof(loaded));
    assert(PSAppStateLoad(&loaded));
    assert(loaded.lastNoteID == 42UL);
    assert(loaded.version == PS_PERSIST_VERSION);
    assert(loaded.lastFormID == NoteForm);
    assert(loaded.category == 3);
    assert(loaded.selectedIndex == 7);
    assert(loaded.topItem == 5);
    assert(loaded.hasDraftTitle == 1);
    assert(loaded.draftTitleLen == (UInt16)strlen("Draft title"));
    assert(strcmp(loaded.draftTitle, "Draft title") == 0);
    assert(loaded.titleCursor == 3);
    assert(loaded.bodyCursor == 120);
    assert(loaded.focusField == 1);
}

static void test_empty_draft_title_roundtrip(void)
{
    PSPersistState saved;
    PSPersistState loaded;

    reset_prefs();
    PSAppStateDefaults(&saved);
    saved.lastFormID = NoteForm;
    saved.lastNoteID = 9UL;
    saved.hasDraftTitle = 1;
    saved.draftTitleLen = 0;
    saved.draftTitle[0] = '\0';

    PSAppStateSave(&saved);
    assert(PSAppStateLoad(&loaded));
    assert(loaded.lastFormID == NoteForm);
    assert(loaded.lastNoteID == 9UL);
    assert(loaded.hasDraftTitle == 1);
    assert(loaded.draftTitleLen == 0);
    assert(loaded.draftTitle[0] == '\0');
}

static void test_missing_preference_returns_defaults(void)
{
    PSPersistState state;

    reset_prefs();
    memset(&state, 0x5a, sizeof(state));
    assert(!PSAppStateLoad(&state));
    assert_defaults(&state);
}

static void assert_rejected(const PSPersistState *raw, UInt16 size, Int16 version)
{
    PSPersistState loaded;

    seed_raw(raw, size, version);
    memset(&loaded, 0x5a, sizeof(loaded));
    assert(!PSAppStateLoad(&loaded));
    assert_defaults(&loaded);
}

static void test_persist_version_is_two(void)
{
    assert(PS_PERSIST_VERSION == 2);
}

static void test_load_rejects_wrong_version(void)
{
    PSPersistState raw;

    PSAppStateDefaults(&raw);
    assert_rejected(&raw, sizeof(raw), PS_PERSIST_VERSION + 1);
    raw.version = PS_PERSIST_VERSION + 1;
    assert_rejected(&raw, sizeof(raw), PS_PERSIST_VERSION);
    raw.version = PS_PERSIST_VERSION;
    assert_rejected(&raw, sizeof(raw), 1);
}

static void test_load_rejects_wrong_size(void)
{
    PSPersistState raw;

    PSAppStateDefaults(&raw);
    assert_rejected(&raw, (UInt16)(sizeof(raw) - 1), PS_PERSIST_VERSION);
    assert_rejected(&raw, (UInt16)(sizeof(raw) + 1), PS_PERSIST_VERSION);
}

static void test_load_rejects_invalid_form(void)
{
    PSPersistState raw;

    PSAppStateDefaults(&raw);
    raw.lastFormID = 9999;
    assert_rejected(&raw, sizeof(raw), PS_PERSIST_VERSION);
}

static void test_load_rejects_invalid_category(void)
{
    PSPersistState raw;

    PSAppStateDefaults(&raw);
    raw.category = dmRecNumCategories;
    assert_rejected(&raw, sizeof(raw), PS_PERSIST_VERSION);
    raw.category = 0xfe;
    assert_rejected(&raw, sizeof(raw), PS_PERSIST_VERSION);
}

static void test_load_rejects_invalid_draft_fields(void)
{
    PSPersistState raw;

    PSAppStateDefaults(&raw);
    raw.hasDraftTitle = 2;
    assert_rejected(&raw, sizeof(raw), PS_PERSIST_VERSION);

    PSAppStateDefaults(&raw);
    raw.hasDraftTitle = 1;
    raw.draftTitleLen = PS_TITLE_MAX + 1;
    assert_rejected(&raw, sizeof(raw), PS_PERSIST_VERSION);

    PSAppStateDefaults(&raw);
    raw.hasDraftTitle = 1;
    raw.draftTitleLen = 3;
    raw.draftTitle[0] = 'a';
    raw.draftTitle[1] = 'b';
    raw.draftTitle[2] = 'c';
    raw.draftTitle[3] = 'x';
    assert_rejected(&raw, sizeof(raw), PS_PERSIST_VERSION);

    PSAppStateDefaults(&raw);
    raw.hasDraftTitle = 1;
    raw.draftTitleLen = 3;
    raw.draftTitle[0] = 'a';
    raw.draftTitle[1] = '\0';
    raw.draftTitle[2] = 'c';
    raw.draftTitle[3] = '\0';
    assert_rejected(&raw, sizeof(raw), PS_PERSIST_VERSION);

    PSAppStateDefaults(&raw);
    raw.hasDraftTitle = 0;
    raw.draftTitleLen = 1;
    assert_rejected(&raw, sizeof(raw), PS_PERSIST_VERSION);
}

static void test_load_rejects_invalid_cursor_fields(void)
{
    PSPersistState raw;

    PSAppStateDefaults(&raw);
    raw.titleCursor = PS_TITLE_MAX + 1;
    assert_rejected(&raw, sizeof(raw), PS_PERSIST_VERSION);

    PSAppStateDefaults(&raw);
    raw.bodyCursor = PS_BODY_MAX + 1;
    assert_rejected(&raw, sizeof(raw), PS_PERSIST_VERSION);

    PSAppStateDefaults(&raw);
    raw.focusField = 2;
    assert_rejected(&raw, sizeof(raw), PS_PERSIST_VERSION);
}

static void test_should_delete_fresh_after_save_data_title_rename(void)
{
    /* SaveData commits a renamed valid title to the record while the session
       still considers the note fresh. Stop must compare the draft title with
       the generated title captured by PSNewNote, not the stored record title. */
    assert(!PSAppStateShouldDeleteFresh("Foo", "Untitled", ""));
    assert(PSAppStateShouldDeleteFresh("Untitled", "Untitled", ""));
    assert(PSAppStateShouldDeleteFresh("", "Untitled", ""));
    assert(PSAppStateShouldDeleteFresh("Untitled 2", "Untitled 2", ""));
    assert(!PSAppStateShouldDeleteFresh("Untitled", "Untitled 2", ""));
}

static void test_should_delete_fresh_requires_exact_generated_title(void)
{
    assert(!PSAppStateShouldDeleteFresh("untitled", "Untitled", ""));
    assert(!PSAppStateShouldDeleteFresh("Untitled ", "Untitled", ""));
    assert(!PSAppStateShouldDeleteFresh("untitled ", "Untitled", ""));
    assert(!PSAppStateShouldDeleteFresh(" Untitled", "Untitled", ""));
}

static void test_should_delete_fresh_requires_empty_body(void)
{
    assert(!PSAppStateShouldDeleteFresh("Untitled", "Untitled", " "));
    assert(!PSAppStateShouldDeleteFresh("", "Untitled", "x"));
    assert(!PSAppStateShouldDeleteFresh("Foo", "Untitled", "body"));
    assert(!PSAppStateShouldDeleteFresh(NULL, "Untitled", ""));
    assert(!PSAppStateShouldDeleteFresh("Untitled", NULL, ""));
    assert(!PSAppStateShouldDeleteFresh("Untitled", "Untitled", NULL));
}


static void assert_nav_defaults(const PSNavPersistState *stateP)
{
    UInt16 index;

    assert(stateP->version == PS_NAV_PERSIST_VERSION);
    assert(stateP->count == 0);
    for (index = 0; index < PS_HISTORY_DEPTH; index++) {
        assert(stateP->titles[index][0] == '\0');
    }
}

static void test_nav_persistence_constants(void)
{
    assert(PS_PERSIST_NAV_PREF_ID == 0x5054);
    assert(PS_NAV_PERSIST_VERSION == 1);
}

static void test_nav_defaults(void)
{
    PSNavPersistState state;

    memset(&state, 0x5a, sizeof(state));
    PSNavPersistDefaults(&state);
    assert_nav_defaults(&state);
    assert(!PSNavPersistValid(NULL));
}

static void test_nav_save_and_load_roundtrip(void)
{
    PSNavPersistState saved;
    PSNavPersistState loaded;

    reset_prefs();
    PSNavPersistDefaults(&saved);
    saved.count = 2;
    strcpy(saved.titles[0], "alpha");
    strcpy(saved.titles[1], "beta two");

    PSNavPersistSave(&saved);
    assert(gPrefSetCalls == 1);
    assert(gPrefCreator == PS_DB_CREATOR);
    assert(gPrefID == 0x5054);
    assert(gPrefSaved);
    assert(gPrefVersion == PS_NAV_PERSIST_VERSION);
    assert(gPrefSize == sizeof(PSNavPersistState));

    memset(&loaded, 0x5a, sizeof(loaded));
    assert(PSNavPersistLoad(&loaded));
    assert(loaded.version == PS_NAV_PERSIST_VERSION);
    assert(loaded.count == 2);
    assert(strcmp(loaded.titles[0], "alpha") == 0);
    assert(strcmp(loaded.titles[1], "beta two") == 0);
    assert(loaded.titles[2][0] == '\0');
}

static void test_nav_missing_preference_returns_defaults(void)
{
    PSNavPersistState state;

    reset_prefs();
    memset(&state, 0x5a, sizeof(state));
    assert(!PSNavPersistLoad(&state));
    assert_nav_defaults(&state);
}

static void assert_nav_rejected(const PSNavPersistState *raw, UInt16 size,
    Int16 version)
{
    PSNavPersistState loaded;

    seed_nav_raw(raw, size, version);
    memset(&loaded, 0x5a, sizeof(loaded));
    assert(!PSNavPersistLoad(&loaded));
    assert_nav_defaults(&loaded);
}

static void test_nav_load_rejects_wrong_version_and_size(void)
{
    PSNavPersistState raw;

    PSNavPersistDefaults(&raw);
    assert_nav_rejected(&raw, sizeof(raw), PS_NAV_PERSIST_VERSION + 1);
    assert_nav_rejected(&raw, sizeof(raw), 0);
    raw.version = PS_NAV_PERSIST_VERSION + 1;
    assert_nav_rejected(&raw, sizeof(raw), PS_NAV_PERSIST_VERSION);
    PSNavPersistDefaults(&raw);
    assert_nav_rejected(&raw, (UInt16)(sizeof(raw) - 1),
        PS_NAV_PERSIST_VERSION);
    assert_nav_rejected(&raw, (UInt16)(sizeof(raw) + 1),
        PS_NAV_PERSIST_VERSION);
}

static void test_nav_load_rejects_invalid_titles(void)
{
    PSNavPersistState raw;

    PSNavPersistDefaults(&raw);
    raw.count = PS_HISTORY_DEPTH + 1;
    assert_nav_rejected(&raw, sizeof(raw), PS_NAV_PERSIST_VERSION);

    PSNavPersistDefaults(&raw);
    raw.count = 1;
    assert_nav_rejected(&raw, sizeof(raw), PS_NAV_PERSIST_VERSION);

    PSNavPersistDefaults(&raw);
    raw.count = 1;
    memset(raw.titles[0], 'a', PS_TITLE_MAX + 1);
    assert_nav_rejected(&raw, sizeof(raw), PS_NAV_PERSIST_VERSION);

    PSNavPersistDefaults(&raw);
    raw.count = 1;
    strcpy(raw.titles[0], "Alpha");
    assert_nav_rejected(&raw, sizeof(raw), PS_NAV_PERSIST_VERSION);

    PSNavPersistDefaults(&raw);
    raw.count = 1;
    strcpy(raw.titles[0], " leading");
    assert_nav_rejected(&raw, sizeof(raw), PS_NAV_PERSIST_VERSION);

    PSNavPersistDefaults(&raw);
    raw.count = 1;
    strcpy(raw.titles[0], "trailing ");
    assert_nav_rejected(&raw, sizeof(raw), PS_NAV_PERSIST_VERSION);

    PSNavPersistDefaults(&raw);
    raw.count = 1;
    strcpy(raw.titles[0], "double  space");
    assert_nav_rejected(&raw, sizeof(raw), PS_NAV_PERSIST_VERSION);

    PSNavPersistDefaults(&raw);
    raw.count = 1;
    strcpy(raw.titles[0], "tab\there");
    assert_nav_rejected(&raw, sizeof(raw), PS_NAV_PERSIST_VERSION);

    PSNavPersistDefaults(&raw);
    raw.count = 2;
    strcpy(raw.titles[0], "ok");
    assert_nav_rejected(&raw, sizeof(raw), PS_NAV_PERSIST_VERSION);
}

static void test_nav_valid_accepts_boundaries(void)
{
    PSNavPersistState state;
    UInt16 index;

    PSNavPersistDefaults(&state);
    assert(PSNavPersistValid(&state));
    state.count = PS_HISTORY_DEPTH;
    for (index = 0; index < PS_HISTORY_DEPTH; index++) {
        strcpy(state.titles[index], "note");
        state.titles[index][4] = (Char)('a' + index);
        state.titles[index][5] = '\0';
    }
    assert(PSNavPersistValid(&state));
    PSNavPersistDefaults(&state);
    state.count = 1;
    memset(state.titles[0], 'a', PS_TITLE_MAX);
    state.titles[0][PS_TITLE_MAX] = '\0';
    assert(PSNavPersistValid(&state));
    state.count = PS_HISTORY_DEPTH + 1;
    assert(!PSNavPersistValid(&state));
}

static void test_nav_save_skips_invalid_state(void)
{
    PSNavPersistState state;

    reset_prefs();
    PSNavPersistDefaults(&state);
    state.count = PS_HISTORY_DEPTH + 1;
    PSNavPersistSave(&state);
    assert(gPrefSetCalls == 0);
    assert(!gPrefExists);
    PSNavPersistDefaults(&state);
    state.count = 1;
    assert(!PSNavPersistValid(&state));
    PSNavPersistSave(&state);
    assert(gPrefSetCalls == 0);
    assert(!gPrefExists);
}

static void test_save_skips_invalid_state(void)
{
    PSPersistState state;

    reset_prefs();
    PSAppStateDefaults(&state);
    state.lastFormID = 9999;
    PSAppStateSave(&state);
    assert(gPrefSetCalls == 0);
    assert(!gPrefExists);
}

static void test_valid_accepts_boundaries(void)
{
    PSPersistState state;

    PSAppStateDefaults(&state);
    assert(PSAppStateValid(&state));
    assert(!PSAppStateValid(NULL));
    state.lastFormID = NoteForm;
    state.category = dmRecNumCategories - 1;
    state.topItem = 0x7fff;
    state.hasDraftTitle = 1;
    state.draftTitleLen = PS_TITLE_MAX;
    memset(state.draftTitle, 'x', PS_TITLE_MAX);
    state.draftTitle[PS_TITLE_MAX] = '\0';
    state.titleCursor = PS_TITLE_MAX;
    state.bodyCursor = PS_BODY_MAX;
    state.focusField = 1;
    assert(PSAppStateValid(&state));
    state.topItem = 0x8000;
    assert(!PSAppStateValid(&state));
    PSAppStateDefaults(&state);
    state.titleCursor = PS_TITLE_MAX + 1;
    assert(!PSAppStateValid(&state));
    PSAppStateDefaults(&state);
    state.bodyCursor = PS_BODY_MAX + 1;
    assert(!PSAppStateValid(&state));
    PSAppStateDefaults(&state);
    state.focusField = 2;
    assert(!PSAppStateValid(&state));
}

int main(void)
{
    test_defaults();
    test_save_and_load_roundtrip();
    test_empty_draft_title_roundtrip();
    test_missing_preference_returns_defaults();
    test_load_rejects_wrong_version();
    test_load_rejects_wrong_size();
    test_load_rejects_invalid_form();
    test_load_rejects_invalid_category();
    test_load_rejects_invalid_draft_fields();
    test_persist_version_is_two();
    test_load_rejects_invalid_cursor_fields();
    test_save_skips_invalid_state();
    test_valid_accepts_boundaries();
    test_nav_persistence_constants();
    test_nav_defaults();
    test_nav_save_and_load_roundtrip();
    test_nav_missing_preference_returns_defaults();
    test_nav_load_rejects_wrong_version_and_size();
    test_nav_load_rejects_invalid_titles();
    test_nav_valid_accepts_boundaries();
    test_nav_save_skips_invalid_state();
    test_should_delete_fresh_after_save_data_title_rename();
    test_should_delete_fresh_requires_exact_generated_title();
    test_should_delete_fresh_requires_empty_body();
    puts("app state tests passed");
    return 0;
}
