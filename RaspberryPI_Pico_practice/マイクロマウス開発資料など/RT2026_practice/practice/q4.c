/**
 * 問4　チャタリングを取り除いてから、押された回数を数える
 * 今の状態と違う値が、20回（20ms）続けて読めたら、状態を変えます。
 */
#include <stdio.h>

#include "pico/stdlib.h"

#define PIN_SW      15
#define DEBOUNCE_MS 20 /* この時間、同じ値が続いたら、押した／離したと決める [ms] */

int main(void)
{
    stdio_init_all();
    gpio_init(PIN_SW);
    gpio_set_dir(PIN_SW, GPIO_IN);
    gpio_pull_up(PIN_SW);

    bool     pressed = false; /* チャタリングを取り除いた後の状態       */
    uint32_t change_ms = 0;   /* 今の pressed と違う値が、続けて読めた時間 */
    uint32_t count = 0;

    for (;;) {
        const bool raw = (gpio_get(PIN_SW) == 0); /* 読んだままの値 */

        if (raw != pressed) {
            change_ms++;
            if (change_ms >= DEBOUNCE_MS) {
                pressed = raw;
                change_ms = 0;
                if (pressed) { /* 離れている → 押された、の変わり目 */
                    count++;
                    printf("押された回数 = %lu\n", (unsigned long)count);
                }
            }
        } else {
            change_ms = 0; /* 同じ値に戻ったら、数え直し */
        }
        sleep_ms(1);
    }
}
