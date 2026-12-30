#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "db.h"
#include "engine.h"

static const Char *gFakeTitles[] = {" Apple ", "banana", "Cherry"};
static const UInt16 gFakeCount = sizeof(gFakeTitles) / sizeof(gFakeTitles[0]);

UInt16 StrLen(const Char *string)
{
    UInt16 length;

    for (length = 0; string[length] != '\0'; length++) {
    }
    return length;
}

Int16 StrCompare(const Char *first, const Char *second)
{
    while (*first != '\0' && *first == *second) {
        first++;
        second++;
    }
    if ((UInt8)*first < (UInt8)*second) {
        return -1;
    }
    if ((UInt8)*first > (UInt8)*second) {
        return 1;
    }
    return 0;
}

Char *StrCopy(Char *target, const Char *source)
{
    strcpy(target, source);
    return target;
}

Char *StrNCopy(Char *target, const Char *source, Int16 count)
{
    Int16 index;

    for (index = 0; index < count && source[index] != '\0'; index++) {
        target[index] = source[index];
    }
    target[index] = '\0';
    return target;
}

void *MemMove(void *target, const void *source, size_t count)
{
    return memmove(target, source, count);
}

Err PSDBFindByTitle(const Char *title, UInt16 *indexP)
{
    Char key[PS_TITLE_MAX + 1];
    Char candidate[PS_TITLE_MAX + 1];
    UInt16 index;

    if (PSEngCanonicalize(title, key, sizeof(key)) != errNone) {
        return PS_ERR_BAD_TITLE;
    }
    for (index = 0; index < gFakeCount; index++) {
        if (PSEngCanonicalize(gFakeTitles[index], candidate, sizeof(candidate)) == errNone &&
            StrCompare(key, candidate) == 0) {
            *indexP = index;
            return errNone;
        }
    }
    return PS_ERR_NOT_FOUND;
}

static void test_canonicalize(void)
{
    Char output[PS_TITLE_MAX + 1];

    assert(PSEngCanonicalize("  Hello   WORLD\t", output, sizeof(output)) == errNone);
    assert(StrCompare(output, "hello world") == 0);
    assert(PSEngCanonicalize("A\001B\002C", output, sizeof(output)) == errNone);
    assert(StrCompare(output, "abc") == 0);
    assert(PSEngCanonicalize("   ", output, sizeof(output)) == errNone);
    assert(output[0] == '\0');
    assert(PSEngCanonicalize("keep-punctuation!?", output, sizeof(output)) == errNone);
    assert(StrCompare(output, "keep-punctuation!?") == 0);
    assert(PSEngCanonicalize("\177delete\177", output, sizeof(output)) == errNone);
    assert(StrCompare(output, "delete") == 0);
    {
        Char a[PS_TITLE_MAX + 1];
        Char b[PS_TITLE_MAX + 1];
        assert(PSEngCanonicalize("  The  Note ", a, sizeof(a)) == errNone);
        assert(PSEngCanonicalize("the note", b, sizeof(b)) == errNone);
        assert(StrCompare(a, b) == 0);
    }
    assert(PSEngIsSpace((UInt8)' '));
    assert(PSEngIsSpace((UInt8)'\t'));
    assert(PSEngIsSpace((UInt8)'\r'));
    assert(PSEngIsSpace((UInt8)'\n'));
    assert(PSEngIsSpace((UInt8)'\f'));
    assert(PSEngIsSpace((UInt8)0x0b));
    assert(!PSEngIsSpace((UInt8)'A'));
    assert(!PSEngIsSpace((UInt8)'0'));
}

static int hex_value(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

static int parse_hex(const char *text, unsigned char *out, UInt16 cap)
{
    UInt16 count;
    int high;
    int low;

    count = 0;
    while (*text != '\0' && *text != '\n' && *text != '\r' && *text != '\t') {
        high = hex_value(text[0]);
        low = text[1] != '\0' ? hex_value(text[1]) : -1;
        if (high < 0 || low < 0 || count >= cap) {
            return -1;
        }
        out[count++] = (unsigned char)((high << 4) | low);
        text += 2;
    }
    return (int)count;
}

static void test_canonical_fixture(const char *path)
{
    FILE *file;
    char line[512];
    char *tab;
    unsigned char raw[PS_TITLE_MAX + 1];
    unsigned char expected[PS_TITLE_MAX + 1];
    Char source[PS_TITLE_MAX + 1];
    Char output[PS_TITLE_MAX + 1];
    int rawLength;
    int expectedLength;
    int outputLength;
    UInt16 index;

    file = fopen(path, "r");
    assert(file != NULL);
    while (fgets(line, sizeof(line), file) != NULL) {
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') {
            continue;
        }
        tab = strchr(line, '\t');
        assert(tab != NULL);
        *tab = '\0';
        rawLength = parse_hex(line, raw, PS_TITLE_MAX);
        expectedLength = parse_hex(tab + 1, expected, PS_TITLE_MAX);
        assert(rawLength >= 0 && expectedLength >= 0);
        for (index = 0; index < (UInt16)rawLength; index++) {
            source[index] = (Char)raw[index];
        }
        source[rawLength] = '\0';
        assert(PSEngCanonicalize(source, output, sizeof(output)) == errNone);
        outputLength = (int)StrLen(output);
        assert(outputLength == expectedLength);
        assert(memcmp(output, expected, (size_t)outputLength) == 0);
    }
    fclose(file);
}

static void test_validate(void)
{
    Char longTitle[PS_TITLE_MAX + 2];

    assert(PSEngValidateTitle("Valid Note") == errNone);
    assert(PSEngValidateTitle("   ") == PS_ERR_BAD_TITLE);
    memset(longTitle, 'x', PS_TITLE_MAX + 1);
    longTitle[PS_TITLE_MAX + 1] = '\0';
    assert(PSEngValidateTitle(longTitle) == PS_ERR_TITLE_TOO_LONG);
}

static void test_links(void)
{
    const Char *body = "See [[Alice]] and [[bob]]";
    Char target[PS_TITLE_MAX + 1];
    Char links[PS_MAX_LINKS][PS_TITLE_MAX + 1];
    UInt16 count;

    assert(PSEngLinkAtPosition(body, 6, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "Alice") == 0);
    assert(PSEngLinkAtPosition(body, 21, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "bob") == 0);
    assert(PSEngLinkAtPosition(body, 0, target, sizeof(target)) == PS_ERR_NO_LINK);
    assert(PSEngLinkAtPosition("[[]]", 2, target, sizeof(target)) == PS_ERR_INVALID_LINK);

    count = PSEngCollectLinks("[[Alice]] [[alice]] [[Bob]]", links, PS_MAX_LINKS);
    assert(count == 2);
    assert(StrCompare(links[0], "Alice") == 0);
    assert(StrCompare(links[1], "Bob") == 0);
}

static void test_link_alias_resolution(void)
{
    const Char *body = "See [[link|Al]] end";
    Char target[PS_TITLE_MAX + 1];

    assert(PSEngLinkAtPosition(body, 6, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkAtPosition(body, 9, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkAtPosition(body, 10, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkAtPosition(body, 11, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkAtPosition(body, 13, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkAtPosition(body, 14, target, sizeof(target)) == PS_ERR_NO_LINK);
    assert(PSEngLinkAtPosition(body, 4, target, sizeof(target)) == PS_ERR_NO_LINK);

    assert(PSEngLinkAtPosition("[[ link |Al]]", 3, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkAtPosition("[[link|]]", 3, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkAtPosition("[[link|a|b]]", 8, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkAtPosition("[[|alias]]", 3, target, sizeof(target)) == PS_ERR_INVALID_LINK);
    assert(PSEngLinkAtPosition("[[   |alias]]", 4, target, sizeof(target)) == PS_ERR_INVALID_LINK);

    assert(PSEngLinkAtPosition("[[Note\\|Alias]]", 3, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "Note") == 0);
    assert(PSEngLinkAtPosition("[[Note\\\\|Alias]]", 3, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "Note\\") == 0);
    assert(PSEngLinkAtPosition("[[Note\\]]", 3, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "Note\\") == 0);
    assert(PSEngLinkAtPosition("[[\\|Alias]]", 2, target, sizeof(target)) == PS_ERR_INVALID_LINK);
}

static void test_link_alias_spans_and_picker(void)
{
    const Char *body = "See [[Alice|Al]] end";
    PSLinkSpan spans[4];
    Char links[PS_MAX_LINKS][PS_TITLE_MAX + 1];
    Char target[PS_TITLE_MAX + 1];
    UInt16 count;

    assert(PSEngCollectLinkSpans(body, spans, 4) == 1);
    assert(spans[0].start == 4 && spans[0].end == 16);
    assert(PSEngLinkSpanTarget(body, &spans[0], target, sizeof(target)) == errNone);
    assert(StrCompare(target, "Alice") == 0);

    assert(PSEngCollectLinkSpans("[[|alias]] [[Alice|Al]]", spans, 4) == 1);
    assert(spans[0].start == 11 && spans[0].end == 23);
    assert(PSEngCollectLinkSpans("[[Alice|a\nb]]", spans, 4) == 0);
    assert(PSEngCollectLinkSpans("[[a\nb|alias]]", spans, 4) == 0);
    assert(PSEngCollectLinkSpans("[[Alice|a[[b]]", spans, 4) == 1);
    assert(spans[0].start == 9 && spans[0].end == 14);
    assert(PSEngCollectLinkSpans("[[Alice[[b|Al]]", spans, 4) == 1);
    assert(spans[0].start == 7 && spans[0].end == 15);

    count = PSEngCollectLinks("[[Alice|Al]] [[Alice|A.]] [[Bob|B]]", links, PS_MAX_LINKS);
    assert(count == 2);
    assert(StrCompare(links[0], "Alice") == 0);
    assert(StrCompare(links[1], "Bob") == 0);
    count = PSEngCollectLinks("[[|alias]] [[Alice|Al]]", links, PS_MAX_LINKS);
    assert(count == 1);
    assert(StrCompare(links[0], "Alice") == 0);
    count = PSEngCollectLinks("[[ link |Al]] [[LINK|Other]]", links, PS_MAX_LINKS);
    assert(count == 1);
    assert(StrCompare(links[0], "link") == 0);
}

static void test_link_alias_selection(void)
{
    const Char *body = "See [[link|Al]] end";
    Char target[PS_TITLE_MAX + 1];

    assert(PSEngLinkSpanAtSelection(body, 6, 10, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkSpanAtSelection(body, 11, 13, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkSpanAtSelection(body, 6, 13, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkSpanAtSelection(body, 4, 15, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "link") == 0);
    assert(PSEngLinkSpanAtSelection(body, 4, 16, target, sizeof(target)) == PS_ERR_NO_LINK);
    assert(PSEngLinkSpanAtSelection(body, 11, 11, target, sizeof(target)) == PS_ERR_NO_LINK);
    assert(PSEngLinkSpanAtSelection("[[|alias]]", 3, 4, target, sizeof(target)) != errNone);
    assert(PSEngLinkSpanAtSelection("[[Note\\|Alias]]", 8, 13, target,
            sizeof(target)) == errNone);
    assert(StrCompare(target, "Note") == 0);
}

static void test_link_alias_limits_and_titles(void)
{
    Char body[PS_TITLE_MAX + 120];
    Char over[PS_TITLE_MAX + 20];
    Char target[PS_TITLE_MAX + 1];
    Char links[PS_MAX_LINKS][PS_TITLE_MAX + 1];
    UInt16 index;

    body[0] = '[';
    body[1] = '[';
    for (index = 0; index < PS_TITLE_MAX; index++) {
        body[index + 2] = 'x';
    }
    body[PS_TITLE_MAX + 2] = '|';
    for (index = 0; index < 100; index++) {
        body[PS_TITLE_MAX + 3 + index] = 'a';
    }
    body[PS_TITLE_MAX + 103] = ']';
    body[PS_TITLE_MAX + 104] = ']';
    body[PS_TITLE_MAX + 105] = '\0';
    assert(PSEngLinkAtPosition(body, 10, target, sizeof(target)) == errNone);
    assert(StrLen(target) == PS_TITLE_MAX);
    assert(PSEngCollectLinks(body, links, PS_MAX_LINKS) == 1);
    assert(StrLen(links[0]) == PS_TITLE_MAX);

    over[0] = '[';
    over[1] = '[';
    for (index = 0; index < PS_TITLE_MAX + 1; index++) {
        over[index + 2] = 'y';
    }
    over[PS_TITLE_MAX + 3] = '|';
    over[PS_TITLE_MAX + 4] = 'z';
    over[PS_TITLE_MAX + 5] = ']';
    over[PS_TITLE_MAX + 6] = ']';
    over[PS_TITLE_MAX + 7] = '\0';
    assert(PSEngLinkAtPosition(over, 10, target, sizeof(target)) == errNone);
    assert(StrLen(target) == PS_TITLE_MAX);

    assert(PSEngValidateTitle("A|B#C^D[E]") == errNone);
    assert(PSEngValidateLinkSelection("a|b", 0, 1) == errNone);
    assert(PSEngValidateLinkSelection("a|b", 0, 3) == errNone);
    assert(PSEngValidateLinkSelection("a|", 0, 2) == errNone);
    assert(PSEngValidateLinkSelection(" a | b ", 0, 7) == errNone);
    assert(PSEngValidateLinkSelection("|b", 0, 2) == PS_ERR_INVALID_LINK);
    assert(PSEngValidateLinkSelection("   |b", 0, 5) == PS_ERR_INVALID_LINK);
    assert(PSEngValidateLinkSelection("a#b", 0, 3) == PS_ERR_INVALID_LINK);
    assert(PSEngValidateLinkSelection("a^b", 0, 3) == PS_ERR_INVALID_LINK);
    assert(PSEngValidateLinkSelection("a[b", 0, 3) == PS_ERR_INVALID_LINK);
    assert(PSEngValidateLinkSelection("a]b", 0, 3) == PS_ERR_INVALID_LINK);
    assert(PSEngValidateLinkSelection("a#b", 0, 1) == errNone);
}

static void test_link_spans(void)
{
    PSLinkSpan spans[4];
    Char body[] = "See [[Alice]] and [[bob]]";

    assert(PSEngCollectLinkSpans(body, spans, 4) == 2);
    assert(spans[0].start == 4 && spans[0].end == 13);
    assert(spans[1].start == 18 && spans[1].end == 25);

    /* repeats included, in text order */
    assert(PSEngCollectLinkSpans("[[Alice]] [[alice]] [[Bob]]", spans, 4) == 3);
    assert(spans[0].start == 0 && spans[1].start == 10 && spans[2].start == 20);

    /* invalid forms skipped; nested inner link found */
    assert(PSEngCollectLinkSpans("[[]] [[  ]] [[a\nb]]", spans, 4) == 0);
    assert(PSEngCollectLinkSpans("[[a[[b]]", spans, 4) == 1);
    assert(spans[0].start == 3 && spans[0].end == 8);
    assert(PSEngCollectLinkSpans("[[  Alice  ]]", spans, 4) == 1);
    assert(PSEngCollectLinkSpans(body, spans, 1) == 1); /* cap */
}

static void test_link_span_target(void)
{
    const Char *body = "See [[Alice]] and [[  bob  ]]";
    const Char *bracketBody = "[[[foo]]";
    PSLinkSpan spans[4];
    PSLinkSpan bad;
    Char target[PS_TITLE_MAX + 1];

    assert(PSEngCollectLinkSpans(body, spans, 4) == 2);
    assert(PSEngLinkSpanTarget(body, &spans[0], target, sizeof(target)) == errNone);
    assert(StrCompare(target, "Alice") == 0);
    assert(PSEngLinkSpanTarget(body, &spans[1], target, sizeof(target)) == errNone);
    assert(StrCompare(target, "bob") == 0);

    /* A title that starts with '[' must be extracted from the selected span. */
    assert(PSEngCollectLinkSpans(bracketBody, spans, 4) == 1);
    assert(spans[0].start == 0 && spans[0].end == 8);
    assert(PSEngLinkSpanTarget(bracketBody, &spans[0], target, sizeof(target)) == errNone);
    assert(StrCompare(target, "[foo") == 0);
    assert(PSEngLinkAtPosition(bracketBody, 2, target, sizeof(target)) == PS_ERR_NO_LINK);

    bad.start = 0;
    bad.end = 999;
    assert(PSEngLinkSpanTarget(body, &bad, target, sizeof(target)) == PS_ERR_NO_LINK);
    bad.start = 6;
    bad.end = 4;
    assert(PSEngLinkSpanTarget(body, &bad, target, sizeof(target)) == PS_ERR_NO_LINK);
    bad.start = 0;
    bad.end = 4;
    assert(PSEngLinkSpanTarget("[[]]", &bad, target, sizeof(target)) == PS_ERR_INVALID_LINK);

    /* Synthetic spans with interiors the scanner rejects are not links. */
    bad.start = 0;
    bad.end = 8;
    assert(PSEngLinkSpanTarget("[[a[[b]]", &bad, target, sizeof(target)) == PS_ERR_NO_LINK);
    bad.end = 7;
    assert(PSEngLinkSpanTarget("[[a\nb]]", &bad, target, sizeof(target)) == PS_ERR_NO_LINK);
    assert(PSEngLinkSpanTarget("[[a\rb]]", &bad, target, sizeof(target)) == PS_ERR_NO_LINK);
}

static void test_link_cursor_boundaries(void)
{
    const Char *body = "[[Hello]]\n[[Another Note]]";
    Char target[PS_TITLE_MAX + 1];

    /* Opening a note puts the cursor at 0; a cursor before [[ is not on a link. */
    assert(PSEngLinkAtPosition(body, 0, target, sizeof(target)) == PS_ERR_NO_LINK);
    assert(PSEngLinkAtPosition(body, 1, target, sizeof(target)) == PS_ERR_NO_LINK);
    assert(PSEngLinkAtPosition(body, 10, target, sizeof(target)) == PS_ERR_NO_LINK);
    assert(PSEngLinkAtPosition(body, 11, target, sizeof(target)) == PS_ERR_NO_LINK);

    /* A cursor on the link title or before the closing ]] is on the link. */
    assert(PSEngLinkAtPosition(body, 2, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "Hello") == 0);
    assert(PSEngLinkAtPosition(body, 7, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "Hello") == 0);
    assert(PSEngLinkAtPosition(body, 12, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "Another Note") == 0);
    assert(PSEngLinkAtPosition(body, 24, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "Another Note") == 0);

    /* A cursor between or after the closing ]] is outside the link. */
    assert(PSEngLinkAtPosition(body, 8, target, sizeof(target)) == PS_ERR_NO_LINK);
    assert(PSEngLinkAtPosition(body, 9, target, sizeof(target)) == PS_ERR_NO_LINK);
    assert(PSEngLinkAtPosition(body, 25, target, sizeof(target)) == PS_ERR_NO_LINK);
    assert(PSEngLinkAtPosition(body, 26, target, sizeof(target)) == PS_ERR_NO_LINK);
}

static void test_new_link_text(void)
{
    Char out[PS_BODY_MAX + 6];

    assert(PSEngNewLinkText("hello world", 0, 5, out, sizeof(out)) == 9);
    assert(StrCompare(out, "[[hello]]") == 0);
    assert(PSEngNewLinkText("hello world", 6, 11, out, sizeof(out)) == 9);
    assert(StrCompare(out, "[[world]]") == 0);
    assert(PSEngNewLinkText("hello", 2, 2, out, sizeof(out)) == 4);
    assert(StrCompare(out, "[[]]") == 0);
    assert(PSEngNewLinkText("a[b", 0, 3, out, sizeof(out)) == 7);
    assert(StrCompare(out, "[[a[b]]") == 0);
    assert(PSEngNewLinkText("line1\nline2", 0, 11, out, sizeof(out)) == 0);
    assert(PSEngNewLinkText("line1\rline2", 0, 11, out, sizeof(out)) == 0);
    assert(PSEngNewLinkText("abc", 0, 2, out, 6) == 0);
    assert(PSEngNewLinkText("abc", 2, 1, out, sizeof(out)) == 0);
    assert(PSEngNewLinkText("abc", 0, 4, out, sizeof(out)) == 0);
    assert(PSEngNewLinkText(NULL, 0, 1, out, sizeof(out)) == 0);
    assert(PSEngNewLinkText("abc", 0, 1, NULL, 8) == 0);
}

static void test_validate_link_selection(void)
{
    Char tooLong[PS_TITLE_MAX + 2];
    UInt16 index;

    assert(PSEngValidateLinkSelection("hello world", 0, 5) == errNone);
    assert(PSEngValidateLinkSelection("hello", 2, 2) == errNone);
    assert(PSEngValidateLinkSelection("   ", 0, 3) != errNone);
    assert(PSEngValidateLinkSelection("a\nb", 0, 3) != errNone);
    assert(PSEngValidateLinkSelection("a\rb", 0, 3) != errNone);
    assert(PSEngValidateLinkSelection(NULL, 0, 1) != errNone);
    assert(PSEngValidateLinkSelection("abc", 2, 1) != errNone);
    assert(PSEngValidateLinkSelection("abc", 0, 4) != errNone);
    for (index = 0; index < PS_TITLE_MAX + 1; index++) {
        tooLong[index] = 'x';
    }
    tooLong[PS_TITLE_MAX + 1] = '\0';
    assert(PSEngValidateLinkSelection(tooLong, 0, PS_TITLE_MAX + 1) != errNone);
}

static void test_link_span_at_selection(void)
{
    const Char *body = "See [[Alice]] and [[bob]]";
    Char target[PS_TITLE_MAX + 1];

    assert(PSEngLinkSpanAtSelection(body, 6, 11, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "Alice") == 0);
    assert(PSEngLinkSpanAtSelection(body, 4, 13, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "Alice") == 0);
    assert(PSEngLinkSpanAtSelection(body, 18, 23, target, sizeof(target)) == errNone);
    assert(StrCompare(target, "bob") == 0);
    assert(PSEngLinkSpanAtSelection(body, 4, 13 + 5, target, sizeof(target)) == PS_ERR_NO_LINK);
    assert(PSEngLinkSpanAtSelection(body, 10, 10, target, sizeof(target)) == PS_ERR_NO_LINK);
    assert(PSEngLinkSpanAtSelection(body, 0, 3, target, sizeof(target)) == PS_ERR_NO_LINK);
    assert(PSEngLinkSpanAtSelection("bad [[ ]]", 5, 6, target, sizeof(target)) != errNone);
}

static void test_resolve(void)
{
    UInt16 index;

    assert(PSEngResolveLink("  APPLE ", &index) == errNone);
    assert(index == 0);
    assert(PSEngResolveLink("cherrY", &index) == errNone);
    assert(index == 2);
    assert(PSEngResolveLink("missing", &index) == PS_ERR_NOT_FOUND);
}

int main(int argc, char **argv)
{
    test_canonicalize();
    if (argc > 1) {
        test_canonical_fixture(argv[1]);
    }
    test_validate();
    test_links();
    test_link_alias_resolution();
    test_link_alias_spans_and_picker();
    test_link_alias_selection();
    test_link_alias_limits_and_titles();
    test_link_spans();
    test_link_span_target();
    test_link_cursor_boundaries();
    test_new_link_text();
    test_validate_link_selection();
    test_link_span_at_selection();
    test_resolve();
    puts("engine tests passed");
    return 0;
}
