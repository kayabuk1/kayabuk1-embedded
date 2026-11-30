/**
 * @file  main.c
 * @brief いちばん小さい「シリアルで動かす動作確認メニュー」です（Raspberry Pi Pico）。
 *
 * PCのシリアルの画面から、キーを1つ送ると、その番号の確認を実行します。
 *   1 : 基板の上のLEDを、3回点滅させる        （1回動かして、終わる型）
 *   2 : スイッチの状態を、0.2秒ごとに表示する  （くり返し表示して、キーで戻る型）
 *   3 : 起動してからの時間を表示する            （値を1回表示する型）
 *   ? : メニューを表示する
 *
 * 配線：スイッチを、GP15 と GND の間につなぎます（つながなくても、1 と 3 は試せます）。
 */
#include <stdio.h>

#include "pico/stdio_usb.h"
#include "pico/stdlib.h"

#define PIN_LED 25 /* Pico の基板の上のLED */
#define PIN_SW  15 /* スイッチ。押すと GND につながる（マイコンの中のプルアップを使う） */

/** キーが押されていれば、その文字を返します。押されていなければ -1 を返します。 */
static int key_now(void)
{
    const int c = getchar_timeout_us(0);
    return (c == PICO_ERROR_TIMEOUT) ? -1 : c;
}

/** ms だけ待ちます。その間にキーが押されたら true を返して、すぐ戻ります。 */
static bool wait_or_key(uint32_t ms)
{
    const absolute_time_t until = make_timeout_time_ms(ms);
    while (!time_reached(until)) {
        if (key_now() >= 0) {
            return true;
        }
    }
    return false;
}

static void test_led(void)
{
    printf("LEDを、3回点滅させます。\n");
    for (int i = 0; i < 3; i++) {
        gpio_put(PIN_LED, 1);
        sleep_ms(200);
        gpio_put(PIN_LED, 0);
        sleep_ms(200);
    }
    printf("終わりました。\n");
}

static void test_switch(void)
{
    printf("スイッチ（GP%d）を押してください。押している間、1 と表示します。何かキーを押すと戻ります。\n", PIN_SW);
    while (!wait_or_key(200)) {
        printf("SW = %d\n", (gpio_get(PIN_SW) == 0) ? 1 : 0);
    }
}

static void test_time(void)
{
    const uint32_t ms = to_ms_since_boot(get_absolute_time());
    printf("起動してから %lu ms（%.1f 秒）\n", (unsigned long)ms, (double)ms / 1000.0);
}

static void print_menu(void)
{
    printf("\n=== 動作確認 ===\n");
    printf(" 1 : LED\n");
    printf(" 2 : スイッチ\n");
    printf(" 3 : 起動してからの時間\n");
    printf(" ? : このメニュー\n");
}

int main(void)
{
    stdio_init_all();

    gpio_init(PIN_LED);
    gpio_set_dir(PIN_LED, GPIO_OUT);
    gpio_init(PIN_SW);
    gpio_set_dir(PIN_SW, GPIO_IN);
    gpio_pull_up(PIN_SW);

    bool was_connected = false;
    for (;;) {
        /* PCのシリアルの画面が（新しく）つながったら、メニューを出します。 */
        const bool connected = stdio_usb_connected();
        if (connected && !was_connected) {
            sleep_ms(300);
            print_menu();
        }
        was_connected = connected;

        const int c = key_now();
        if (c < 0) {
            continue; /* キーが来ていない */
        }
        switch (c) {
        case '1': test_led();    break;
        case '2': test_switch(); break;
        case '3': test_time();   break;
        case '\r':
        case '\n':
            continue; /* 改行は、何もしない */
        default:
            break; /* そのほかのキーは、メニューを出し直すだけ */
        }
        print_menu();
    }
}
