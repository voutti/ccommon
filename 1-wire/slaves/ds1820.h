
#ifndef __DS1820_H__
#define __DS1820_H__

#pragma compile("ds1820.c")

#define DS1820_FAMILY_CODE_DS18B20  0x28
#define DS1820_FAMILY_CODE_DS18S20  0x10 // also DS1820
#define DS1820_FAMILY_CODE_DS1822   0x22
#define DS1820_FAMILY_CODE_DS1825   0x3B
#define DS1820_FAMILY_CODE_DS28EA00 0x42

#define DS1820_CMD_CONVERT          0x44
#define DS1820_CMD_READ_SCRATCHPAD  0xBE
#define DS1820_CMD_WRITE_SCRATCHPAD 0x4E
#define DS1820_CMD_COPY_SCRATCHPAD  0x48
#define DS1820_CMD_RECALL_E2        0xB8
#define DS1820_CMD_READ_PWR_SUPPLY  0xB4

#define DS1820_CONVERSION_FAILED    0xFFFF

uint8_t ds1820_trig_convert(void);
bool    ds1820_is_conv_finished(void);
bool    ds1820_get_temperature(uint8_t *dev_id, int16_t *temperature_x100);

#endif
