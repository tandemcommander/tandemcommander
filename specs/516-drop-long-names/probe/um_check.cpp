// Feature 516, review 2: the user menu text rule counts UTF-16 units (scratch check, built against
// the branch's salclip.cpp and against a mutated copy - the negative control).
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "salunicode.h"
#include "salpath.h"
#include "salclip.h"

static int failed = 0;
static void Row(const char* what, BOOL ok)
{
    printf("%s: %s\n", what, ok ? "PASS" : "FAIL");
    if (!ok)
        failed++;
}

int main()
{
    char* cmd;
    const char* name;
    BOOL tooLong;
    char cjk[300] = "C:\\T\\";
    for (int i = 0; i < 87; i++)
        strcat(cjk, "\xE4\xB8\xAD");
    BOOL ok = SalUMDropItemTexts(cjk, &cmd, &name, &tooLong);
    Row("C:\\T\\ + 87 CJK (266 bytes, 92 units) -> a button with the whole path", ok && !tooLong && strcmp(cmd, cjk) == 0);
    if (ok)
        free(cmd);

    char* big = (char*)malloc(3 * 32767 + 8);
    memcpy(big, "C:\\", 3);
    for (int i = 3; i < 32766; i++)
        big[i] = 'p';
    big[32766] = 0;
    Row("32766 units fit", SalUMItemTextFits(big));
    big[32766] = 'p';
    big[32767] = 0;
    Row("32767 units refused", !SalUMItemTextFits(big));
    char* p = big;
    for (int i = 0; i < 10922; i++, p += 3)
        memcpy(p, "\xE4\xB8\xAD", 3);
    *p = 0;
    Row("10922 CJK (32766 bytes) fit", SalUMItemTextFits(big));
    free(big);
    printf("failed %d\n", failed);
    return failed;
}
