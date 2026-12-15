#include <PalmOS.h>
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
    case PS_ERR_NOT_FOUND:
        return PS_ALERT_NOTE_NOT_FOUND;
    case PS_ERR_DATABASE:
        return PS_ALERT_DATABASE;
    case PS_ERR_NO_LINK:
        return PS_ALERT_NO_LINKS;
    case PS_ERR_INVALID_LINK:
        return PS_ALERT_INVALID_LINK;
    case PS_ERR_INVALID_CATEGORY:
        return PS_ALERT_INVALID_CATEGORY;
    case PS_ERR_UNSUPPORTED_SCHEMA:
        return PS_ALERT_UNSUPPORTED_DATABASE;
    case PS_ERR_CORRUPT_DATABASE:
        return PS_ALERT_CORRUPT_DATABASE;
    case PS_ERR_RESTORE_FAILED:
        return PS_ALERT_RESTORE_FAILED;
    default:
        if ((err & 0xFF00U) == dmErrorClass) {
            return PS_ALERT_DATABASE;
        }
        return PS_ALERT_SAVE_FAILED;
    }
}
