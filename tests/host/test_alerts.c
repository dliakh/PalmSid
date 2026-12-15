#include <assert.h>
#include <stdio.h>

#include "alerts.h"

static void test_existing_error_mappings(void)
{
    assert(PSAlertForError(PS_ERR_DUPLICATE_TITLE) == PS_ALERT_DUPLICATE_TITLE);
    assert(PSAlertForError(PS_ERR_BAD_TITLE) == PS_ALERT_INVALID_TITLE);
    assert(PSAlertForError(PS_ERR_TITLE_TOO_LONG) == PS_ALERT_INVALID_TITLE);
    assert(PSAlertForError(PS_ERR_BODY_TOO_LONG) == PS_ALERT_BODY_TOO_LONG);
    assert(PSAlertForError(PS_ERR_UNSUPPORTED_SCHEMA) == PS_ALERT_UNSUPPORTED_DATABASE);
    assert(PSAlertForError(PS_ERR_CORRUPT_DATABASE) == PS_ALERT_CORRUPT_DATABASE);
}

static void test_unknown_error_uses_save_failed(void)
{
    assert(PSAlertForError((Err)0x1234) == PS_ALERT_SAVE_FAILED);
}

static void test_specific_error_mappings(void)
{
    assert(PSAlertForError(PS_ERR_NOT_FOUND) == PS_ALERT_NOTE_NOT_FOUND);
    assert(PSAlertForError(PS_ERR_DATABASE) == PS_ALERT_DATABASE);
    assert(PSAlertForError(dmErrMemError) == PS_ALERT_DATABASE);
    assert(PSAlertForError(dmErrNotFound) == PS_ALERT_DATABASE);
    assert(PSAlertForError(dmErrAlreadyExists) == PS_ALERT_DATABASE);
    assert(PSAlertForError(PS_ERR_NO_LINK) == PS_ALERT_NO_LINKS);
    assert(PSAlertForError(PS_ERR_INVALID_LINK) == PS_ALERT_INVALID_LINK);
    assert(PSAlertForError(PS_ERR_INVALID_CATEGORY) == PS_ALERT_INVALID_CATEGORY);
    assert(PSAlertForError(PS_ERR_RESTORE_FAILED) == PS_ALERT_RESTORE_FAILED);
}

int main(void)
{
    test_existing_error_mappings();
    test_unknown_error_uses_save_failed();
    test_specific_error_mappings();
    puts("alert tests passed");
    return 0;
}
