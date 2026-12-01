// ============================================================================
// 【基礎プログラムに組み込むときに変えた所】（モーターとエンコーダの担当の方のファイルです）
//   2026-11-27 に、担当の方から、新しいファイル（コメントの追加、BATTERY_VOLTAGE 7.2f、K_BACK_EMF_R 0.00382f、
//   K_SPEED_ERROR 5.f、静摩擦補償の候補の値のコメントの削除）をもらいました。そのファイルを元にして、
//   下の A、B、C、E、G を、入れ直してあります。
//   変更A（.c の motor_data_input）：エンコーダの数に、board.h の ENC_L_SIGN / ENC_R_SIGN を掛ける。
//          前進したときに数が減る側があっても、board.h の値を変えるだけで直せるようにするため。
//   変更B（.c の motor_set）：duty に board.h の MOTOR_L_SIGN / MOTOR_R_SIGN を掛ける。
//          あわせて、IN1 と IN2 の役割を、仕様書 3.6 の表（duty が正のとき IN1=H、IN2=PWM）に合わせた。
//          担当の方のファイルは、duty が正のとき IN1=PWM、IN2=H で、表の「duty が負」の行と同じ出し方です。
//   追加C（.c の motor_free）：IN1 と IN2 を両方Lにする関数を足した。
//          ブレーキのままだと、車輪を手で回しにくく、エンコーダの確認がしづらいため。
//   追加E（このファイルの SPEED_ERROR_PER_WHEEL と、.c の p_control）：速度の誤差の計算を、
//          担当の方のファイルの計算と、仕様書 4.1.5 の式とで、切り替えられるようにした。既定は 1（仕様書 4.1.5 の式）です（第6.3版から）。
//   追加G（このファイルの ENCODE_INPUT_PIN_L / R）：教育用の実験基板で試すとき（board.h の BOARD_EDU が 1）
//          だけ、別のピンにする。機体の基板のときの番号（6 と 8）は、担当の方のファイルのままです。
//   変更H（.c の motor_driver_init）：使っていない変数 slice_num_L と slice_num_R の2行を消した。ビルドの警告を無くすため（第6.3版）。
//   （前の版にあった 変更D と 変更F は、担当の方のファイルと同じ値なので、変更ではありません。K_SPEED_ERROR は 5.f です。）
//   2026-11-30 に、担当の方から、「このファイルのこれからの改修は、基礎プログラムの担当に任せる」と言ってもらいました。
// ピンの番号は、新しい基板のピン表と同じだったので、変えていません。
// ============================================================================
#ifndef ENCODED_GEARED_MOTOR_DATA_H
#define ENCODED_GEARED_MOTOR_DATA_H

#include "board.h" // ENC_L_SIGN、ENC_R_SIGN、MOTOR_L_SIGN、MOTOR_R_SIGN

//2本連番エンコーダ読み取りピンの最初
#if !BOARD_EDU
#define ENCODE_INPUT_PIN_L 6
#define ENCODE_INPUT_PIN_R 8
#else
// 【追加G】教育用の実験基板で試すとき。GP6・GP7 はフラッシュメモリ（SPI のヘッダ）が使うので、別のピンにする。
//   左：GP16・GP17 ＝ 実験基板のロータリーエンコーダ（つまみ）。つまみを回すと、左の数が変わる
//   右：つなぐピンが残っていないので、タクトスイッチの GP13・GP14 にしておく（数は動かない。
//       スイッチを押している間だけ、1つ動く）
#define ENCODE_INPUT_PIN_L 16
#define ENCODE_INPUT_PIN_R 13
#endif
//モータードライバー出力ピン
#define MOTOR_IN_L1 18
#define MOTOR_IN_L2 19
#define MOTOR_IN_R1 20
#define MOTOR_IN_R2 21

//PWMでのカウント上限値
#define DIVIDE_TOP 624
//円周率
#define PI 3.1416f

//電源電圧
#define BATTERY_VOLTAGE 7.2f
//車輪が1ｍ転がった時のパルス数
#define PULSE_COUNT_1M 3342.f
//静摩擦補償定数
#define MOTOR_L_FORWARD_CONST 0.f
#define MOTOR_L_BACK_CONST 0.f
#define MOTOR_R_FORWARD_CONST 0.f
#define MOTOR_R_BACK_CONST 0.f
//逆起電力定数(0.00382が定常値)
#define K_BACK_EMF_L 0.00382f
#define K_BACK_EMF_R 0.00382f
//ギア比
#define GEAR_RATIO 30.f
//車輪半径(m)
#define WHEEL_RADIUS 0.04f
//車輪間幅(m)
#define TREAD 0.117f
//目標速度と現在の車輪速度間での速度差に対する定数
// 【実機の結果（2026-11-30、機体の基板、SPEED_ERROR_PER_WHEEL が 1 のとき）】
//   5.f ：0.5 m/s で、3回中3回、一周できた。車輪の速さの平均は、左 482、右 425 mm/s（目標 500）。
//   0.5f：0.3 m/s で、3回中3回、一周できた。0.5 m/s では、3回中1回。車輪の速さの平均は、左 415、右 370 mm/s（目標 500）。
//   値を大きくすると、車輪の速さを、その車輪の目標の速さに、強く引き戻します。大きすぎると、速さが波打つことがあります。
#define K_SPEED_ERROR 5.f
// 【追加E】速度差の計算のしかた。
//   1：仕様書 4.1.5 の式。（その車輪の目標速度）－（その車輪の今の速度）。既定は、こちらです（第6.3版から）。
//      その車輪の目標速度は、車体の目標速度 ± 旋回の分（角速度 × TREAD ÷ 2）です。
//      2026-11-30 に、先生が、担当の方のファイルを、これと同じ計算に直しています。
//   0：担当の方の元のファイルの計算。（車体の目標速度）－（その車輪の今の速度）。
//      カーブで付けたい左右の速さの差を、補正が打ち消す向きに働きます。
//      実機（2026-11-30）では、0 と 0.3f の組で、0.3 m/s でも 0.5 m/s でも、急なカーブを曲がり切れませんでした。
#define SPEED_ERROR_PER_WHEEL 1
/**ターゲット角速度とジャイロの角速度との差に対する乗数
 * ヨーって何？って人はヨー、ロール、ピッチでggrks
 */
// 【基礎プログラムのメモ】params.h の USE_GYRO が 1 のときに、この値が働きます（第6.3版から、USE_GYRO の既定は 1）。
//   0.02f のときの補正は小さめです。目標の角速度と、ジャイロで測った角速度の差が 100 deg/s あっても、
//   足し引きする電圧は 約0.035V（duty で約0.5％分）です。
//   大きくすると、ジャイロで測った曲がり方を、目標に強く近づけます。上げるときは、0.1f、0.2f と、少しずつ試してください。
#define K_YAW 0.02f

#include <stdint.h>
#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "hardware/pwm.h"

typedef struct {
    //PIO？
    const PIO pio;
    //ステートマシン？？
    const uint sm;
    //2連の内の早い番号
    const uint PIN_AB;
} Constant_Param;

typedef struct {
    //PIOで読み込んだ値：積算
    int32_t encode_value;
    //前回の値と今回の値の差分
    int32_t latest_value;
    //差分の過去十回履歴
    int32_t last_10_values[10];
    //前回の値（差分ではない）
    int32_t last_value;
    //last_10_values[10]の何番目に今回の値を格納しているか
    uint32_t cnt_data;
    //last_10_values[10]の合計
    int32_t sum;
} Motor_Encode_DATA;

typedef struct{
    //目標速度
    float target_v;
    //加速度
    float accel;
    //バッテリー電圧
    float Vbattery;
    //ジャイロから読んだ角速度deg/sec
    float gyro_deg_s;
    //目標角速度deg/sec
    float target_deg_s;
    //エンコーダーの値から計算した現在速度m/sec
    float cur_v;
    //モーターに設定するPWMのデューティー比
    float duty;
} Motor_Control_Param;

typedef struct{
    //gyro_deg_sをラヂアン/secに変換した値
    float gyro_rad_s;
    //target_deg_sをラヂアン/secに変換した値
    float target_rad_s;
    //目標角速度とジャイロの角速度差
    float yaw_ctrl;
    //車輪毎の角速度
    float angular_velocity;
    //逆起電力
    float back_emf;
    //目標速度と実速度差
    float speed_error;
    //逆起電力定数
    float k_back_EMF;
    //ヨーコントロールへのゲイン
    float k_yaw;
    //速度差へのゲイン
    float k_speed_error;
    //モーターごとの摩擦保障値定数
    float k_motor_forward;
    float k_motor_back;
} P_Control_Param;

typedef enum {
    //左右の識別変数
    MOTOR_LEFT,
    MOTOR_RIGHT
} Motor_Side;

typedef struct {
    //エンコード用変数の構造体
    Motor_Encode_DATA encode;
    //目標速度やジャイロからのデータ
    Motor_Control_Param control;
    //P制御の為の変数
    P_Control_Param p_con;
    //左右の識別変数
    Motor_Side side;
    //PIOに必要な値
    Constant_Param constant;
} Motor_Unit;

typedef struct {
    //左右のモータ
    Motor_Unit motor_left;
    Motor_Unit motor_right;
} Motor_System;

void motor_driver_init(void);
void motor_data_input(Motor_Unit *value);
void motor_set(float left, float right);
void motor_stop(void);
void motor_free(void); // 【追加C】
void motor_control(Motor_Unit *value);
void p_control(Motor_Unit *value);
void stiction_compensation_calc(Motor_Unit *value);
void motor_system_control(Motor_System *value);

extern Motor_System motor;

#endif