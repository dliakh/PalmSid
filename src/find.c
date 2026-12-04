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

static UInt8 PSFindFold(UInt8 c)
{
    if (c >= 'A' && c <= 'Z') {
        return (UInt8)(c + ('a' - 'A'));
    }
    return c;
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

static Boolean PSFindWordInField(const Char *fieldP, UInt16 fieldLen,
    const Char *wordP, UInt16 *posP, UInt16 *lenP)
{
    UInt16 wordLen;
    UInt16 offset;
    UInt16 index;

    if (fieldP == NULL || wordP == NULL || wordP[0] == '\0' ||
            posP == NULL || lenP == NULL) {
        return false;
    }
    wordLen = StrLen(wordP);
    if (wordLen == 0 || wordLen > fieldLen) {
        return false;
    }
    for (offset = 0; offset + wordLen <= fieldLen; offset++) {
        for (index = 0; index < wordLen; index++) {
            if (PSFindFold((UInt8)fieldP[offset + index]) !=
                    PSFindFold((UInt8)wordP[index])) {
                break;
            }
        }
        if (index == wordLen && PSFindIsBoundary(fieldP, offset)) {
            *posP = offset;
            *lenP = wordLen;
            return true;
        }
    }
    return false;
}

static Boolean PSFindMatchRecord(const Char *titleP, UInt16 titleLen,
    const Char *bodyP, UInt16 bodyLen, Char words[][maxFindStrLen + 1],
    UInt16 wordCount, UInt16 *posP, UInt16 *fieldP, UInt16 *lenP)
{
    UInt16 wordIndex;
    UInt16 pos;
    UInt16 length;
    UInt16 field;

    for (wordIndex = 0; wordIndex < wordCount; wordIndex++) {
        if (PSFindWordInField(titleP, titleLen, words[wordIndex], &pos, &length)) {
            field = 0;
        } else if (PSFindWordInField(bodyP, bodyLen, words[wordIndex], &pos, &length)) {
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
    UInt32 titleLen;
    UInt32 bodyRoom;
    UInt32 bodyLen;
    UInt32 index;

    if (recordP == NULL) {
        return false;
    }
    titleP = (const Char *)recordP;
    titleLen = PSFindTitleLength(titleP, recordSize);
    if (titleLen >= recordSize) {
        return false;
    }
    bodyP = titleP + titleLen + 1;
    bodyRoom = recordSize - titleLen - 1;
    bodyLen = 0;
    for (index = 0; index < bodyRoom; index++) {
        if (bodyP[index] == '\0') {
            bodyLen = index;
            break;
        }
    }
    return PSFindMatchRecord(titleP, (UInt16)titleLen, bodyP, (UInt16)bodyLen,
        words, wordCount, posP, fieldP, lenP);
}
