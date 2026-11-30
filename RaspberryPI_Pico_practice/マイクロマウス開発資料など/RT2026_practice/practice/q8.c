/**
 * 問8　問7 の状態機械を、1ms のタイマー割り込みに移す
 *   s : 始める      x : 止める
 * 割り込み（timer_cb）：状態を進めて、LEDを動かす。printf は呼ばない。
 * main              ：キーを読んで、依頼の変数を true にする。状態が変わったら、表示する。
 */
#include <stdio.h>

#include "pico/stdlib.h"

#define PIN_LED 25

typedef enum {
    ST_WAIT = 0,
    ST_COUNTDOWN,
    ST_RUN,
    ST_DONE,
} state_t;

/* 割り込みと main の両方が触る変数には、volatile を付けます。 */
static volatile state_t state = ST_WAIT;
static volatile bool    req_start = false; /* main が true にして、割り込みが受け取って false に戻す */
static volatile bool    req_stop = false;
static uint32_t         state_ms = 0;      /* 割り込みの中だけで使う */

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

static void enter(state_t next)
{
    state = next;
    state_ms = 0;
}

/** 1ms ごとに、タイマーから呼ばれます。 */
static bool timer_cb(repeating_timer_t *t)
{
    (void)t;
    state_ms++;

    switch (state) {
    case ST_WAIT:
        req_stop = false; /* 待ちの間の「止める」は、使わないので捨てる */
        if (req_start) {
            req_start = false;
            enter(ST_COUNTDOWN);
        }
        break;
    case ST_COUNTDOWN:
        gpio_put(PIN_LED, 1);
        if (req_stop) {
            req_stop = false;
            gpio_put(PIN_LED, 0);
            enter(ST_DONE);
        } else if (state_ms >= 3000) {
            enter(ST_RUN);
        }
        break;
    case ST_RUN:
        gpio_put(PIN_LED, (state_ms / 100) % 2);
        if (req_stop || state_ms >= 5000) {
            req_stop = false;
            gpio_put(PIN_LED, 0);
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
    return true; /* 次も呼んでもらう */
}

int main(void)
{
    static repeating_timer_t timer; /* タイマーが動いている間ずっと必要なので、static にする */

    stdio_init_all();
    gpio_init(PIN_LED);
    gpio_set_dir(PIN_LED, GPIO_OUT);

    add_repeating_timer_ms(-1, timer_cb, NULL, &timer);

    state_t shown = ST_WAIT; /* 前に表示した状態 */
    for (;;) {
        const int c = key_now();
        if (c == 's' && state == ST_WAIT) {
            req_start = true; /* 待ちの状態のときだけ、依頼を出す */
        }
        if (c == 'x') {
            req_stop = true;
        }

        const state_t now = state; /* volatile の変数は、1回だけ読んで、手元の変数で比べる */
        if (now != shown) {
            printf("→ %s\n", state_name(now));
            shown = now;
        }
    }
}
