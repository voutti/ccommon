#ifndef _RTC_H_
#define _RTC_H_

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

#include <c64/cia.h>

#include "common.h"
#include "i2c.h"

#pragma compile("rtc.c")

#define outb(addr, val)        (*(addr) = (val))
#define inb(addr)              (*(addr))

#define USE_12H_CLOCK_OR_MASK           0x40
#define USE_24H_CLOCK_AND_MASK          0x3F

#define I2C_ADDRESS                     0x68
#define CHIP_TYPE_DS1307                0
#define CHIP_TYPE_DS3231                1

/* Common Register Addresses */
#define DS_SECONDS_REG_ADDR             0x00

/* DS1307 specific */
#define DS1307_CTRL_REG_ADDR            0x07

#define SQW_PIN_STATE_HIGH_MASK         0x80
#define SQW_OSC_ENABLE_MASK             0x10
#define SQW_1HZ_MASK                    0x00
#define SQW_4_096KHZ                    0x01
#define SQW_8_192KHZ                    0x02
#define SQW_32_768KHZ                   0x03

/* DS3231 specific */
#define DS3231_CTRL_REG_ADDR            0x0E
#define DS3231_CTRL_STATUS_REG_ADDR     0x0F
#define DS3231_TEMPERATURE_MSB_REG      0x11
#define DS3231_TEMPERATURE_LSB_REG      0x12

typedef struct
{
    uint8_t seconds;
    uint8_t minutes;
    uint8_t hours;
    uint8_t dayofweek;
    uint8_t dayofmonth;
    uint8_t month;
    uint8_t year; // 0 - 99, so add 2000
}ds_reg_data_t;


uint8_t         rtc_makeBCD (char d, char m);
app_ret_code_t  rtc_get_datetime(ds_reg_data_t *reg_data);
app_ret_code_t  rtc_set_datetime(ds_reg_data_t *reg_data);

#endif //_RTC_H_
