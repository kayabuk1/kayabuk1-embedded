/**
 * @file  selftest.c
 * @brief 基板の動作確認メニューです。新しい基板を組んだら、走らせる前に、番号の順に確かめます。
 *
 * センサーの値は、1msの割り込み（control.c）が読み続けています。
 * このメニューは、その値の写し（control_get_snapshot）を表示するだけです。
 * モーターだけは、このメニューが直接動かします（割り込みは、待ちの状態ではモーターに触りません）。
 */
#include "selftest.h"

#include <stdio.h>

#include "adc_mcp3208or3008/adc_mcp3208or3008.h"
#include "at25sf.h"
#include "buzzer/buzzer.h"
#include "control.h"
#include "encoded_geared_motor/encoded_geared_motor.h"
#include "flash_log.h"
#include "gyro/gyro.h"
#include "line_sensor.h"
#include "params.h"
#include "pico/stdlib.h"
#include "sw/sw.h"

#define WATCH_INTERVAL_MS 200  /* 値を表示し直す間隔 [ms]            */
#define JOG_DUTY          20.0f /* モーターの確認で出す duty [%]      */
#define JOG_MS            500   /* モーターの確認で回す時間 [ms]      */
#define LOGTEST_RECORDS   1000u /* フラッシュの確認で書く、ダミーの記録の件数 */

/** キーが押されていれば、その文字を返します。押されていなければ -1 を返します。 */
static int key_now(void)
{
    const int c = getchar_timeout_us(0);
    return (c == PICO_ERROR_TIMEOUT) ? -1 : c;
}

/** ms だけ待ちます。その間にキーが押されたら true を返して、すぐ戻ります。flash_task も回します。 */
static bool wait_or_key(uint32_t ms)
{
    const absolute_time_t until = make_timeout_time_ms(ms);
    while (!time_reached(until)) {
        flash_task();
        if (key_now() >= 0) {
            return true;
        }
    }
    return false;
}

/** 何かキーが押されるまで待って、その文字を返します。 */
static int wait_key(void)
{
    int c;
    do {
        flash_task();
        /* メニューの中では、スイッチでの操作（走行、キャリブレーション、全消去）を受け付けません。
         * 押されたら、そのことを知らせます。
         */
        if (sw_take_event(0) != SW_EV_NONE || sw_take_event(1) != SW_EV_NONE) {
            printf("（動作確認メニューの中では、スイッチでの操作は働きません。q で戻ってから、押してください。）\n");
        }
        c = key_now();
    } while (c < 0);
    return c;
}

static void test_switch_led(void)
{
    printf("スイッチ0（GP%d）とスイッチ1（GP%d）を押してください。押している間、1 と表示されます。\n", PIN_SW0, PIN_SW1);
    printf("LED0（GP%d）と、Picoの基板の上のLEDは、0.5秒ごとに点滅しているはずです。何かキーを押すと戻ります。\n", PIN_LED0);
    printf("  Picoの基板の上のLEDだけが点滅する → LED0 の配線か、PIN_LED0（board.h）を確かめる\n");
    printf("  LED0 の明るい時間と暗い時間が、Picoの基板の上のLEDと逆 → board.h の LED0_ON_LEVEL を逆にする\n");
    printf("  押しても 0 のまま、または、離した後も 1 のまま → board.h の SW_PRESSED_LEVEL を逆にする\n");
    while (!wait_or_key(WATCH_INTERVAL_MS)) {
        printf("SW0 = %d  SW1 = %d\n", sw_is_pressed(0) ? 1 : 0, sw_is_pressed(1) ? 1 : 0);
    }
    /* 確かめるために押した分の「短押し」「長押し」を捨てます（戻った後に、走行や消去が始まらないように）。 */
    (void)sw_take_event(0);
    (void)sw_take_event(1);
}

static void test_buzzer(void)
{
    printf("ブザー（GP%d）を、ド・ミ・ソの順に鳴らします。\n", PIN_BUZZER);
    const scaleSelect notes[3] = {DO_6, MI_6, SO_6};
    for (int i = 0; i < 3; i++) {
        setBeepPattern(BUZZER_PIN, 0xF000u, notes[i]); /* 0.2秒 */
        sleep_ms(400);
    }
}

static void test_line_sensor(void)
{
#if PIN_VBAT >= 0
    {
        control_snapshot_t p;
        control_get_snapshot(&p);
        if (p.vbat_v <= VBAT_PRESENT_V) {
            printf("【注意】センサーの電源が入っていません（電源電圧 %.2f V）。下の値は、雑音です。\n", (double)p.vbat_v);
        }
    }
#endif
    printf("ラインセンサー。機体をラインの上で左右に動かしてください。何かキーを押すと戻ります。\n");
    printf("  raw  = A/D変換の値（白いほど小さい）、norm = 正規化した値（黒0〜白100）\n");
    printf("  並びは sensor[0]（右端）〜[5]（左端）、[6]（ゴール側マーカー）、[7]（コーナー側マーカー）\n");
    printf("  全部の raw が同じ値のまま動かなければ、LEDのスイッチ（GP%d）の向き（board.h の LINE_LED_ON_LEVEL）を疑います。\n",
           PIN_LINE_LED);
    printf("  並びが違うときは board.h の SENSOR_ADC_CH を、ずれの正負が逆のときは LINE_DISP_SIGN を直します。\n");
    printf("  raw は 0〜%u の値です（ICが MCP3208 でも、今の設定のままで、上の10ビットを読みます）。\n",
           (unsigned)(MCP3208or3008_RESOLUTION - 1u));
    control_snapshot_t s;
    while (!wait_or_key(WATCH_INTERVAL_MS)) {
        control_get_snapshot(&s);
        printf("raw");
        for (int i = 0; i < SENSOR_NUM; i++) {
            printf(" %4u", (unsigned)s.raw[i]);
        }
        printf(" | norm");
        for (int i = 0; i < SENSOR_NUM; i++) {
            printf(" %3u", (unsigned)s.norm[i]);
        }
        printf(" | 白黒 ");
        for (int i = SENSOR_NUM - 1; i >= 0; i--) {
            printf("%d", (s.bits >> i) & 1);
        }
        printf(" | ずれ %+6.1f\n", (double)s.displacement);
    }
    printf("覚えている白と黒の値（キャリブレーションの結果。まだなら、仕様書の値）\n");
    for (int i = 0; i < SENSOR_NUM; i++) {
        printf("  sensor[%d] 白 = %u、黒 = %u\n", i, (unsigned)line_cal_min(i), (unsigned)line_cal_max(i));
    }
}

static void test_battery(void)
{
#if PIN_VBAT < 0
    printf("この基板の設定（教育用の実験基板）では、電源電圧を測っていません。定格の %.1f V と見なしています。\n",
           (double)VBAT_NOMINAL_V);
    return;
#else
    printf("電源電圧（GP%d）。電池をつないでいれば、7〜8.4V くらいのはずです。何かキーを押すと戻ります。\n", PIN_VBAT);
#endif
    control_snapshot_t s;
    while (!wait_or_key(WATCH_INTERVAL_MS * 5)) {
        control_get_snapshot(&s);
        printf("電源電圧 = %.2f V\n", (double)s.vbat_v);
    }
}

static void test_encoder(void)
{
#if BOARD_EDU
    printf("【教育用の実験基板の設定】左エンコーダは、実験基板のロータリーエンコーダ（つまみ、GP%d・GP%d）です。\n",
           ENCODE_INPUT_PIN_L, ENCODE_INPUT_PIN_L + 1);
    printf("つまみを回すと、左の数が変わります。右エンコーダは、つないでいません。\n");
#endif
    printf("エンコーダ。車輪を手で、前進の向きに回してください。数が増えれば正しい向きです。\n");
    printf("数が減るときは、board.h の ENC_L_SIGN（左）か ENC_R_SIGN（右）の符号を逆にします。\n");
    /* タイヤ1回転で進む距離（2 × 3.1416 × 半径）に、1mあたりの数を掛けます。0.5 を足すのは、四捨五入のためです。 */
    printf("タイヤ1回転で、数は %d 増えるはずです。何かキーを押すと戻ります。\n",
           (int)(PULSE_COUNT_1M * 2.0f * PI * WHEEL_RADIUS + 0.5f));
    control_snapshot_t s;
    while (!wait_or_key(WATCH_INTERVAL_MS)) {
        control_get_snapshot(&s);
        printf("左 %8ld（%+.2f m/s）  右 %8ld（%+.2f m/s）\n", (long)s.enc_l, (double)s.speed_l, (long)s.enc_r,
               (double)s.speed_r);
    }
}

/**
 * モーターの電源（電池の側）が入っていれば true を返します。入っていなければ、画面で知らせて、false を返します。
 * 電源電圧を測らない基板（教育用の実験基板）では、いつも true を返します。
 * 2026-11-30 の実機テストで、b（両方のモーター）の確認をしたときに、エンコーダの数が左右とも 0 のままになった事が、1回ありました。
 * 原因は、モーターの電源が入っていなかった事だと考えています（そのときの電源電圧は、記録に残っていないので、推測です）。
 * 同じ事が起きたときに、画面を見て原因が分かるように、この確かめを足しました。
 */
static bool motor_power_ok(void)
{
#if PIN_VBAT >= 0
    control_snapshot_t p;
    control_get_snapshot(&p);
    if (p.vbat_v <= VBAT_PRESENT_V) {
        printf("【注意】モーターの電源が入っていません（電源電圧 %.2f V）。この確認は、やめます。\n", (double)p.vbat_v);
        printf(" → 機体の電源スイッチと、電池（安定化電源なら、出力のスイッチ）を確かめてから、もう一度押してください。\n");
        return false;
    }
#endif
    return true;
}

static void test_motor(bool left)
{
    const char *name = left ? "左" : "右";
    if (!motor_power_ok()) {
        return;
    }
    printf("%sのモーターを、duty +%d%% で %d ms 回します。\n", name, (int)JOG_DUTY, JOG_MS);
    printf("【注意】車輪が床や机に触れないように、機体を持ち上げてください。良ければ y を押します。\n");
    const int c = wait_key();
    if (c != 'y' && c != 'Y') {
        printf("やめました。\n");
        return;
    }

    control_snapshot_t before, after;
    control_get_snapshot(&before);
    if (left) {
        motor_set(JOG_DUTY, 0.0f);
    } else {
        motor_set(0.0f, JOG_DUTY);
    }
    sleep_ms(JOG_MS);
    motor_stop();
    sleep_ms(200);
    motor_free();
    control_get_snapshot(&after);

    const long d_l = (long)(after.enc_l - before.enc_l);
    const long d_r = (long)(after.enc_r - before.enc_r);
    printf("エンコーダの数の増え方：左 %+ld、右 %+ld\n", d_l, d_r);
    printf("正しい状態：%sの車輪が前進の向きに回り、%sの数だけが増える。\n", name, name);
    printf("  車輪が後退の向きに回った → board.h の MOTOR_%c_SIGN を逆にする\n", left ? 'L' : 'R');
    printf("  車輪は前進なのに数が減った → board.h の ENC_%c_SIGN を逆にする\n", left ? 'L' : 'R');
    printf("  反対側の数が増えた → エンコーダの左右の配線か、ENCODE_INPUT_PIN_L と ENCODE_INPUT_PIN_R（encoded_geared_motor.h）が逆\n");
    printf("  どちらも増えない → モーターの電源（電池）、配線、エンコーダの配線を確かめる\n");
}

static void test_both_motors(void)
{
    if (!motor_power_ok()) {
        return;
    }
    printf("両方のモーターを、duty +%d%% で 1000 ms 回します（前進の向き）。\n", (int)JOG_DUTY);
    printf("【注意】車輪が床や机に触れないように、機体を持ち上げてください。良ければ y を押します。\n");
    const int c = wait_key();
    if (c != 'y' && c != 'Y') {
        printf("やめました。\n");
        return;
    }
    control_snapshot_t before, mid, after;
    control_get_snapshot(&before);
    motor_set(JOG_DUTY, JOG_DUTY);
    sleep_ms(900);
    control_get_snapshot(&mid); /* 回っている最中の速さ */
    sleep_ms(100);
    motor_stop();
    sleep_ms(200);
    motor_free();
    control_get_snapshot(&after);
    printf("エンコーダの数の増え方：左 %+ld、右 %+ld / 回っている最中の速さ：左 %+.2f m/s、右 %+.2f m/s\n",
           (long)(after.enc_l - before.enc_l), (long)(after.enc_r - before.enc_r), (double)mid.speed_l,
           (double)mid.speed_r);
    printf("正しい状態：両方の車輪が前進の向きに回り、数も速さも、両方とも正で、左右がほぼ同じ。\n");
    printf("ここまで合っていれば、走行を試せます。合わないときは、6 と 7 で片方ずつ確かめます。\n");
}

static void test_gyro(void)
{
    const uint8_t id = gyro_who_am_i();
    printf("ジャイロ（先生のドライバ l3gd20）。起動時に読んだ WHO_AM_I = %02X（L3GD20 は D4、L3GD20H は D7）\n", id);
    if (!gyro_is_present()) {
        printf(" → 返事が違います。配線（CS = GP%d）と、ICの型番を確かめてください。返事が無い間は、ジャイロを読みません。\n", PIN_GYRO_CS);
        return;
    }
    printf("機体を置いて、手を離してください。約1秒かけて、止まっているときの値（オフセット）を測ります。\n");
    control_request_gyro_offset();
    for (int i = 0; i < 30 && control_gyro_offset_busy(); i++) {
        sleep_ms(100);
    }
    control_snapshot_t s;
    control_get_snapshot(&s);
    if (control_gyro_offset_busy()) {
        printf(" → オフセットを測れませんでした（待ちの状態でないと、測りません）。\n");
    } else {
        printf("オフセット = %+.2f deg/s（測っている間の振れ幅 %.2f deg/s。振れ幅が %.1f より大きいときは、測っている間に動いています）\n",
               (double)s.gyro_offset_dps, (double)s.gyro_spread_dps, (double)GYRO_SPREAD_WARN_DPS);
    }
    printf("機体を水平に回してください。左回り（上から見て反時計回り）で正になれば、正しい向きです。\n");
    printf("負になるときは、board.h の GYRO_Z_SIGN を逆にします。止めているときの角速度は、0 に近い値になります。\n");
    printf("角度は、オフセットを測り終わってから回った分です。例：左に90度回して止めると、約 +90 になります。\n");
    printf("何かキーを押すと戻ります。\n");
    while (!wait_or_key(WATCH_INTERVAL_MS)) {
        control_get_snapshot(&s);
        printf("角速度 = %+8.1f deg/s（読んだままの値 %+8.1f） / 角度 = %+8.1f 度\n", (double)s.gyro_dps, (double)s.gyro_raw_dps,
               (double)s.gyro_angle_deg);
    }
    printf("（走行の制御に使うかは、params.h の USE_GYRO で決めます。今は %d です。記録には、どちらの設定でも入ります。）\n", USE_GYRO);
}

static void flash_erase_all(void)
{
    printf("全消去を始めます。長いときは30秒かかります。終わるまで、電源を切らないでください。\n");
    control_set_busy_led(true);
    const absolute_time_t t0 = get_absolute_time();
    const AT25SF_result_t r = log_erase_all();
    control_set_busy_led(false);
    const long ms = (long)(absolute_time_diff_us(t0, get_absolute_time()) / 1000);
    if (r == AT25SF_OK) {
        printf("全消去が終わりました（%ld ms）。走行を5回まで記録できます。\n", ms);
    } else {
        printf("全消去に失敗しました（%ld ms） : %s\n", ms, AT25SF_result_name(r));
    }
}

/** ダミーの記録を、次の走行の場所に書いて、読み戻して比べます。走行の記録を1回分使います。 */
static void flash_write_and_verify(void)
{
    if (!log_start()) {
        printf("記録を始められませんでした。全消去がまだか、5回分を使い切っています。先に e で全消去をしてください。\n");
        return;
    }
    log_stats_t st;
    log_get_stats(&st);
    const int run = (int)st.run;
    printf("走行%d の場所（アドレス 0x%06lX から）に、ダミーの記録を %lu 件書きます（約1秒）。\n", run,
           (unsigned long)st.write_addr, (unsigned long)LOGTEST_RECORDS);

    control_logtest_start(LOGTEST_RECORDS);
    while (control_logtest_busy()) {
        flash_task();
    }
    const bool stopped = log_stop();

    uint32_t bad = 0;
    for (uint32_t i = 0; i < LOGTEST_RECORDS; i++) {
        Sensors_data_t rec;
        if (!log_read_record(run, i, &rec) || rec.vcc_mv != (uint16_t)i || rec.sensor_displacement != -15 ||
            rec.sensor_binary != 0xF0 || rec.target_speed != 1234 || rec.left_speed != -255 || rec.right_speed != 255 ||
            rec.left_motor_duty != 15 || rec.right_motor_duty != -16 || rec.target_angular_velocity != -256 ||
            rec.now_angular_velocity != 255) {
            if (bad < 5) {
                printf("  %lu 件目が合いません\n", (unsigned long)i);
            }
            bad++;
        }
    }
    log_get_stats(&st);
    const uint32_t counted = log_run_records(run);
    printf("最後のページまで書けたか : %s\n", stopped ? "OK" : "NG");
    printf("フラッシュから数え直した件数 : %lu 件（%lu 件が正常）\n", (unsigned long)counted, (unsigned long)LOGTEST_RECORDS);
    printf("合わなかった件数 : %lu 件（0が正常）\n", (unsigned long)bad);
    printf("捨てたページ数 : %lu、書き込みエラーの回数 : %lu、ページを送り直した回数 : %lu（どれも0が正常）\n",
           (unsigned long)st.dropped_pages, (unsigned long)st.write_errors, (unsigned long)st.write_retries);
    printf("1ページをICへ送る時間 : 最大 %lu us\n", (unsigned long)st.max_send_us);
    const bool pass = stopped && bad == 0 && counted == LOGTEST_RECORDS && st.dropped_pages == 0 && st.write_errors == 0;
    printf("結果 : %s\n", pass ? "合格" : "不合格");
    printf("※この確認で、走行%d の場所を使いました。残りは %u 回です。全消去をすると、また5回分使えます。\n", run,
           (unsigned)(LOG_RUN_NUM - st.used_runs));
}

/**
 * フラッシュメモリの全体（4MB）を読んで、FF でないバイトを数えます。何も書き換えません。
 * SPI が 1MHz なので、読むだけで約34秒かかります。1msの割り込みが動いている分、それより長くなります。
 * 消去されたバイトは FF と読めるので、全消去の後は、目印の16バイトを除いて、0個になるはずです。
 * 全消去が本当に全体を消したかを、消去にかかった時間ではなく、中身で確かめるための確認です。
 */
static void flash_blank_check(void)
{
    static uint8_t buf[1024];
    printf("フラッシュメモリの全体（4MB）を読んで、FF でないバイト（＝何か書かれているバイト）を数えます。\n");
    printf("1分ほどかかります（場所ごとに、結果を出します）。何も書き換えません。何かキーを押すと、途中でやめます。\n");

    const absolute_time_t t0 = get_absolute_time();
    uint32_t runs_bad = 0; /* 5つの走行の場所の、FF でないバイトの合計 */
    for (int area = 1; area <= (int)LOG_RUN_NUM + 1; area++) {
        const bool     is_mgmt = (area > (int)LOG_RUN_NUM);
        const uint32_t start = is_mgmt     ? LOG_MGMT_ADDR
                               : (area == 1) ? 0u
                                             : LOG_RUN1_BYTES + (uint32_t)(area - 2) * LOG_RUNN_BYTES;
        const uint32_t size = is_mgmt ? (AT25SF_TOTAL_SIZE - LOG_MGMT_ADDR) : (area == 1) ? LOG_RUN1_BYTES : LOG_RUNN_BYTES;
        const uint32_t skip = is_mgmt ? LOG_RECORD_SIZE : 0u; /* 管理の場所の先頭の16バイトは、目印なので数えない */

        uint32_t bad = 0;
        uint32_t first_bad = 0;
        for (uint32_t off = 0; off < size; off += sizeof(buf)) {
            const AT25SF_result_t r = AT25SF_read(start + off, buf, sizeof(buf));
            if (r != AT25SF_OK) {
                printf("読み出しに失敗しました（アドレス 0x%06lX） : %s\n", (unsigned long)(start + off), AT25SF_result_name(r));
                return;
            }
            for (uint32_t i = 0; i < sizeof(buf); i++) {
                if (off + i >= skip && buf[i] != 0xFFu) {
                    if (bad == 0) {
                        first_bad = start + off + i;
                    }
                    bad++;
                }
            }
            if (key_now() >= 0) {
                printf("やめました（アドレス 0x%06lX まで読みました）。\n", (unsigned long)(start + off + sizeof(buf) - 1u));
                return;
            }
        }
        if (is_mgmt) {
            printf("  管理の場所（0x%06lX〜0x%06lX） : 目印の16バイトのほかに、FF でないバイト %lu 個", (unsigned long)start,
                   (unsigned long)(start + size - 1u), (unsigned long)bad);
        } else {
            printf("  走行%d の場所（0x%06lX〜0x%06lX） : FF でないバイト %lu 個", area, (unsigned long)start,
                   (unsigned long)(start + size - 1u), (unsigned long)bad);
            runs_bad += bad;
        }
        if (bad != 0) {
            printf("（最初は 0x%06lX）", (unsigned long)first_bad);
        }
        printf("\n");
    }
    printf("読むのにかかった時間 : %ld 秒\n", (long)(absolute_time_diff_us(t0, get_absolute_time()) / 1000000));
    if (runs_bad == 0) {
        printf("結果 : 5つの走行の場所は、全部消えています（どのバイトも FF）。\n");
    } else {
        printf("結果 : 走行の場所に、FF でないバイトが合計 %lu 個あります。記録が入っていれば、これが普通です。\n",
               (unsigned long)runs_bad);
        printf("       全消去のすぐ後なのに 0 個でないときは、消し残りです。\n");
    }
}

static void test_flash(void)
{
    uint8_t id[3];
    AT25SF_read_id(id);
    printf("フラッシュメモリ。JEDEC ID = %02X %02X %02X（AT25SF321B なら 1F 87 01）、SR1 = %02X、SPI = %lu Hz\n", id[0],
           id[1], id[2], AT25SF_read_status1(), (unsigned long)AT25SF_get_baudrate());
    if (AT25SF_check_id() != AT25SF_OK) {
        printf(" → IDが違います。配線（SCK=GP%d、MOSI=GP%d、MISO=GP%d、CS=GP%d）と電源を確かめてください。\n", AT25SF_PIN_SCK,
               AT25SF_PIN_SI, AT25SF_PIN_SO, AT25SF_PIN_CS);
        printf("    ピンの番号は、board.h の BOARD_EDU（今は %d）で決まります。\n", BOARD_EDU);
        return;
    }
    log_stats_t st;
    log_get_stats(&st);
    if (st.formatted) {
        printf("全消去 : 済み / 記録が入っている走行の数 : %lu / 次に記録する走行 : %d（0 は「5回分を使い切った」）\n",
               (unsigned long)st.used_runs, log_next_run());
    } else {
        printf("全消去 : まだ（このままでは記録できません）\n");
    }
    printf(" e : 全消去をする（長いときは30秒。5回分の記録が全部消えます）\n");
    printf(" y : ダミーの記録を書いて、読み戻して比べる（走行の記録を1回分使います）\n");
    printf(" c : 全体（4MB）を読んで、消えているかを調べる（1分ほど。何も書き換えません）\n");
    printf(" そのほかのキー : 戻る\n");
    const int c = wait_key();
    if (c == 'e' || c == 'E') {
        flash_erase_all();
    } else if (c == 'y' || c == 'Y') {
        flash_write_and_verify();
    } else if (c == 'c' || c == 'C') {
        flash_blank_check();
    } else {
        printf("戻ります。\n");
    }
}

static void print_menu(void)
{
    printf("\n=== 基板の動作確認（上から順に確かめます） ===\n");
    printf(" 1 : スイッチとLED\n");
    printf(" 2 : ブザー\n");
    printf(" 3 : ラインセンサーとマーカーセンサー\n");
    printf(" 4 : 電源電圧\n");
    printf(" 5 : エンコーダ（車輪を手で回す）\n");
    printf(" 6 : 左モーター（機体を持ち上げてから）\n");
    printf(" 7 : 右モーター（機体を持ち上げてから）\n");
    printf(" b : 両方のモーターを前進の向きに（機体を持ち上げてから）\n");
    printf(" 8 : ジャイロ\n");
    printf(" 9 : フラッシュメモリ\n");
    printf(" q : 戻る\n");
    printf(" ※ スイッチでの操作（走行、キャリブレーション、全消去）は、q で戻ってから行います。\n");
}

void selftest_menu(void)
{
    print_menu();
    for (;;) {
        flash_task();
        const int c = key_now();
        if (c < 0) {
            continue;
        }
        switch (c) {
        case '1': test_switch_led();  break;
        case '2': test_buzzer();      break;
        case '3': test_line_sensor(); break;
        case '4': test_battery();     break;
        case '5': test_encoder();     break;
        case '6': test_motor(true);   break;
        case '7': test_motor(false);  break;
        case 'b': test_both_motors(); break;
        case '8': test_gyro();        break;
        case '9': test_flash();       break;
        case 'q':
        case 'Q':
            motor_free();
            /* 確認の間に押したスイッチの「短押し」「長押し」を捨てます。
             * 捨てないと、メニューを出た直後に、走行や消去が始まってしまいます。
             */
            (void)sw_take_event(0);
            (void)sw_take_event(1);
            printf("動作確認を終わります。\n");
            return;
        case '\r':
        case '\n':
            continue;
        default:
            break;
        }
        print_menu();
    }
}
