#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "navigation.h"

static UInt16 resolveIndex;
static Err resolveResult;
static Err createResult;
static Err loadResult;
static Boolean confirmResult;
static int resolveCalls;
static int confirmCalls;
static int createCalls;
static int loadCalls;
static int pushCalls;
static UInt16 loadedIndex;
static Char pushedTitle[PS_TITLE_MAX + 1];
static Char mutableTitle[PS_TITLE_MAX + 1];

static void reset_recorder(void)
{
    resolveIndex = 0;
    resolveResult = errNone;
    createResult = errNone;
    loadResult = errNone;
    confirmResult = true;
    resolveCalls = 0;
    confirmCalls = 0;
    createCalls = 0;
    loadCalls = 0;
    pushCalls = 0;
    loadedIndex = 0;
    pushedTitle[0] = '\0';
}

static Err fake_resolve(const Char *target, UInt16 *indexP)
{
    (void)target;
    resolveCalls++;
    if (resolveResult == errNone) {
        *indexP = resolveIndex;
    } else {
        *indexP = 0;
    }
    return resolveResult;
}

static Boolean fake_confirm(const Char *target)
{
    (void)target;
    confirmCalls++;
    return confirmResult;
}

static Err fake_create(const Char *target, UInt16 *indexP)
{
    (void)target;
    createCalls++;
    *indexP = resolveIndex;
    return createResult;
}

static Err fake_load(UInt16 index)
{
    loadCalls++;
    loadedIndex = index;
    return loadResult;
}

static Err fake_load_mutating(UInt16 index)
{
    loadCalls++;
    loadedIndex = index;
    strcpy(mutableTitle, "Target");
    return loadResult;
}

static void fake_push(const Char *title)
{
    pushCalls++;
    strcpy(pushedTitle, title);
}

static const PSNavLinkOps ops = {
    fake_resolve,
    fake_confirm,
    fake_create,
    fake_load,
    fake_push
};

static const PSNavLinkOps mutatingOps = {
    fake_resolve,
    fake_confirm,
    fake_create,
    fake_load_mutating,
    fake_push
};

static void test_successful_follow_loads_and_navigates(void)
{
    Boolean navigated;

    reset_recorder();
    resolveIndex = 5;
    assert(PSNavFollowLink(&ops, "Target", "Current", &navigated) == errNone);
    assert(navigated == true);
    assert(resolveCalls == 1);
    assert(confirmCalls == 0);
    assert(createCalls == 0);
    assert(loadCalls == 1);
    assert(loadedIndex == 5);
    assert(pushCalls == 1);
    assert(strcmp(pushedTitle, "Current") == 0);
}

/* A fake load that overwrites gTitle, as PSLoadNote does on device. */
static void test_follow_pushes_origin_title_after_load_overwrites_buffer(void)
{
    Boolean navigated;

    reset_recorder();
    strcpy(mutableTitle, "Current");
    resolveIndex = 5;
    assert(PSNavFollowLink(&mutatingOps, "Target", mutableTitle, &navigated)
        == errNone);
    assert(navigated == true);
    assert(loadCalls == 1);
    assert(pushCalls == 1);
    assert(strcmp(pushedTitle, "Current") == 0);
}

static void test_resolve_failure_is_returned_without_loading(void)
{
    Boolean navigated;

    reset_recorder();
    resolveResult = PS_ERR_INVALID_LINK;
    assert(PSNavFollowLink(&ops, "Target", "Current", &navigated)
        == PS_ERR_INVALID_LINK);
    assert(navigated == false);
    assert(loadCalls == 0);
    assert(createCalls == 0);
}

static void test_cancelled_create_returns_without_loading(void)
{
    Boolean navigated;

    reset_recorder();
    resolveResult = PS_ERR_NOT_FOUND;
    confirmResult = false;
    assert(PSNavFollowLink(&ops, "Target", "Current", &navigated) == errNone);
    assert(navigated == false);
    assert(confirmCalls == 1);
    assert(createCalls == 0);
    assert(loadCalls == 0);
}

static void test_confirmed_create_then_loads(void)
{
    Boolean navigated;

    reset_recorder();
    resolveResult = PS_ERR_NOT_FOUND;
    confirmResult = true;
    resolveIndex = 7;
    assert(PSNavFollowLink(&ops, "Target", "Current", &navigated) == errNone);
    assert(navigated == true);
    assert(confirmCalls == 1);
    assert(createCalls == 1);
    assert(loadCalls == 1);
    assert(loadedIndex == 7);
    assert(pushCalls == 1);
}

static void test_create_failure_is_returned_without_loading(void)
{
    Boolean navigated;

    reset_recorder();
    resolveResult = PS_ERR_NOT_FOUND;
    confirmResult = true;
    createResult = PS_ERR_DUPLICATE_TITLE;
    assert(PSNavFollowLink(&ops, "Target", "Current", &navigated)
        == PS_ERR_DUPLICATE_TITLE);
    assert(navigated == false);
    assert(createCalls == 1);
    assert(loadCalls == 0);
}

static void test_load_failure_is_returned(void)
{
    Boolean navigated;

    reset_recorder();
    loadResult = PS_ERR_DATABASE;
    assert(PSNavFollowLink(&ops, "Target", "Current", &navigated)
        == PS_ERR_DATABASE);
    assert(navigated == false);
    assert(loadCalls == 1);
}

static void test_failed_resolve_does_not_push_history(void)
{
    Boolean navigated;

    reset_recorder();
    resolveResult = PS_ERR_INVALID_LINK;
    assert(PSNavFollowLink(&ops, "Target", "Current", &navigated)
        == PS_ERR_INVALID_LINK);
    assert(pushCalls == 0);
}

static void test_cancelled_create_does_not_push_history(void)
{
    Boolean navigated;

    reset_recorder();
    resolveResult = PS_ERR_NOT_FOUND;
    confirmResult = false;
    assert(PSNavFollowLink(&ops, "Target", "Current", &navigated) == errNone);
    assert(pushCalls == 0);
}

static void test_create_failure_does_not_push_history(void)
{
    Boolean navigated;

    reset_recorder();
    resolveResult = PS_ERR_NOT_FOUND;
    confirmResult = true;
    createResult = PS_ERR_DUPLICATE_TITLE;
    assert(PSNavFollowLink(&ops, "Target", "Current", &navigated)
        == PS_ERR_DUPLICATE_TITLE);
    assert(pushCalls == 0);
}

static void test_load_failure_does_not_push_history(void)
{
    Boolean navigated;

    reset_recorder();
    loadResult = PS_ERR_DATABASE;
    assert(PSNavFollowLink(&ops, "Target", "Current", &navigated)
        == PS_ERR_DATABASE);
    assert(pushCalls == 0);
}

int main(void)
{
    test_successful_follow_loads_and_navigates();
    test_follow_pushes_origin_title_after_load_overwrites_buffer();
    test_resolve_failure_is_returned_without_loading();
    test_cancelled_create_returns_without_loading();
    test_confirmed_create_then_loads();
    test_create_failure_is_returned_without_loading();
    test_load_failure_is_returned();
    test_failed_resolve_does_not_push_history();
    test_cancelled_create_does_not_push_history();
    test_create_failure_does_not_push_history();
    test_load_failure_does_not_push_history();
    puts("navigation tests passed");
    return 0;
}
