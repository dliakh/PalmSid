#include "alerts.h"

PSAlertKind PSAlertForError(Err err)
{
    switch (err) {
    case PS_ERR_DUPLICATE_TITLE:
        return PS_ALERT_DUPLICATE_TITLE;
    case PS_ERR_BAD_TITLE:
    case PS_ERR_TITLE_TOO_LONG:
        return PS_ALERT_INVALID_TITLE;
    case PS_ERR_BODY_TOO_LONG:
        return PS_ALERT_BODY_TOO_LONG;
    case PS_ERR_UNSUPPORTED_SCHEMA:
        return PS_ALERT_UNSUPPORTED_DATABASE;
    case PS_ERR_CORRUPT_DATABASE:
        return PS_ALERT_CORRUPT_DATABASE;
    default:
        return PS_ALERT_SAVE_FAILED;
    }
}
