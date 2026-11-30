/**
 * 問2　1〜9 のキーで、その回数だけLEDを点滅させる
 * 例：3 を押すと、3回点滅して「3回、点滅しました。」
 */
#include <stdio.h>

#include "pico/stdlib.h"

#define PIN_LED 25 /* Pico の基板の上のLED */

static int key_now(void)
{
    const int c = getchar_timeout_us(0);
    return (c == PICO_ERROR_TIMEOUT) ? -1 : c;
}

/** LEDを、n 回点滅させます。 */
static void blink(int n)
{
    for (int i = 0; i < n; i++) {
        gpio_put(PIN_LED, 1);
        sleep_ms(150);
        gpio_put(PIN_LED, 0);
        sleep_ms(150);
    }
}

int main(void)
{
    stdio_init_all();
    gpio_init(PIN_LED);
    gpio_set_dir(PIN_LED, GPIO_OUT);

    for (;;) {
        const int c = key_now();
        if (c < 0) {
            continue;
        }
        if (c >= '1' && c <= '9') {
            const int n = c - '0'; /* 文字の '3' を、数の 3 に直す */
            blink(n);
            printf("%d回、点滅しました。\n", n);
        } else if (c != '\r' && c != '\n') {
            printf("1〜9 のキーを押してください。\n");
        }
    }
}
