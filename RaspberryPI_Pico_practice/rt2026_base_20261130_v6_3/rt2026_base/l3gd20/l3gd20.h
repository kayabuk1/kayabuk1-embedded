#ifndef L3GD20_H
#define L3GD20_H

#include <stdint.h>
#include <stdbool.h>
#include "pico/stdlib.h"
#include "hardware/spi.h"

// Raspberry Pi Pico / Pico 2: SPI1 shared by L3GD20 and MCP3008.
// 【基礎プログラムでの変更】ピンの番号を、board.h の名前に置き換えました。先生のファイルで変えたのは、ここだけです。
//   機体の基板では、元と同じ番号です（SPI1、SCK=GP10、MOSI=GP11、MISO=GP12、CS=GP13）。
//   教育用の実験基板の設定（board.h の BOARD_EDU が 1）のときだけ、別のピンになります。
#include "board.h"
#define L3GD20_SPI_PORT             BOARD_SPI1_PORT
#define L3GD20_SPI_SCK              PIN_SPI1_SCK   // 機体の基板では GP10: SPI1 SCK
#define L3GD20_SPI_MOSI             PIN_SPI1_MOSI  // 機体の基板では GP11: SPI1 TX / MOSI
#define L3GD20_SPI_MISO             PIN_SPI1_MISO  // 機体の基板では GP12: SPI1 RX / MISO
#define L3GD20_SPI_CS               PIN_GYRO_CS    // 機体の基板では GP13: L3GD20 CS (active low)
#define L3GD20_SPI_BAUDRATE         1000000u

// CTRL_REG4 FS=10: +/-2000 dps; sensitivity = 70 mdps/LSB.
#define L3GD20_SENSITIVITY_2000DPS  0.070f

// CTRL_REG1=0x0F selects 95 Hz ODR. 11 ms is slightly longer than 1/95 s.
#define L3GD20_CALIBRATION_INTERVAL_MS  11u

// Z-axis gyro data.
// raw    : latest uncorrected 16-bit sensor output
// offset : average raw value measured while stationary (zero-rate offset)
// dps    : offset-corrected angular velocity [deg/s]
typedef struct {
    int16_t raw;
    int16_t offset;
    float   dps;
} gyro_data_t;

// Initialize SPI1 and the L3GD20 (95 Hz, normal mode, Z axis enabled,
// +/-2000 dps). The shared SPI bus must not be used by another device
// simultaneously with an L3GD20 transaction.
void l3gd20_init(void);

void l3gd20_write_reg(uint8_t reg, uint8_t data);
uint8_t l3gd20_read_reg(uint8_t reg);

// Read the latest uncorrected Z-axis output.
int16_t l3gd20_read_raw(void);

// Calibrate the Z-axis zero-rate offset while the robot is stationary.
// samples: number of readings to average (e.g. 200, approximately 2.2 s).
// Returns false if gyro is NULL or samples is zero.
bool l3gd20_calibrate(gyro_data_t *gyro, uint16_t samples);

// Read Z-axis data and update raw and offset-corrected dps.
// Run l3gd20_calibrate() before relying on dps.
void l3gd20_read_gyro(gyro_data_t *gyro);

#endif // L3GD20_H
