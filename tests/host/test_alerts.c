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

int main(void)
{
    test_existing_error_mappings();
    test_unknown_error_uses_save_failed();
    puts("alert tests passed");
    return 0;
}
