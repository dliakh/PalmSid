#ifndef PALMOS_H
#define PALMOS_H

#include <stddef.h>

typedef char Char;
typedef unsigned char UInt8;
typedef signed char Int8;
typedef unsigned short UInt16;
typedef signed short Int16;
typedef unsigned long UInt32;
typedef unsigned char Boolean;

#define true 1
#define false 0

typedef void *DmOpenRef;
typedef UInt32 Err;
#define errNone 0
#define appErrorClass 0x8000
#define dmMaxRecordIndex 0xffff

extern UInt16 StrLen(const Char *string);
extern Int16 StrCompare(const Char *first, const Char *second);
extern Char *StrCopy(Char *target, const Char *source);
extern Char *StrNCopy(Char *target, const Char *source, Int16 count);
extern void *MemMove(void *target, const void *source, size_t count);

#endif
