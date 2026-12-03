#include "app.h"
#include "canonicalize.h"
#include "db.h"

static Char sLinkKeys[PS_MAX_LINKS][PS_TITLE_MAX + 1];
static Char sHistory[PS_HISTORY_DEPTH][PS_TITLE_MAX + 1];
static UInt16 sHistoryCount = 0;

static Boolean PSEngIsSpace(UInt8 c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == 0x0b;
}

static UInt16 PSEngTrimCopy(const Char *source, UInt16 length, Char *target, UInt16 targetCap)
{
    UInt16 start;
    UInt16 end;
    UInt16 index;

    if (targetCap == 0) {
        return 0;
    }
    start = 0;
    end = length;
    while (start < end && PSEngIsSpace((UInt8)source[start])) {
        start++;
    }
    while (end > start && PSEngIsSpace((UInt8)source[end - 1])) {
        end--;
    }
    if (end - start >= targetCap) {
        end = start + targetCap - 1;
    }
    for (index = 0; index < end - start; index++) {
        target[index] = source[start + index];
    }
    target[end - start] = '\0';
    return end - start;
}

Err PSEngCanonicalize(const Char *source, Char *target, UInt16 targetCap)
{
    UInt16 sourceIndex;
    UInt16 targetIndex;
    UInt8 c;
    Boolean pendingSpace;

    if (source == NULL || target == NULL || targetCap == 0) {
        return PS_ERR_BAD_TITLE;
    }
    sourceIndex = 0;
    targetIndex = 0;
    pendingSpace = false;
    while (source[sourceIndex] != '\0') {
        c = (UInt8)source[sourceIndex++];
        if (PSEngIsSpace(c)) {
            if (targetIndex > 0) {
                pendingSpace = true;
            }
        } else if (c < 0x20 || c == 0x7f) {
            continue;
        } else {
            if (pendingSpace) {
                if (targetIndex + 1 >= targetCap) {
                    return PS_ERR_TITLE_TOO_LONG;
                }
                target[targetIndex++] = ' ';
                pendingSpace = false;
            }
            if (targetIndex + 1 >= targetCap) {
                return PS_ERR_TITLE_TOO_LONG;
            }
            if (c >= 'A' && c <= 'Z') {
                c = (UInt8)(c + ('a' - 'A'));
            }
            target[targetIndex++] = (Char)c;
        }
    }
    target[targetIndex] = '\0';
    return errNone;
}

Err PSEngValidateTitle(const Char *title)
{
    Char key[PS_TITLE_MAX + 1];
    Err err;

    if (title == NULL || StrLen(title) > PS_TITLE_MAX) {
        return PS_ERR_TITLE_TOO_LONG;
    }
    err = PSEngCanonicalize(title, key, sizeof(key));
    if (err != errNone) {
        return err;
    }
    if (key[0] == '\0') {
        return PS_ERR_BAD_TITLE;
    }
    return errNone;
}

Boolean PSEngTitlesEqual(const Char *a, const Char *b)
{
    Char keyA[PS_TITLE_MAX + 1];
    Char keyB[PS_TITLE_MAX + 1];

    if (PSEngCanonicalize(a, keyA, sizeof(keyA)) != errNone) {
        return false;
    }
    if (PSEngCanonicalize(b, keyB, sizeof(keyB)) != errNone) {
        return false;
    }
    return StrCompare(keyA, keyB) == 0;
}

static Boolean PSEngFindClosing(const Char *body, UInt16 bodyLength, UInt16 start, UInt16 *endP)
{
    UInt16 index;

    for (index = start; index + 1 < bodyLength; index++) {
        if (body[index] == '\r' || body[index] == '\n') {
            return false;
        }
        if (body[index] == '[' && body[index + 1] == '[') {
            return false;
        }
        if (body[index] == ']' && body[index + 1] == ']') {
            *endP = index;
            return true;
        }
    }
    return false;
}

Err PSEngLinkAtPosition(const Char *body, UInt16 position, Char *targetBuf, UInt16 targetCap)
{
    UInt16 bodyLength;
    UInt16 start;
    UInt16 end;
    UInt16 cursor;
    UInt16 foundStart;

    if (body == NULL || targetBuf == NULL || targetCap == 0) {
        return PS_ERR_BAD_TITLE;
    }
    bodyLength = (UInt16)StrLen(body);
    if (bodyLength < 4) {
        return PS_ERR_NO_LINK;
    }
    if (position > bodyLength) {
        position = bodyLength;
    }
    foundStart = bodyLength;
    for (cursor = 0; cursor + 1 < bodyLength && cursor <= position; cursor++) {
        if (body[cursor] == '[' && body[cursor + 1] == '[') {
            foundStart = cursor;
        }
    }
    start = foundStart;
    if (start == bodyLength || !PSEngFindClosing(body, bodyLength, start + 2, &end)) {
        return PS_ERR_NO_LINK;
    }
    if (position < start || position > end + 1) {
        return PS_ERR_NO_LINK;
    }
    if (PSEngTrimCopy(body + start + 2, end - start - 2, targetBuf, targetCap) == 0) {
        return PS_ERR_INVALID_LINK;
    }
    return PSEngValidateTitle(targetBuf);
}

UInt16 PSEngCollectLinks(const Char *body, Char links[][PS_TITLE_MAX + 1], UInt16 maxLinks)
{
    UInt16 bodyLength;
    UInt16 index;
    UInt16 end;
    UInt16 count;
    UInt16 keyIndex;
    Char key[PS_TITLE_MAX + 1];
    Boolean duplicate;

    if (body == NULL || links == NULL || maxLinks == 0) {
        return 0;
    }
    if (maxLinks > PS_MAX_LINKS) {
        maxLinks = PS_MAX_LINKS;
    }
    bodyLength = (UInt16)StrLen(body);
    count = 0;
    index = 0;
    while (index + 3 < bodyLength && count < maxLinks) {
        if (body[index] == '[' && body[index + 1] == '[') {
            if (PSEngFindClosing(body, bodyLength, index + 2, &end)) {
                if (PSEngTrimCopy(body + index + 2, end - index - 2,
                        links[count], PS_TITLE_MAX + 1) != 0 &&
                    PSEngCanonicalize(links[count], key, sizeof(key)) == errNone &&
                    key[0] != '\0') {
                    duplicate = false;
                    for (keyIndex = 0; keyIndex < count; keyIndex++) {
                        if (StrCompare(sLinkKeys[keyIndex], key) == 0) {
                            duplicate = true;
                            break;
                        }
                    }
                    if (!duplicate) {
                        StrCopy(sLinkKeys[keyIndex], key);
                        count++;
                    }
                }
                index = end + 2;
                continue;
            }
        }
        index++;
    }
    return count;
}

Err PSEngResolveLink(const Char *target, UInt16 *indexP)
{
    Err err;

    err = PSEngValidateTitle(target);
    if (err != errNone) {
        return err;
    }
    return PSDBFindByTitle(target, indexP);
}

void PSNavReset(void)
{
    sHistoryCount = 0;
}

void PSNavPush(const Char *title)
{
    Char key[PS_TITLE_MAX + 1];

    if (PSEngCanonicalize(title, key, sizeof(key)) != errNone || key[0] == '\0') {
        return;
    }
    if (sHistoryCount == PS_HISTORY_DEPTH) {
        MemMove(sHistory[0], sHistory[1],
            (PS_HISTORY_DEPTH - 1) * (PS_TITLE_MAX + 1));
        sHistoryCount--;
    }
    StrCopy(sHistory[sHistoryCount], key);
    sHistoryCount++;
}

Boolean PSNavPop(Char *titleBuf, UInt16 titleCap)
{
    if (sHistoryCount == 0 || titleBuf == NULL || titleCap == 0) {
        return false;
    }
    sHistoryCount--;
    StrNCopy(titleBuf, sHistory[sHistoryCount], titleCap);
    titleBuf[titleCap - 1] = '\0';
    return true;
}

UInt16 PSNavDepth(void)
{
    return sHistoryCount;
}
