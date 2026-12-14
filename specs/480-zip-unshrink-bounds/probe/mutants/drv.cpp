// standalone driver for unshrink480_tests.inc (timing and mutants)
#include <stdio.h>
#include <string.h>
#include <vector>
#include <windows.h>
static int g_checks = 0, g_failures = 0;
#define CHECK(cond) do { g_checks++; if (!(cond)) { g_failures++; printf("FAIL %s(%d): %s\n", __FILE__, __LINE__, #cond); } } while (0)
#include "unshrink480_tests.inc"
int main() { DWORD t = GetTickCount(); TestUnshrink480(); printf("checks %d failed %d in %lu ms\n", g_checks, g_failures, GetTickCount() - t); return g_failures; }
