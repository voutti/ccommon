#include <stdio.h>
#include <string.h>

#include "rtc.h"



uint8_t rtc_makeBCD (char d, char m)
{
  return ((d-'0')*16+(m-'0'));
}


/* --------------------------------------------------------------- */

app_ret_code_t rtc_get_datetime(ds_reg_data_t *reg_data)
{
  memset(reg_data, 0, sizeof(ds_reg_data_t));
  return i2c_read_register(I2C_ADDRESS, DS_SECONDS_REG_ADDR, sizeof(ds_reg_data_t), (uint8_t*)&reg_data->seconds, false);
}

/* --------------------------------------------------------------- */

app_ret_code_t rtc_set_datetime(ds_reg_data_t *reg_data)
{
  return i2c_write_register(I2C_ADDRESS, DS_SECONDS_REG_ADDR, sizeof(ds_reg_data_t), (uint8_t*)&reg_data->seconds);
}

/* --------------------------------------------------------------- */


