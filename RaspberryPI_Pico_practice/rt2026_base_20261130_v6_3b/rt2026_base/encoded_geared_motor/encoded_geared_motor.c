#include <math.h>
#include "encoded_geared_motor.h"
#include "quadrature_encoder.pio.h"

//使い方
//motor_system_controlに引数&motorを入れた物
//motor_system_control(&motor)をコールバック内で呼び出せば
//値の読み取り、演算、出力まで行います
//他の演算制御を加えたい場合はmotor_control内の
//stiction_compensation_calcより前に追記
//
// 【追加】基礎プログラム（control.c）での使い方：motor_system_control() は使わずに、motor_control() を
// 左右に1回ずつ呼び、走行中だけ motor_set() を呼んでいます（待ちの間に、モーターへ duty を出さないため）。

/**
 * 1層                          motor
 * 2層         motorleft                    motorright
 * 3層 encode,control,p_con,side    encode,control,p_con,side
 * 4層　     それぞれの変数                  それぞれの変数
 */
Motor_System motor = {
    .motor_left = {
        .control = {
            .Vbattery = BATTERY_VOLTAGE,
        },
        .p_con = {
            .k_back_EMF = K_BACK_EMF_L,
            .k_yaw = K_YAW,
            .k_speed_error = K_SPEED_ERROR,
            .k_motor_forward = MOTOR_L_FORWARD_CONST,
            .k_motor_back = MOTOR_L_BACK_CONST,
        },
        .side = MOTOR_LEFT,
        .constant = {
            .PIN_AB = ENCODE_INPUT_PIN_L,
            .pio = pio0,
            .sm = 0,
        }
    },
    .motor_right = {
        .control = {
            .Vbattery = BATTERY_VOLTAGE,
        },
        .p_con = {
            .k_back_EMF = K_BACK_EMF_R,
            .k_yaw = K_YAW,
            .k_speed_error = K_SPEED_ERROR,
            .k_motor_forward = MOTOR_R_FORWARD_CONST,
            .k_motor_back = MOTOR_R_BACK_CONST,
        },
        .side = MOTOR_RIGHT,
        .constant = {
            .PIN_AB = ENCODE_INPUT_PIN_R,
            .pio = pio1,
            .sm = 0,
        }
    },
};

/**
 * 初期化処理
 */
void motor_driver_init(void){
    //pio初期設定
    pio_add_program(motor.motor_left.constant.pio, &quadrature_encoder_program);
    pio_add_program(motor.motor_right.constant.pio, &quadrature_encoder_program);
    quadrature_encoder_program_init(motor.motor_left.constant.pio
        , motor.motor_left.constant.sm, motor.motor_left.constant.PIN_AB, 0);
    quadrature_encoder_program_init(motor.motor_right.constant.pio
        , motor.motor_right.constant.sm, motor.motor_right.constant.PIN_AB, 0);
    // GPIOをPWM機能に設定
    gpio_set_function(MOTOR_IN_L1, GPIO_FUNC_PWM);
    gpio_set_function(MOTOR_IN_L2, GPIO_FUNC_PWM);
    gpio_set_function(MOTOR_IN_R1, GPIO_FUNC_PWM);
    gpio_set_function(MOTOR_IN_R2, GPIO_FUNC_PWM);

    // 【変更H】ここにあった slice_num_L と slice_num_R（どこにも使っていない変数）の2行は、消しました。
    //          ビルドのたびに「使っていない変数」の警告が出て、ほかの警告に気づきにくくなるためです。
    // PWM設定
    pwm_config config = pwm_get_default_config();
    // カウンター上限値
    uint16_t top = DIVIDE_TOP;
    // システムクロック取得
    uint32_t clk = clock_get_hz(clk_sys);
    // 分周比計算
    float divider = (float)clk / (200000 * (top + 1));
    // PWM周波数設定
    pwm_config_set_clkdiv(&config, divider);
    pwm_config_set_wrap(&config, top);
    // 全ピンのスライスを初期化・有効化（安全策）
    uint slices[] = {
        pwm_gpio_to_slice_num(MOTOR_IN_L1),
        pwm_gpio_to_slice_num(MOTOR_IN_L2),
        pwm_gpio_to_slice_num(MOTOR_IN_R1),
        pwm_gpio_to_slice_num(MOTOR_IN_R2),
    };

    for (int i = 0; i < 4; i++) {
        pwm_init(slices[i], &config, true); // 第3引数をtrueにすれば自動開始
    }
}
/**
 * エンコーダーの値を構造体motorに格納
 */
void motor_data_input(Motor_Unit *value){
    /**
     * 1行目：エンコーダの値を取得
     * 2行目：前回の値との差分を取得
     * 3行目：現在の値を次回に持ち越すため保留
     */
    // 【変更A】board.h の ENC_L_SIGN / ENC_R_SIGN（+1 か -1）を掛けて、前進のときに数が増える向きにそろえる
    value->encode.encode_value = ((value->side == MOTOR_LEFT) ? ENC_L_SIGN : ENC_R_SIGN)
        * quadrature_encoder_get_count(value->constant.pio, value->constant.sm);
    value->encode.latest_value = value->encode.encode_value - value->encode.last_value;
    value->encode.last_value = value->encode.encode_value;

    // 10ms移動合計（リングバッファ）の更新
    value->encode.sum -= value->encode.last_10_values[value->encode.cnt_data];
    value->encode.last_10_values[value->encode.cnt_data] = value->encode.latest_value;
    value->encode.sum += value->encode.latest_value;

    // インデックス更新 (0 ~ 9)
    value->encode.cnt_data = (value->encode.cnt_data + 1) % 10;
}
/**
 * 停止状態
 */
void motor_stop(void){
    pwm_set_gpio_level(MOTOR_IN_L1, DIVIDE_TOP);
    pwm_set_gpio_level(MOTOR_IN_L2, DIVIDE_TOP);
    pwm_set_gpio_level(MOTOR_IN_R1, DIVIDE_TOP);
    pwm_set_gpio_level(MOTOR_IN_R2, DIVIDE_TOP);
}

/**
 * 【追加C】IN1：L、IN2：L にして、モーターを惰性（フリー）にする
 * motor_stop() はブレーキ（IN1：H、IN2：H）で、車輪を手で回しにくい
 */
void motor_free(void){
    pwm_set_gpio_level(MOTOR_IN_L1, 0);
    pwm_set_gpio_level(MOTOR_IN_L2, 0);
    pwm_set_gpio_level(MOTOR_IN_R1, 0);
    pwm_set_gpio_level(MOTOR_IN_R2, 0);
}

/**
 * 値を-100～100にカットオフして
 * 1-デューティー比：反転デューティーを生成、なぜか？
 * デューティー0のときにIN1：H、IN2：Hのブレーキとなるよう設定するため
 * 詳しくはTB67H450のデータシート
 */
void motor_single(uint pin_plus, uint pin_minus, float speed)
{
    if (speed > 100.f){
        speed = 100.f;
    }
    if (speed < -100.f){
        speed = -100.f;
    }

    uint16_t pwm = (uint16_t)(fabsf(speed) / 100.f * DIVIDE_TOP);

    pwm_set_gpio_level(pin_plus,  (speed > 1.f) ? (DIVIDE_TOP - pwm) : DIVIDE_TOP);
    pwm_set_gpio_level(pin_minus, (speed < -1.f) ? (DIVIDE_TOP - pwm) : DIVIDE_TOP);
}

/**
 * 左右それぞれにdutyを渡す関数
 */
void motor_set(float left, float right)
{
    // 【変更B】担当の方のファイルは motor_single(MOTOR_IN_L1, MOTOR_IN_L2, left) と motor_single(MOTOR_IN_R1, MOTOR_IN_R2, right)。
    // 1つ目の引数のピンに PWM が出て、2つ目のピンが H になるので、duty が正のとき IN1=H、IN2=PWM
    // （仕様書 3.6 の表）になるように、IN2 を1つ目にした。
    // board.h の MOTOR_L_SIGN / MOTOR_R_SIGN（+1 か -1）を掛けて、duty が正のときに前進する向きにそろえる。
    motor_single(MOTOR_IN_L2, MOTOR_IN_L1, left * MOTOR_L_SIGN);
    motor_single(MOTOR_IN_R2, MOTOR_IN_R1, right * MOTOR_R_SIGN);
}

/**
 * 静摩擦補償演算
 * 補償値未満なら補償値出力
 * 補償値以上ならオフセット後の値から比例で上昇
 */
void stiction_compensation_calc(Motor_Unit *value){
    // 微小Dutyは停止扱い
     if (fabsf(value->control.duty) < 1.f) {
        value->control.duty = 0.0f;
        return;
    }

    float sign = (value->control.duty > 0.0f) ? 1.0f : -1.0f;

    float output = fabsf(value->control.duty);

    // 静摩擦補償
    if (sign > 0.0f){
        if (output < value->p_con.k_motor_forward) {
            value->control.duty = value->p_con.k_motor_forward;
        }
        else{
            value->control.duty = sign * (((100 - value->p_con.k_motor_forward) / 100) * output + value->p_con.k_motor_forward);
        }
    }
    else if (sign < 0.0f){
        if (output < value->p_con.k_motor_back) {
            value->control.duty = value->p_con.k_motor_back;
        }
        else{
            value->control.duty = sign * (((100 - value->p_con.k_motor_back) / 100) * output + value->p_con.k_motor_back);
        }
    }
}

/**
 * RPpicoライントレーサードキュメント.pdf参照のこと
 */
void p_control(Motor_Unit *value){
    // 左右の方向係数
    float direction;
    direction = (value->side == MOTOR_LEFT) ? -1.0f : 1.0f;

    value->p_con.target_rad_s = value->control.target_deg_s * PI / 180;
    value->p_con.gyro_rad_s = value->control.gyro_deg_s * PI / 180;

    value->p_con.yaw_ctrl = value->p_con.k_yaw * (value->p_con.target_rad_s - value->p_con.gyro_rad_s);

    value->p_con.angular_velocity = (value->control.target_v + (direction * (value->p_con.target_rad_s * TREAD / 2))) / WHEEL_RADIUS;
    value->p_con.back_emf = value->p_con.k_back_EMF * GEAR_RATIO * value->p_con.angular_velocity;

#if SPEED_ERROR_PER_WHEEL
    // 【追加E】仕様書 4.1.5 の式：（その車輪の目標速度）－（その車輪の今の速度）
    value->p_con.speed_error = (value->control.target_v + (direction * (value->p_con.target_rad_s * TREAD / 2)))
        - value->control.cur_v;
#else
    value->p_con.speed_error = value->control.target_v - value->control.cur_v;
#endif

    value->control.duty = (value->p_con.back_emf 
        + (value->p_con.k_speed_error * value->p_con.speed_error) + (direction * value->p_con.yaw_ctrl)) 
        / value->control.Vbattery * 100;
}

/**
 * 読み取った値からデューティーを計算しセットする
 */
void motor_control(Motor_Unit *value){
    //エンコーダーから読み取った値を構造体に投げる
    motor_data_input(value);

    // 速度計算 [m/s] (10ms間の合計カウントを1秒あたりに換算)
    value->control.cur_v = ((float)value->encode.sum / (float)PULSE_COUNT_1M) * 100.0f;
    
    //P制御演算
    p_control(value);

    //静摩擦補償演算
    stiction_compensation_calc(value);
}
/**
 * 基本はこれをコールバックさせる
 * 
 * 左右のモーターにエンコーダーの値取り込み、実速度の演算と代入
 * P制御演算、静摩擦保障補正を行い
 * 演算の総結果をduty渡し用の関数に放り込む
 */
void motor_system_control(Motor_System *value) {
    // モーターそれぞれに値の取得と演算を実行
    motor_control(&value->motor_left);
    motor_control(&value->motor_right);
    //演算結果を出力
    motor_set(value->motor_left.control.duty, value->motor_right.control.duty);
}
