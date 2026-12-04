/* Design record 0232, section 9: wizard notifications and list cells. */
#include <stdio.h>
#include <string.h>
#include "../installer/rdcu_wiz31.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

static int measure(void *context, const char *text, int length)
{
    int i, width = 0;

    (void)context;
    for (i = 0; i < length; ++i) {
        if (text[i] == '.') width += 1;
        else if (text[i] == 'W') width += 4;
        else width += 2;
    }
    return width;
}

int main(void)
{
    static const struct {
        int page, count, button;
        LONG result;
        int expected;
    } cases[] = {
        { 0, 3, PSBTN_NEXT, 0, 1 },
        { 1, 3, PSBTN_NEXT, 0, 2 },
        { 1, 3, PSBTN_NEXT, -1, 1 },
        { 2, 3, PSBTN_NEXT, 0, 2 },
        { 2, 3, PSBTN_BACK, 0, 1 },
        { 1, 3, PSBTN_BACK, -1, 1 },
        { 0, 3, PSBTN_BACK, 0, 0 },
        { 0, 1, PSBTN_NEXT, 0, 0 },
        { 0, 1, PSBTN_BACK, 0, 0 },
        { 2, 3, PSBTN_FINISH, 0, RDCU31_ACCEPT },
        { 2, 3, PSBTN_FINISH, TRUE, 2 },
        { 1, 3, PSBTN_CANCEL, 0, RDCU31_CANCEL },
        { 1, 3, PSBTN_CANCEL, TRUE, 1 },
        { 1, 3, PSBTN_HELP, 0, 1 },
        { 1, 3, PSBTN_OK, 0, 1 }
    };
    static const struct {
        const char *text;
        int width;
        const char *expected;
    } cells[] = {
        { "", 0, "" },
        { "Wide", 10, "Wide" },
        { "Wide", 9, "Wi..." },
        { "Wide", 4, "..." },
        { "Wide", 2, "" },
        { "aaaWW", 9, "aaa..." }
    };
    unsigned i, checks = 0;
    int failures = 0;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        if (rdcu31_wiz_action(cases[i].page, cases[i].count, cases[i].button,
                              cases[i].result) != cases[i].expected) {
            printf("FAIL wizard action case %u\n", i);
            ++failures;
        }
    }
    checks += i;
    for (i = 0; i < sizeof(cells) / sizeof(cells[0]); ++i) {
        char text[24];

        strcpy(text, cells[i].text);
        rdcu31_fit_cell(text, cells[i].width, measure, NULL);
        if (strcmp(text, cells[i].expected) != 0 ||
            measure(NULL, text, (int)strlen(text)) > cells[i].width) {
            printf("FAIL fit cell case %u\n", i);
            ++failures;
        }
    }
    printf("%u checks, %d failures\n", checks + i, failures);
    return failures != 0;
}
