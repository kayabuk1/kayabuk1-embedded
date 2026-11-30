/**
 * 問1　押したキーを、文字と数で表示する
 * 例：a を押すと  'a' = 97 (0x61)
 */
#include <stdio.h>

#include "pico/stdlib.h"

/** キーが押されていれば、その文字を返します。押されていなければ -1 を返します。 */
static int key_now(void)
{
    const int c = getchar_timeout_us(0);
    return (c == PICO_ERROR_TIMEOUT) ? -1 : c;
}

int main(void)
{
    stdio_init_all();

    for (;;) {
        const int c = key_now();
        if (c < 0) {
            continue; /* キーが来ていない */
        }
        /* 改行などの、目に見えない文字（32 より小さい数）は、そのまま表示すると画面が乱れるので、? にします。 */
        const char shown = (c >= 32 && c < 127) ? (char)c : '?';
        printf("'%c' = %d (0x%02X)\n", shown, c, (unsigned)c);
    }
}
