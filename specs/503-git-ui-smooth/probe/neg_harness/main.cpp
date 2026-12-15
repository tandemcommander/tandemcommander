#include <cstdio>
#include <string>
#include <set>
static int g_checks = 0;
static int g_failures = 0;
#define CHECK(cond) do { g_checks++; if (!(cond)) { g_failures++; printf("FAIL %s(%d): %s\n", __FILE__, __LINE__, #cond); } } while (0)
#include "git503_tests.inc"
int main() { TestGit503(); printf("neg: %d checks, %d failed\n", g_checks, g_failures); return g_failures; }
