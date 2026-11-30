/**
 * 問5　値を範囲に収める（+ と - のキーで、0〜100 の値を変える）
 * 値が大きいほど、LEDが速く点滅します。sleep_ms() を使わずに、時刻を見て点滅させます。
 */
#include <stdio.h>

#include "pico/stdlib.h"

#define PIN_LED 25

static int key_now(void)
{
    const int c = getchar_timeout_us(0);
    return (c == PICO_ERROR_TIMEOUT) ? -1 : c;
}

/** x を、lo 以上 hi 以下に収めて返します。 */
static int clampi(int x, int lo, int hi)
{
    if (x < lo) {
        return lo;
    }
    if (x > hi) {
        return hi;
    }
    return x;
}

/** 値を、棒と数で表示します。例：[#####     ] 50 */
static void print_level(int level)
{
    printf("[");
    for (int i = 0; i < 10; i++) {
        printf("%c", (i < level / 10) ? '#' : ' ');
    }
    printf("] %d\n", level);
}

int main(void)
{
    stdio_init_all();
    gpio_init(PIN_LED);
    gpio_set_dir(PIN_LED, GPIO_OUT);

    int  level = 50;
    bool on = false;
    absolute_time_t next = make_timeout_time_ms(100); /* 次に、点く・消えるを入れ替える時刻 */

    for (;;) {
        const int c = key_now();
        if (c == '+' || c == '-') {
            level = clampi(level + ((c == '+') ? 10 : -10), 0, 100);
            print_level(level);
        }

        if (time_reached(next)) {
            on = !on;
            gpio_put(PIN_LED, on);
            /* level が 0 のとき 550ms、100 のとき 50ms ごとに入れ替える */
            next = make_timeout_time_ms(50 + (100 - level) * 5);
        }
    }
}
