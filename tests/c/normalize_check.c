/* Runs dwr_normalize_flags (common/dwr.c) on one flag code the way cli/main.c does and prints "<odd> <code>".
 * Needs no ROM, so CI can run the C/Python normalize parity check.
 * Built and run by tests/archipelago/test_normalize_parity.py. */
#include <stdio.h>
#include <string.h>
#include "dwr.c"

int main(int argc, char **argv)
{
    char code[64] = {0};
    uint8_t raw[28] = {0};
    BOOL odd;
    int length;

    if (argc < 2 || strlen(argv[1]) > 44)
        return 2;
    strcpy(code, argv[1]);
    base32_decode((uint8_t *)code, raw);
    odd = dwr_normalize_flags(raw);
    raw[27] &= FLAGS_27_USED;
    length = FLAG_CODE_LENGTH(raw);
    base32_encode(raw, 28, (uint8_t *)code);
    code[length] = '\0';
    printf("%d %s\n", odd ? 1 : 0, code);
    return 0;
}
