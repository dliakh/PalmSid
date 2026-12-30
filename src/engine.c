#include <PalmOS.h>
#include "app.h"
#include "engine.h"
#include "canonicalize.h"
#include "db.h"

static Char sLinkKeys[PS_MAX_LINKS][PS_TITLE_MAX + 1];

Boolean PSEngIsSpace(UInt8 c)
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

static UInt16 PSEngExtractLinkTarget(const Char *raw, UInt16 rawLen,
    Char *targetBuf, UInt16 targetCap)
{
    UInt16 pipeIndex;
    UInt16 targetLen;

    targetLen = rawLen;
    for (pipeIndex = 0; pipeIndex < rawLen; pipeIndex++) {
        if (raw[pipeIndex] == '|') {
            targetLen = pipeIndex;
            if (targetLen > 0 && raw[targetLen - 1] == '\\') {
                targetLen--;
            }
            break;
        }
    }
    return PSEngTrimCopy(raw, targetLen, targetBuf, targetCap);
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
    if (position < start + 2 || position > end) {
        return PS_ERR_NO_LINK;
    }
    if (PSEngExtractLinkTarget(body + start + 2, end - start - 2, targetBuf, targetCap) == 0) {
        return PS_ERR_INVALID_LINK;
    }
    return PSEngValidateTitle(targetBuf);
}

Err PSEngLinkSpanTarget(const Char *body, const PSLinkSpan *spanP,
    Char *targetBuf, UInt16 targetCap)
{
    UInt16 bodyLength;
    UInt16 closing;

    if (body == NULL || spanP == NULL || targetBuf == NULL || targetCap == 0) {
        return PS_ERR_BAD_TITLE;
    }
    bodyLength = (UInt16)StrLen(body);
    if (spanP->start > spanP->end || spanP->end > bodyLength ||
        (UInt16)(spanP->end - spanP->start) < 4 ||
        body[spanP->start] != '[' || body[spanP->start + 1] != '[' ||
        body[spanP->end - 2] != ']' || body[spanP->end - 1] != ']') {
        return PS_ERR_NO_LINK;
    }
    if (!PSEngFindClosing(body, spanP->end, (UInt16)(spanP->start + 2), &closing) ||
        closing != (UInt16)(spanP->end - 2)) {
        return PS_ERR_NO_LINK;
    }
    if (PSEngExtractLinkTarget(body + spanP->start + 2,
            (UInt16)(spanP->end - spanP->start - 4), targetBuf, targetCap) == 0) {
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
                if (PSEngExtractLinkTarget(body + index + 2, end - index - 2,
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

UInt16 PSEngCollectLinkSpans(const Char *body, PSLinkSpan *spansP, UInt16 maxSpans)
{
    UInt16 bodyLength;
    UInt16 index;
    UInt16 end;
    UInt16 count;
    Char target[PS_TITLE_MAX + 1];

    if (body == NULL || spansP == NULL || maxSpans == 0) {
        return 0;
    }
    if (maxSpans > PS_MAX_LINK_SPANS) {
        maxSpans = PS_MAX_LINK_SPANS;
    }
    bodyLength = (UInt16)StrLen(body);
    count = 0;
    index = 0;
    while (index + 3 < bodyLength && count < maxSpans) {
        if (body[index] == '[' && body[index + 1] == '[') {
            if (PSEngFindClosing(body, bodyLength, index + 2, &end)) {
                if (PSEngExtractLinkTarget(body + index + 2, end - index - 2,
                        target, sizeof(target)) != 0 &&
                    PSEngValidateTitle(target) == errNone) {
                    spansP[count].start = index;
                    spansP[count].end = end + 2;
                    count++;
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

static Boolean PSEngSelectionInBounds(const Char *text, UInt16 start, UInt16 end)
{
    if (text == NULL || start > end) {
        return false;
    }
    return end <= (UInt16)StrLen(text);
}

static Boolean PSEngSelectionHasLineBreak(const Char *text, UInt16 start, UInt16 end)
{
    UInt16 index;

    for (index = start; index < end; index++) {
        if (text[index] == '\r' || text[index] == '\n') {
            return true;
        }
    }
    return false;
}

UInt16 PSEngNewLinkText(const Char *text, UInt16 start, UInt16 end,
    Char *outBuf, UInt16 outCap)
{
    UInt16 sliceLen;
    UInt16 outputLen;
    UInt16 index;

    if (outBuf == NULL || outCap < 5 || !PSEngSelectionInBounds(text, start, end)) {
        return 0;
    }
    if (start < end && PSEngSelectionHasLineBreak(text, start, end)) {
        return 0;
    }
    sliceLen = (UInt16)(end - start);
    if ((UInt32)sliceLen + 5 > outCap) {
        return 0;
    }
    outputLen = (UInt16)(sliceLen + 4);
    outBuf[0] = '[';
    outBuf[1] = '[';
    for (index = 0; index < sliceLen; index++) {
        outBuf[index + 2] = text[start + index];
    }
    outBuf[sliceLen + 2] = ']';
    outBuf[sliceLen + 3] = ']';
    outBuf[outputLen] = '\0';
    return outputLen;
}

Err PSEngValidateLinkSelection(const Char *text, UInt16 start, UInt16 end)
{
    Char target[PS_TITLE_MAX + 1];
    UInt16 sliceLen;
    UInt16 index;

    if (!PSEngSelectionInBounds(text, start, end)) {
        return PS_ERR_BAD_TITLE;
    }
    if (start == end) {
        return errNone;
    }
    if (PSEngSelectionHasLineBreak(text, start, end)) {
        return PS_ERR_BAD_TITLE;
    }
    sliceLen = (UInt16)(end - start);
    if (sliceLen > PS_TITLE_MAX) {
        return PS_ERR_TITLE_TOO_LONG;
    }
    for (index = 0; index < sliceLen; index++) {
        switch (text[start + index]) {
        case '#':
        case '^':
        case '[':
        case ']':
        case '|':
            return PS_ERR_INVALID_LINK;
        default:
            break;
        }
    }
    for (index = 0; index < sliceLen; index++) {
        target[index] = text[start + index];
    }
    target[sliceLen] = '\0';
    return PSEngValidateTitle(target);
}

Err PSEngLinkSpanAtSelection(const Char *body, UInt16 selStart, UInt16 selEnd,
    Char *targetBuf, UInt16 targetCap)
{
    UInt16 bodyLength;
    UInt16 index;
    UInt16 end;
    PSLinkSpan span;
    Char target[PS_TITLE_MAX + 1];

    if (body == NULL || targetBuf == NULL || targetCap == 0) {
        return PS_ERR_BAD_TITLE;
    }
    if (selStart >= selEnd) {
        return PS_ERR_NO_LINK;
    }
    bodyLength = (UInt16)StrLen(body);
    index = 0;
    while (index + 3 < bodyLength) {
        if (body[index] == '[' && body[index + 1] == '[') {
            if (PSEngFindClosing(body, bodyLength, index + 2, &end)) {
                if (PSEngExtractLinkTarget(body + index + 2, end - index - 2,
                        target, sizeof(target)) != 0 &&
                    PSEngValidateTitle(target) == errNone) {
                    span.start = index;
                    span.end = (UInt16)(end + 2);
                    if (span.start <= selStart && selEnd <= span.end) {
                        return PSEngLinkSpanTarget(body, &span, targetBuf, targetCap);
                    }
                }
                index = (UInt16)(end + 2);
                continue;
            }
        }
        index++;
    }
    return PS_ERR_NO_LINK;
}


