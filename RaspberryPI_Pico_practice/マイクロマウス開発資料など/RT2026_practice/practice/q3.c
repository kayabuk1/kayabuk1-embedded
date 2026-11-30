/**
 * 問3　スイッチが押された回数を数える（変わり目を見つける）
 * 「前の回は離れていて、今の回は押されている」ときに、1 増やします。
 * チャタリングは、まだ取り除きません。1回押しただけで、2 以上増えることがあります（問4 で直します）。
 */
#include <stdio.h>

#include "pico/stdlib.h"

#define PIN_SW 15 /* スイッチ。押すと GND につながる（マイコンの中のプルアップを使う） */

int main(void)
{
    stdio_init_all();
    gpio_init(PIN_SW);
    gpio_set_dir(PIN_SW, GPIO_IN);
    gpio_pull_up(PIN_SW);

    bool     prev = false; /* 前の回に、押されていたか */
    uint32_t count = 0;    /* 押された回数             */

    for (;;) {
        const bool now = (gpio_get(PIN_SW) == 0); /* 押すと L なので、0 のときが「押されている」 */
        if (now && !prev) {
            count++;
            printf("押された回数 = %lu\n", (unsigned long)count);
        }
        prev = now;
        sleep_ms(1);
    }
}
