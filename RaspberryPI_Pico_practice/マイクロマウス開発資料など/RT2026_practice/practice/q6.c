/**
 * 問6　リングバッファで、直前の5個の合計と平均を出す
 * 0〜9 のキーを押すたびに、その数を入れて、直前の5個の合計と平均を表示します。
 * 毎回5個を足し直さずに、「いちばん古い1個を引いて、新しい1個を足す」で合計を保ちます。
 */
#include <stdio.h>

#include "pico/stdlib.h"

#define RING_NUM 5

static int ring[RING_NUM]; /* 直前の5個                         */
static int ring_idx = 0;   /* 次に上書きする場所（いちばん古い値の場所） */
static int ring_sum = 0;   /* 5個の合計                         */
static int ring_count = 0; /* 今までに入れた個数（多くて5）     */

static int key_now(void)
{
    const int c = getchar_timeout_us(0);
    return (c == PICO_ERROR_TIMEOUT) ? -1 : c;
}

/** 値を1個入れます。 */
static void ring_put(int v)
{
    ring_sum -= ring[ring_idx];            /* いちばん古い値を、合計から引く */
    ring[ring_idx] = v;                    /* その場所に、新しい値を入れる   */
    ring_sum += v;                         /* 新しい値を、合計に足す         */
    ring_idx = (ring_idx + 1) % RING_NUM;  /* 4 の次は 0 に戻る              */
    if (ring_count < RING_NUM) {
        ring_count++;
    }
}

int main(void)
{
    stdio_init_all();

    for (;;) {
        const int c = key_now();
        if (c >= '0' && c <= '9') {
            ring_put(c - '0');
            printf("入れた値 %d / 直前の %d 個の合計 %d / 平均 %.1f\n", c - '0', ring_count, ring_sum,
                   (double)ring_sum / (double)ring_count);
        }
    }
}
