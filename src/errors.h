#ifndef PS_ERRORS_H
#define PS_ERRORS_H

/* Application errors; each maps to a dedicated alert. */

#define PS_ERR_BASE appErrorClass
#define PS_ERR_BAD_TITLE (PS_ERR_BASE | 1)
#define PS_ERR_TITLE_TOO_LONG (PS_ERR_BASE | 2)
#define PS_ERR_BODY_TOO_LONG (PS_ERR_BASE | 3)
#define PS_ERR_DUPLICATE_TITLE (PS_ERR_BASE | 4)
#define PS_ERR_NOT_FOUND (PS_ERR_BASE | 5)
#define PS_ERR_DATABASE (PS_ERR_BASE | 6)
#define PS_ERR_NO_LINK (PS_ERR_BASE | 7)
#define PS_ERR_INVALID_LINK (PS_ERR_BASE | 8)
#define PS_ERR_INVALID_CATEGORY (PS_ERR_BASE | 9)
#define PS_ERR_UNSUPPORTED_SCHEMA (PS_ERR_BASE | 10)
#define PS_ERR_CORRUPT_DATABASE (PS_ERR_BASE | 11)
#define PS_ERR_RESTORE_FAILED (PS_ERR_BASE | 12)

#endif
