#ifndef PS_TYPES_H
#define PS_TYPES_H

/*
 * Portable type contract for PalmSid core interfaces.
 *
 * Device builds include <PalmOS.h> before project headers; when the SDK
 * header is present it provides the real types. Host builds use these
 * definitions so core interfaces do not depend on the Palm OS SDK.
 */
#ifndef __PALMOS_H__

#include <stddef.h>

typedef char Char;
typedef unsigned char UInt8;
typedef signed char Int8;
typedef unsigned short UInt16;
typedef signed short Int16;
typedef unsigned int UInt32;
typedef signed int Int32;
typedef unsigned char Boolean;
typedef unsigned long LocalID;
typedef void *MemHandle;
typedef void *MemPtr;
typedef UInt32 Err;

#ifndef true
#define true 1
#endif
#ifndef false
#define false 0
#endif

#ifndef errNone
#define errNone 0
#endif
#ifndef appErrorClass
#define appErrorClass 0x8000
#endif
#ifndef dmErrorClass
#define dmErrorClass 0x0200
#endif
#ifndef dmMaxRecordIndex
#define dmMaxRecordIndex 0xffff
#endif
#ifndef dmErrNotFound
#define dmErrNotFound (dmErrorClass | 7)
#endif
#ifndef dmErrAlreadyExists
#define dmErrAlreadyExists (dmErrorClass | 25)
#endif
#ifndef dmErrMemError
#define dmErrMemError (dmErrorClass | 1)
#endif
#ifndef dmRecNumCategories
#define dmRecNumCategories 16
#endif
#ifndef dmCategoryLength
#define dmCategoryLength 16
#endif
#ifndef dmRecAttrCategoryMask
#define dmRecAttrCategoryMask 0x000f
#endif
#ifndef dmUnfiledCategory
#define dmUnfiledCategory 0
#endif
#ifndef dmAllCategories
#define dmAllCategories 0xff
#endif
#ifndef dmHdrAttrAppInfoDirty
#define dmHdrAttrAppInfoDirty 0x0004
#endif
#ifndef dmModeReadWrite
#define dmModeReadWrite 0x0003
#endif
#ifndef dmModeReadOnly
#define dmModeReadOnly 0x0001
#endif
#ifndef memIDHandle
#define memIDHandle 1
#endif
#ifndef maxFindStrLen
#define maxFindStrLen 16
#endif

#endif /* __PALMOS_H__ */

#endif /* PS_TYPES_H */
