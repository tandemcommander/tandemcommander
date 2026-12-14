// Feature 484: a stand-alone driver for the saltests of salisz.h (src/saltests/isz484_tests.inc), used by
// mutants484_fast.py to compile each mutant of the header in seconds instead of rebuilding saltests.
// The CHECK macro and counters are those of src/saltests/saltests.cpp.
#include <stdio.h>
#include <string.h>
#include <vector>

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

#include "isz484_tests.inc"

int main()
{
    TestIszGeometry484();
    printf("saltests: %d checks, %d failed\n", g_checks, g_failures);
    return g_failures;
}
