#include "l3gd20.h"
#include "l3gd20_registers.h"

// L3GD20 SPI command bits: bit7=READ, bit6=address auto-increment.
#define L3GD20_SPI_READ      0x80u
#define L3GD20_SPI_AUTO_INC  0x40u

static inline void l3gd20_spi_config(void)
{
    // L3GD20 SPI mode 3 (CPOL=1, CPHA=1), 8-bit, MSB first.
    // Reconfigure before each L3GD20 transaction because SPI1 is shared.
    spi_set_format(L3GD20_SPI_PORT, 8, SPI_CPOL_1, SPI_CPHA_1, SPI_MSB_FIRST);
}

static inline void l3gd20_cs_select(void)
{
    gpio_put(L3GD20_SPI_CS, 0);
}

static inline void l3gd20_cs_deselect(void)
{
    gpio_put(L3GD20_SPI_CS, 1);
}

void l3gd20_write_reg(uint8_t reg, uint8_t data)
{
    uint8_t command = reg & 0x3Fu; // WRITE=0, auto-increment=0

    l3gd20_spi_config();
    l3gd20_cs_select();
    spi_write_blocking(L3GD20_SPI_PORT, &command, 1);
    spi_write_blocking(L3GD20_SPI_PORT, &data, 1);
    l3gd20_cs_deselect();
}

uint8_t l3gd20_read_reg(uint8_t reg)
{
    uint8_t command = (reg & 0x3Fu) | L3GD20_SPI_READ;
    uint8_t received_data = 0;

    l3gd20_spi_config();
    l3gd20_cs_select();
    spi_write_blocking(L3GD20_SPI_PORT, &command, 1);
    spi_read_blocking(L3GD20_SPI_PORT, 0x00, &received_data, 1);
    l3gd20_cs_deselect();

    return received_data;
}

void l3gd20_init(void)
{
    spi_init(L3GD20_SPI_PORT, L3GD20_SPI_BAUDRATE);
    gpio_set_function(L3GD20_SPI_SCK, GPIO_FUNC_SPI);
    gpio_set_function(L3GD20_SPI_MOSI, GPIO_FUNC_SPI);
    gpio_set_function(L3GD20_SPI_MISO, GPIO_FUNC_SPI);

    gpio_init(L3GD20_SPI_CS);
    gpio_set_dir(L3GD20_SPI_CS, GPIO_OUT);
    l3gd20_cs_deselect();

    // CTRL_REG1=0x0C: normal mode, ODR=95 Hz, BW=12.5 Hz,
    // Z enabled; X and Y disabled (PD=1, ZEN=1).
    l3gd20_write_reg(L3GD20_CTRL_REG1, 0x0Cu);

    // CTRL_REG4=0x20: full scale +/-2000 dps, little-endian output.
    l3gd20_write_reg(L3GD20_CTRL_REG4, 0x20u);

    // Allow the sensor/filter output to settle after enabling it.
    sleep_ms(100);
}

int16_t l3gd20_read_raw(void)
{
    uint8_t command;
    uint8_t data[2];

    // Burst read OUT_Z_L and OUT_Z_H.
    command = (L3GD20_OUT_Z_L & 0x3Fu) |
              L3GD20_SPI_READ | L3GD20_SPI_AUTO_INC;

    l3gd20_spi_config();
    l3gd20_cs_select();
    spi_write_blocking(L3GD20_SPI_PORT, &command, 1);
    spi_read_blocking(L3GD20_SPI_PORT, 0x00, data, sizeof(data));
    l3gd20_cs_deselect();

    return (int16_t)(((uint16_t)data[1] << 8) | data[0]);
}

bool l3gd20_calibrate(gyro_data_t *gyro, uint16_t samples)
{
    int64_t sum_z = 0;

    if ((gyro == NULL) || (samples == 0u)) {
        return false;
    }

    // Keep the robot completely still throughout this blocking calibration.
    for (uint16_t i = 0; i < samples; i++) {
        sum_z += l3gd20_read_raw();
        sleep_ms(L3GD20_CALIBRATION_INTERVAL_MS);
    }

    // Average raw output becomes the Z-axis zero-rate offset.
    gyro->offset = (int16_t)(sum_z / (int64_t)samples);
    gyro->raw = 0;
    gyro->dps = 0.0f;

    return true;
}

void l3gd20_read_gyro(gyro_data_t *gyro)
{
    if (gyro == NULL) {
        return;
    }

    gyro->raw = l3gd20_read_raw();

    // Remove the stationary offset, then convert to degrees per second.
    gyro->dps = (float)(gyro->raw - gyro->offset) *
                L3GD20_SENSITIVITY_2000DPS;
}
