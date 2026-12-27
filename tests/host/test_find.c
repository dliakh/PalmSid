#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "fake_dm.h"
#include "find.h"

static void test_parse_words_splits_on_whitespace(void)
{
    Char words[4][maxFindStrLen + 1];
    UInt16 count;

    count = PSFindParseWords("hello \t world\r\nagain\f\vend", words, 4);
    assert(count == 4);
    assert(strcmp(words[0], "hello") == 0);
    assert(strcmp(words[1], "world") == 0);
    assert(strcmp(words[2], "again") == 0);
    assert(strcmp(words[3], "end") == 0);
}

static void test_parse_words_ignores_null_and_empty(void)
{
    Char words[4][maxFindStrLen + 1];
    UInt16 count;

    count = PSFindParseWords(NULL, words, 4);
    assert(count == 0);
    count = PSFindParseWords("   \t\r\n", words, 4);
    assert(count == 0);
}

static void test_parse_words_respects_max_words(void)
{
    Char words[2][maxFindStrLen + 1];
    UInt16 count;

    count = PSFindParseWords("one two three", words, 2);
    assert(count == 2);
    assert(strcmp(words[0], "one") == 0);
    assert(strcmp(words[1], "two") == 0);
}

static void test_parse_words_truncates_long_word(void)
{
    Char words[1][maxFindStrLen + 1];
    Char source[maxFindStrLen + 10];
    UInt16 count;
    UInt16 index;

    for (index = 0; index < maxFindStrLen + 9; index++) {
        source[index] = 'x';
    }
    source[maxFindStrLen + 9] = '\0';
    count = PSFindParseWords(source, words, 1);
    assert(count == 1);
    assert(strlen(words[0]) == (size_t)maxFindStrLen);
}

static void test_record_matches_word_in_title(void)
{
    static const Char record[] = "Hello\0world\0";
    Char words[1][maxFindStrLen + 1];
    UInt16 pos;
    UInt16 field;
    UInt16 length;
    UInt16 count;

    count = PSFindParseWords("hello", words, 1);
    assert(count == 1);
    assert(PSFindRecordMatches(record, sizeof(record) - 1, words, count,
        &pos, &field, &length));
    assert(field == 0);
    assert(pos == 0);
    assert(length == 5);
}

static void test_record_matches_word_in_body(void)
{
    static const Char record[] = "Hello\0world\0";
    Char words[1][maxFindStrLen + 1];
    UInt16 pos;
    UInt16 field;
    UInt16 length;
    UInt16 count;

    count = PSFindParseWords("world", words, 1);
    assert(count == 1);
    assert(PSFindRecordMatches(record, sizeof(record) - 1, words, count,
        &pos, &field, &length));
    assert(field == 1);
    assert(pos == 0);
    assert(length == 5);
}

static void test_record_matches_requires_every_word(void)
{
    static const Char record[] = "Hello\0world\0";
    Char words[2][maxFindStrLen + 1];
    UInt16 pos;
    UInt16 field;
    UInt16 length;

    assert(PSFindParseWords("hello missing", words, 2) == 2);
    assert(!PSFindRecordMatches(record, sizeof(record) - 1, words, 2,
        &pos, &field, &length));
}

static void test_record_matches_whole_word_only(void)
{
    static const Char concatenate[] = "concatenate\0\0";
    static const Char cat[] = "cat\0\0";
    Char words[1][maxFindStrLen + 1];
    UInt16 pos;
    UInt16 field;
    UInt16 length;

    assert(PSFindParseWords("cat", words, 1) == 1);
    assert(!PSFindRecordMatches(concatenate, sizeof(concatenate) - 1, words, 1,
        &pos, &field, &length));
    assert(PSFindRecordMatches(cat, sizeof(cat) - 1, words, 1,
        &pos, &field, &length));
}

static void test_record_matches_reports_first_word_position(void)
{
    static const Char record[] = "Title\0the body has the word\0";
    Char words[2][maxFindStrLen + 1];
    UInt16 pos;
    UInt16 field;
    UInt16 length;

    assert(PSFindParseWords("the word", words, 2) == 2);
    assert(PSFindRecordMatches(record, sizeof(record) - 1, words, 2,
        &pos, &field, &length));
    assert(field == 1);
    assert(pos == 0);
    assert(length == 3);
}

static void test_record_matches_rejects_null(void)
{
    Char words[1][maxFindStrLen + 1];
    UInt16 pos;
    UInt16 field;
    UInt16 length;

    assert(PSFindParseWords("cat", words, 1) == 1);
    assert(!PSFindRecordMatches(NULL, 10, words, 1, &pos, &field, &length));
}

static void test_record_without_title_terminator_does_not_match(void)
{
    static const Char record[] = {'T', 'i', 't', 'l', 'e'};
    Char words[1][maxFindStrLen + 1];
    UInt16 pos;
    UInt16 field;
    UInt16 length;

    assert(PSFindParseWords("title", words, 1) == 1);
    assert(!PSFindRecordMatches(record, sizeof(record), words, 1,
        &pos, &field, &length));
}

static void test_record_without_body_terminator_does_not_match_body(void)
{
    static const Char record[] = {'T', 'i', 't', 'l', 'e', '\0', 'B', 'o', 'd', 'y'};
    Char words[1][maxFindStrLen + 1];
    UInt16 pos;
    UInt16 field;
    UInt16 length;

    assert(PSFindParseWords("body", words, 1) == 1);
    assert(!PSFindRecordMatches(record, sizeof(record), words, 1,
        &pos, &field, &length));
}

static void test_yield_never_at_record_zero(void)
{
    assert(!PSFindShouldYield(0, true));
    assert(!PSFindShouldYield(0, false));
}

static void test_yield_requires_sixteen_records_and_pending_event(void)
{
    UInt16 recordNum;

    for (recordNum = 1; recordNum < 16; recordNum++) {
        assert(!PSFindShouldYield(recordNum, true));
        assert(!PSFindShouldYield(recordNum, false));
    }
    assert(!PSFindShouldYield(16, false));
    assert(PSFindShouldYield(16, true));
    assert(!PSFindShouldYield(17, true));
    assert(!PSFindShouldYield(24, true));
    assert(PSFindShouldYield(32, true));
}

int main(void)
{
    test_parse_words_splits_on_whitespace();
    test_parse_words_ignores_null_and_empty();
    test_parse_words_respects_max_words();
    test_parse_words_truncates_long_word();
    test_record_matches_word_in_title();
    test_record_matches_word_in_body();
    test_record_matches_requires_every_word();
    test_record_matches_whole_word_only();
    test_record_matches_reports_first_word_position();
    test_record_matches_rejects_null();
    test_record_without_title_terminator_does_not_match();
    test_record_without_body_terminator_does_not_match_body();
    test_yield_never_at_record_zero();
    test_yield_requires_sixteen_records_and_pending_event();
    puts("find tests passed");
    return 0;
}
