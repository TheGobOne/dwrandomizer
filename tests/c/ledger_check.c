/* Drives the placement ledger (common/dwr.c, DWR_LEDGER) on a blank buffer, with no ROM.
 * Modes: "ok" (probes and blocks given back are fine, exit 0), "overlap" (a block lands on placed code, the
 * ledger must stop the build), "ffend" (placed code ends in $FF beside free $FF, must stop).
 * Built with -DDWR_LEDGER by tests/archipelago/test_ledger.py. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dwr.c"

int main(int argc, char **argv)
{
    uint8_t *content = malloc(0x10000);

    if (argc < 2 || !content)
        return 2;
    memset(content, 0xff, 0x10000);
    ledger_reset();
    if (strcmp(argv[1], "ok") == 0) {
        ledger_take(content, 0x300, 8);                   /* a probe: nothing written */
        ledger_take(content, 0x302, 8);                   /* lands on the probe: fine */
        memset(&content[0x302], 0x12, 8);                 /* place the whole block: real builds write all of it */
        ledger_check(content);
    } else if (strcmp(argv[1], "overlap") == 0) {
        ledger_take(content, 0x200, 8);
        memset(&content[0x200], 0x12, 8);                 /* placed code */
        ledger_take(content, 0x204, 8);                   /* overlaps it: must stop */
    } else if (strcmp(argv[1], "ffend") == 0) {
        ledger_take(content, 0x400, 4);
        memset(&content[0x400], 0x12, 3);
        content[0x403] = 0xff;                            /* code ends in $FF ... */
        content[0x404] = 0xff;                            /* ... beside free $FF */
        ledger_check(content);
    } else
        return 2;
    printf("ledger passed\n");
    return 0;
}
