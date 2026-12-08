// scratch driver: git457 + git458 rows against a chosen salgitcred.h (old = HEAD, new = tree)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string>
#include <vector>
#include <algorithm>
#include <functional>

static int g_checks = 0;
static int g_failures = 0;
#define CHECK(cond) \
    do \
    { \
        g_checks++; \
        if (!(cond)) \
        { \
            g_failures++; \
            printf("FAIL %s(%d): %s\n", __FILE__, __LINE__, #cond); \
        } \
    } while (0)

#include "git457_tests.inc"
#include "git458_tests.inc"

int main()
{
    TestGit457();
    TestGit458();
    printf("checks: %d checks, %d failed\n", g_checks, g_failures);
    return g_failures;
}
