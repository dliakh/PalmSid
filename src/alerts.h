#ifndef PS_ALERTS_H
#define PS_ALERTS_H

#include "app.h"

typedef enum PSAlertKindTag {
    PS_ALERT_SAVE_FAILED = 0,
    PS_ALERT_DUPLICATE_TITLE,
    PS_ALERT_INVALID_TITLE,
    PS_ALERT_BODY_TOO_LONG,
    PS_ALERT_UNSUPPORTED_DATABASE,
    PS_ALERT_CORRUPT_DATABASE
} PSAlertKind;

PSAlertKind PSAlertForError(Err err);

#endif
