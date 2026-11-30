/**
 * 問7　小さな状態機械（待ち → 動き出す前の待ち → 動作中 → 終わり → 待ち）
 *   s : 始める      x : 止める
 * 動き出す前の待ち（3秒）はLEDを点けたまま、動作中（5秒）は 0.1秒ごとに点滅します。
 * 1ms ごとに tick_1ms() を1回呼びます（この問いでは、main のループから呼びます）。
 */
#include <stdio.h>

#include "pico/stdlib.h"

#define PIN_LED 25

typedef enum {
    ST_WAIT = 0,  /* 待ち               */
    ST_COUNTDOWN, /* 動き出す前の待ち   */
    ST_RUN,       /* 動作中             */
    ST_DONE,      /* 終わり             */
} state_t;

static state_t  state = ST_WAIT;
static uint32_t state_ms = 0; /* 今の状態に入ってからの時間 [ms] */

static int key_now(void)
{
    const int c = getchar_timeout_us(0);
    return (c == PICO_ERROR_TIMEOUT) ? -1 : c;
}

static const char *state_name(state_t s)
{
    switch (s) {
    case ST_WAIT:      return "待ち";
    case ST_COUNTDOWN: return "動き出す前の待ち";
    case ST_RUN:       return "動作中";
    case ST_DONE:      return "終わり";
    default:           return "不明";
    }
}

/** 状態を変えます。変える所を、この関数だけにします。 */
static void enter(state_t next)
{
    state = next;
    state_ms = 0;
    printf("→ %s\n", state_name(next));
}

/** 1ms 分だけ、進めます。 */
static void tick_1ms(bool req_start, bool req_stop)
{
    state_ms++;

    /* 止める依頼は、動き出す前の待ちと、動作中に受け付けます。 */
    if ((state == ST_COUNTDOWN || state == ST_RUN) && req_stop) {
        gpio_put(PIN_LED, 0);
        printf("止めました（%s に入ってから %lu ms）。\n", state_name(state), (unsigned long)state_ms);
        enter(ST_DONE);
        return;
    }

    switch (state) {
    case ST_WAIT:
        if (req_start) {
            enter(ST_COUNTDOWN);
        }
        break;
    case ST_COUNTDOWN:
        gpio_put(PIN_LED, 1);
        if (state_ms >= 3000) {
            enter(ST_RUN);
        }
        break;
    case ST_RUN:
        gpio_put(PIN_LED, (state_ms / 100) % 2);
        if (state_ms >= 5000) {
            gpio_put(PIN_LED, 0);
            printf("最後まで動きました。\n");
            enter(ST_DONE);
        }
        break;
    case ST_DONE:
        if (state_ms >= 500) {
            enter(ST_WAIT);
        }
        break;
    default:
        break;
    }
}

int main(void)
{
    stdio_init_all();
    gpio_init(PIN_LED);
    gpio_set_dir(PIN_LED, GPIO_OUT);

    for (;;) {
        const int c = key_now();
        tick_1ms(c == 's', c == 'x');
        sleep_ms(1);
    }
}
