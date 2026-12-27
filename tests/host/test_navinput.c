#include <assert.h>
#include <stdio.h>

#include "app.h"
#include "navinput.h"

static void test_rocker_events(void)
{
    assert(PSNavDecodeKey(0x0132, 0, 0x0008) == PS_NAV_KEY_UP);
    assert(PSNavDecodeKey(0x0133, 0, 0x0008) == PS_NAV_KEY_DOWN);
    assert(PSNavDecodeKey(0x0134, 0, 0x0008) == PS_NAV_KEY_LEFT);
    assert(PSNavDecodeKey(0x0135, 0, 0x0008) == PS_NAV_KEY_RIGHT);
    assert(PSNavDecodeKey(0x0136, 0, 0x0008) == PS_NAV_KEY_CENTER);
    assert(PSNavDecodeKey(0x0136, 0, 0x0048) == PS_NAV_KEY_NONE);
    assert(PSNavDecodeKey(0x0132, 0, 0) == PS_NAV_KEY_NONE);
    assert(PSNavDecodeKey(0x0136, 0, 0) == PS_NAV_KEY_NONE);
}

static void test_palmone_change_events(void)
{
    assert(PSNavDecodeKey(0x0503, 0x1000, 0) == PS_NAV_KEY_CENTER);
    assert(PSNavDecodeKey(0x0503, 0x1010, 0) == PS_NAV_KEY_NONE);
    assert(PSNavDecodeKey(0x0503, 0x1000, 0x0040) == PS_NAV_KEY_NONE);
    assert(PSNavDecodeKey(0x0503, 0x1001, 0) == PS_NAV_KEY_NONE);

    assert(PSNavDecodeKey(0x0503, 0x0404, 0) == PS_NAV_KEY_LEFT);
    assert(PSNavDecodeKey(0x0503, 0x0808, 0) == PS_NAV_KEY_RIGHT);
    assert(PSNavDecodeKey(0x0503, 0x0101, 0) == PS_NAV_KEY_UP);
    assert(PSNavDecodeKey(0x0503, 0x0202, 0) == PS_NAV_KEY_DOWN);
    assert(PSNavDecodeKey(0x0503, 0x0404, 0x0040) == PS_NAV_KEY_NONE);

    assert(PSNavDecodeKey(0x0503, 0x0004, 0x0040) == PS_NAV_KEY_LEFT);
    assert(PSNavDecodeKey(0x0503, 0x0400, 0) == PS_NAV_KEY_NONE);
    assert(PSNavDecodeKey(0x0503, 0x0000, 0) == PS_NAV_KEY_NONE);
}

static void test_repeat_modifier(void)
{
    assert(PSNavIsRepeat(0x0040));
    assert(PSNavIsRepeat(0x0048));
    assert(!PSNavIsRepeat(0));
    assert(!PSNavIsRepeat(0x0008));
}

static void test_non_nav_keys_are_not_decoded(void)
{
    assert(PSNavDecodeKey(0x000b, 0, 0) == PS_NAV_KEY_NONE);
    assert(PSNavDecodeKey(0x000c, 0, 0) == PS_NAV_KEY_NONE);
    assert(PSNavDecodeKey('a', 0, 0) == PS_NAV_KEY_NONE);
    assert(!PSNavIsNavEvent(0x000b, 0, 0));
    assert(!PSNavIsNavEvent(0x000c, 0, 0));
}

static void test_palmone_page_nav_events(void)
{
    assert(PSNavDecodeKey(0x000b, 0x0101, 0) == PS_NAV_KEY_UP);
    assert(PSNavDecodeKey(0x000c, 0x0202, 0) == PS_NAV_KEY_DOWN);
    assert(PSNavDecodeKey(0x000b, 0x0001, 0x0040) == PS_NAV_KEY_UP);
    assert(PSNavDecodeKey(0x000c, 0x0002, 0x0040) == PS_NAV_KEY_DOWN);
    assert(PSNavDecodeKey(0x000b, 0x0100, 0) == PS_NAV_KEY_NONE);
    assert(PSNavDecodeKey(0x000c, 0x0200, 0) == PS_NAV_KEY_NONE);
    assert(PSNavIsNavEvent(0x000b, 0x0101, 0));
    assert(PSNavIsNavEvent(0x000c, 0x0202, 0));
    assert(PSNavIsNavEvent(0x000b, 0x0100, 0));
    assert(PSNavIsNavEvent(0x0503, 0x1000, 0));
    assert(PSNavIsNavEvent(0x0136, 0, 0x0008));
    assert(!PSNavIsNavEvent(0x0136, 0, 0));
}

int main(void)
{
    test_rocker_events();
    test_palmone_change_events();
    test_palmone_page_nav_events();
    test_non_nav_keys_are_not_decoded();
    test_repeat_modifier();
    puts("nav input tests passed");
    return 0;
}
