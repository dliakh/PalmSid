#ifndef PS_APP_H
#define PS_APP_H

#include <PalmOS.h>

#define PS_DB_NAME "PalmSidDB"
#define PS_DB_CREATOR 'PlmS'
#define PS_DB_TYPE 'DATA'

#define PS_TITLE_MAX 80
#define PS_BODY_MAX 4096
#define PS_HISTORY_DEPTH 16
#define PS_MAX_LINKS 32
#define PS_FILTER_MAX 40
#define PS_VISIBLE_ITEMS 11
#define PS_SEPARATOR_X1 2
#define PS_SEPARATOR_X2 158
#define PS_SEPARATOR_Y 30

#define PS_ERR_BASE appErrorClass
#define PS_ERR_BAD_TITLE (PS_ERR_BASE | 1)
#define PS_ERR_TITLE_TOO_LONG (PS_ERR_BASE | 2)
#define PS_ERR_BODY_TOO_LONG (PS_ERR_BASE | 3)
#define PS_ERR_DUPLICATE_TITLE (PS_ERR_BASE | 4)
#define PS_ERR_NOT_FOUND (PS_ERR_BASE | 5)
#define PS_ERR_DATABASE (PS_ERR_BASE | 6)
#define PS_ERR_NO_LINK (PS_ERR_BASE | 7)
#define PS_ERR_INVALID_LINK (PS_ERR_BASE | 8)

#endif
