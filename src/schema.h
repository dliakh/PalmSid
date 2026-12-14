#ifndef PS_SCHEMA_H
#define PS_SCHEMA_H

/* Palm database identity and on-device schema layout. */

#define PS_DB_NAME "PalmSidDB"
#define PS_DB_CREATOR 'PlmS'
#define PS_DB_TYPE 'DATA'
#define PS_DB_VERSION_LEGACY 0
#define PS_DB_VERSION_CATEGORIES 1
#define PS_DB_SCHEMA_CURRENT PS_DB_VERSION_CATEGORIES
#define PS_APP_INFO_MAGIC 'PS01'
#define PS_APP_INFO_MAGIC_OFFSET 276
#define PS_APP_INFO_VERSION_OFFSET 280
#define PS_APP_INFO_EXT_SIZE 8
#define PS_CATEGORY_STRINGS 1000

/* Packed-record size limits. */

#define PS_TITLE_MAX 80
#define PS_BODY_MAX 4096

#endif
