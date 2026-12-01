#ifndef L3GD20_REGISTERS_H
#define L3GD20_REGISTERS_H

// L3GD20 register map (register addresses are hexadecimal).

// Device identification register: L3GD20 returns 0xD4.
#define L3GD20_WHO_AM_I       0x0F

// Control registers.
#define L3GD20_CTRL_REG1      0x20
#define L3GD20_CTRL_REG2      0x21
#define L3GD20_CTRL_REG3      0x22
#define L3GD20_CTRL_REG4      0x23
#define L3GD20_CTRL_REG5      0x24

// Reference and temperature registers.
#define L3GD20_REFERENCE     0x25
#define L3GD20_OUT_TEMP      0x26
#define L3GD20_STATUS_REG    0x27

// Angular-rate output registers (low byte, then high byte).
#define L3GD20_OUT_X_L       0x28
#define L3GD20_OUT_X_H       0x29
#define L3GD20_OUT_Y_L       0x2A
#define L3GD20_OUT_Y_H       0x2B
#define L3GD20_OUT_Z_L       0x2C
#define L3GD20_OUT_Z_H       0x2D

#endif // L3GD20_REGISTERS_H
