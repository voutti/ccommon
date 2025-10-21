
#ifndef __DS2438_H__
#define __DS2438_H__

#include "ds2482.h"

#pragma compile("ds2438.c")

#define DS2438_FAMILY_CODE                      0x26

#define DS2438_TEMPERATURE_CONVERSION_COMMAND   0x44
#define DS2438_VOLTAGE_CONVERSION_COMMAND       0xb4
#define DS2438_WRITE_SCRATCHPAD_COMMAND         0x4e
#define DS2438_COPY_SCRATCHPAD_COMMAND          0x48
#define DS2438_READ_SCRATCHPAD_COMMAND          0xbe
#define DS2438_RECALL_MEMORY_COMMAND            0xb8
#define DS2438_PAGE_0                           0x00

#define DS2438_CHA 0
#define DS2438_CHB 1

#define DS2438_MODE_CHA         0x01
#define DS2438_MODE_CHB         0x02
#define DS2438_MODE_TEMPERATURE 0x04

#define DS2438_TEMPERATURE_DELAY 10
#define DS2438_VOLTAGE_CONVERSION_DELAY 8

#define SP_P0_INDEX_STATUS_REG     0
#define SP_P0_INDEX_TEMP_LSB       1
#define SP_P0_INDEX_TEMP_MSB       2
#define SP_P0_INDEX_VOLT_LSB       3
#define SP_P0_INDEX_VOLT_MSB       4
#define SP_P0_INDEX_CURR_LSB       5
#define SP_P0_INDEX_CURR_MSB       6
#define SP_P0_INDEX_THRESH         7

#define DS2438_CH_INVALID   0x10

#define ST_IAD_POS  0
#define ST_CA_POS   1
#define ST_EE_POS   2
#define ST_AD_POS   3
#define ST_TB_POS   4
#define ST_NVB_POS  5
#define ST_ADB_POS  6
#define ST_X_POS    7

#define ST_IAD_MASK (1 << ST_IAD_POS)
#define ST_CA_MASK  (1 << ST_CA_POS)
#define ST_EE_MASK  (1 << ST_EE_POS)
#define ST_AD_MASK  (1 << ST_AD_POS)
#define ST_TB_MASK  (1 << ST_TB_POS)
#define ST_NVB_MASK (1 << ST_NVB_POS)
#define ST_ADB_MASK (1 << ST_ADB_POS)
#define ST_X_MASK   (1 << ST_X_POS)

typedef struct ds2438_scratchpad_page0
{
#if 0
    uint16_t status_iad : 1;
    uint16_t status_ca : 1;
    uint16_t status_ee : 1;
    uint16_t status_ad : 1;
    uint16_t status_tb : 1;
    uint16_t status_nvb : 1;
    uint16_t status_adb : 1;
    uint16_t status_x : 1;
#else
    uint8_t status;
#endif
    uint8_t temp_lsb;
    uint8_t temp_msb;
    uint8_t volt_lsb;
    uint8_t volt_msb;
    uint8_t curr_lsb;
    uint8_t curr_msb;
    uint8_t threshold;
}ds2438_scratchpad_page0_t;

typedef struct ds2438_scratchpad_page1
{
    uint32_t etm_timestamp;
    uint8_t ica;
    uint8_t offset_lsb;
    uint8_t offset_msb;
    uint8_t reserved;
}ds2438_scratchpad_page1_t;

typedef struct ds2438_scratchpad_page2
{
    uint32_t disconnect_timestamp;
    uint32_t end_of_charge_timestamp;
}ds2438_scratchpad_page2_t;

typedef struct ds2438_scratchpad_userpage
{
    uint8_t userdata[8];
}ds2438_scratchpad_userpage_t;



bool    ds2438_is_conv_finished(void);
bool    ds2438_set_config(uint8_t *dev_id, uint8_t config);
bool    ds2438_read_temperature_bytes_to_scratchpad(uint8_t *dev_id);
void    ds2438_get_temp_from_scratchpad(int16_t *temperature_x_100);
void    ds2438_get_voltage_from_scratchpad(int16_t *volt_mv);
void    ds2438_print_det_data(uint8_t *dev_id);
bool    ds2438_request_conversion(uint8_t *dev_id, uint8_t conv_cmd);
bool    ds2438_read_scratchpad(uint8_t *dev_id, uint8_t page, uint8_t len);
void    ds2438_get_current_from_scratchpad(int16_t *current, uint16_t r_sens);
#endif // __DS2438_H__
