#include "app.h"
#include "find.h"

static Boolean PSFindIsSpace(UInt8 c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == 0x0b;
}

static Boolean PSFindIsWordByte(UInt8 c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c >= 0x80;
}

static Boolean PSFindIsBoundary(const Char *textP, UInt32 pos)
{
    if (pos == 0) {
        return true;
    }
    return !PSFindIsWordByte((UInt8)textP[pos - 1]);
}

UInt16 PSFindParseWords(const Char *sourceP,
    Char words[][maxFindStrLen + 1], UInt16 maxWords)
{
    UInt16 count;
    UInt16 index;
    UInt16 length;
    UInt8 c;

    count = 0;
    index = 0;
    length = 0;
    if (sourceP == NULL) {
        return 0;
    }
    while (sourceP[index] != '\0' && count < maxWords) {
        c = (UInt8)sourceP[index++];
        if (PSFindIsSpace(c)) {
            if (length > 0) {
                words[count][length] = '\0';
                count++;
                length = 0;
            }
        } else if (length < maxFindStrLen) {
            words[count][length++] = (Char)c;
        }
    }
    if (length > 0 && count < maxWords) {
        words[count][length] = '\0';
        count++;
    }
    return count;
}

UInt16 PSFindTitleLength(const Char *recordP, UInt32 recordSize)
{
    UInt32 length;

    for (length = 0; length < recordSize && recordP[length] != '\0'; length++) {
    }
    return (UInt16)length;
}

static Boolean PSFindWordInField(const Char *fieldP, const Char *wordP,
    UInt16 *posP, UInt16 *lenP)
{
    UInt32 fieldLen;
    UInt32 base;
    UInt32 found;
    UInt32 pos;
    UInt16 length;

    if (fieldP == NULL || wordP == NULL || wordP[0] == '\0' || posP == NULL || lenP == NULL) {
        return false;
    }
    fieldLen = (UInt32)StrLen(fieldP);
    base = 0;
    while (base < fieldLen) {
        if (!TxtFindString(fieldP + base, wordP, &found, &length)) {
            return false;
        }
        if (found > fieldLen - base || length > fieldLen - base - found) {
            return false;
        }
        pos = base + found;
        if (PSFindIsBoundary(fieldP, pos)) {
            *posP = (UInt16)pos;
            *lenP = length;
            return true;
        }
        if (pos >= fieldLen) {
            return false;
        }
        base = pos + 1;
    }
    return false;
}

static Boolean PSFindMatchRecord(const Char *titleP, const Char *bodyP,
    Char words[][maxFindStrLen + 1], UInt16 wordCount, UInt16 *posP,
    UInt16 *fieldP, UInt16 *lenP)
{
    UInt16 wordIndex;
    UInt16 pos;
    UInt16 length;
    UInt16 field;

    for (wordIndex = 0; wordIndex < wordCount; wordIndex++) {
        if (PSFindWordInField(titleP, words[wordIndex], &pos, &length)) {
            field = 0;
        } else if (PSFindWordInField(bodyP, words[wordIndex], &pos, &length)) {
            field = 1;
        } else {
            return false;
        }
        if (wordIndex == 0) {
            *posP = pos;
            *fieldP = field;
            *lenP = length;
        }
    }
    return true;
}

Boolean PSFindRecordMatches(const void *recordP, UInt32 recordSize,
    Char words[][maxFindStrLen + 1], UInt16 wordCount,
    UInt16 *posP, UInt16 *fieldP, UInt16 *lenP)
{
    const Char *titleP;
    const Char *bodyP;
    Char emptyBody[1];
    UInt16 titleLen;

    if (recordP == NULL) {
        return false;
    }
    emptyBody[0] = '\0';
    titleP = (const Char *)recordP;
    titleLen = PSFindTitleLength(titleP, recordSize);
    bodyP = titleLen + 1 < recordSize ? titleP + titleLen + 1 : emptyBody;
    return PSFindMatchRecord(titleP, bodyP, words, wordCount, posP, fieldP, lenP);
}
