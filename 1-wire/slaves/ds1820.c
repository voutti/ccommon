
#include "ds2482.h"
#include "ds1820.h"

// Scratchpad locations (Note, command is the index 0)
#define TEMP_LSB        1
#define TEMP_MSB        2
#define HIGH_ALARM_TEMP 3
#define LOW_ALARM_TEMP  4
#define CONFIGURATION   5
#define INTERNAL_BYTE   6
#define COUNT_REMAIN    7
#define COUNT_PER_C     8
#define SCRATCHPAD_CRC  9

// Device resolution
#define TEMP_9_BIT  0x1F //  9 bit
#define TEMP_10_BIT 0x3F // 10 bit
#define TEMP_11_BIT 0x5F // 11 bit
#define TEMP_12_BIT 0x7F // 12 bit

#define SCRATCHPAD_LEN  9
#define CMD_LEN         1

extern uint8_t ROM_NO[ONEWIRE_DEVID_LEN];
static uint8_t scratchpad[SCRATCHPAD_LEN + CMD_LEN];
static uint8_t sendlen = 0;

#ifdef DS_LOGPRINT_ENABLED
extern void logprint(char * text);
extern char tmp[40];
#endif

uint8_t ds1820_trig_convert(void)
{
    return OWWriteBytePower(DS1820_CMD_CONVERT);
}

bool ds1820_is_conv_finished(void)
{
    if (OWReadByte() != 0xFF)
        return false;

    return true;
}

static bool ds1820_transfer_scratchpad(uint8_t *dev_id, uint8_t command)
{
    uint8_t i;

    if (dev_id)
    {
        // select the device
        if (!OWSelectDevice(dev_id))
        {
            return false;
        }
    }
    // Read Scratch pad
    // byte 0: temperature LSB
    // byte 1: temperature MSB
    // byte 2: high alarm temp
    // byte 3: low alarm temp
    // byte 4: DS18S20: store for crc
    //         DS18B20 & DS1822: configuration register
    // byte 5: internal use & crc
    // byte 6: DS18S20: COUNT_REMAIN
    //         DS18B20 & DS1822: store for crc
    // byte 7: DS18S20: COUNT_PER_C
    //         DS18B20 & DS1822: store for crc
    // byte 8: SCRATCHPAD_CRC

    sendlen = 0;
    scratchpad[sendlen++] = command;
    for (i = 0; i < SCRATCHPAD_LEN; i++)
        scratchpad[sendlen++] = 0xFF;

    OWBlock(scratchpad,sendlen);

    /* 26.3.2017: Added verifying if device actually responded by checking if content changed */
    for (i = 1; i < SCRATCHPAD_LEN; i++)
    {
        if (scratchpad[i] != 0xFF)
        {
            return true;
        }
    }
    return false;
}

#if 0
uint8_t ds1820_get_resolution(uint8_t read_scratchpad_required, uint8_t *dev_id, uint8_t *resolution)
{
    // DS18S20 and DS1820 have no configuration register

    if ((dev_id && dev_id[0] == DS1820_FAMILY_CODE_DS18S20) ||
        (!dev_id && ROM_NO[0] == DS1820_FAMILY_CODE_DS18S20))
    {
        *resolution = TEMP_12_BIT;
        return true;
    }

    if (read_scratchpad_required == true && ds1820_transfer_scratchpad(dev_id, DS1820_CMD_READ_SCRATCHPAD) == false)
    {
        return false;
    }

    *resolution = scratchpad[CONFIGURATION];
    return true;

}
#endif

#if 0
uint8_t ds1820_set_resolution(uint8_t *dev_id, uint8_t resolution)
{
    // DS18S20 and DS1820 have no configuration register

    if ((dev_id && dev_id[0] == DS1820_FAMILY_CODE_DS18S20) ||
        (!dev_id && ROM_NO[0] == DS1820_FAMILY_CODE_DS18S20))
    {
        return false;
    }

    scratchpad[CONFIGURATION] = resolution;

    return ds1820_transfer_scratchpad(dev_id, DS1820_CMD_WRITE_SCRATCHPAD);
}
#endif

#if 0
/* Assumes that b is always positive*/
static int16_t divideDown(int16_t a_numerator, uint8_t a_denominator)
{
    return (a_numerator / a_denominator) + ((a_numerator % a_denominator) >> 15);
}
#endif

/* if dev_id == NULL --> Device is already selected */
bool ds1820_get_temperature(uint8_t *dev_id, int16_t *temperature_x100)
{
    int32_t fpTemperature;
#if 0
    uint8_t tval, i;
#endif

    if (ds1820_transfer_scratchpad(dev_id, DS1820_CMD_READ_SCRATCHPAD) == false)
    {
        return false;
    }

    //HACK: poista
    //scratchpad[TEMP_MSB] = 0x01;
    //scratchpad[TEMP_LSB] = 0x91;

    fpTemperature = (((int16_t) scratchpad[TEMP_MSB]) << 11) | (((int16_t) scratchpad[TEMP_LSB]) << 3);

    if ((dev_id && dev_id[0] == DS1820_FAMILY_CODE_DS18S20) ||
            (!dev_id && ROM_NO[0] == DS1820_FAMILY_CODE_DS18S20))
    {

#if defined (DS_LOGPRINT_ENABLED) && 0
    snprintf(tmp, sizeof(tmp), "PERC:0x%02x, REM:%02x", scratchpad[COUNT_PER_C], scratchpad[COUNT_REMAIN]);
    logprint(tmp);

#endif
        fpTemperature = ((fpTemperature & 0xfff0) << 3) - 16 +
                (
                        ((scratchpad[COUNT_PER_C] - scratchpad[COUNT_REMAIN]) << 7) /
                        scratchpad[COUNT_PER_C]
                );
    }

    // fpTemperature is now in 1/128 C
#if defined (DS_LOGPRINT_ENABLED) && 0
    snprintf(tmp, sizeof(tmp), "fpt:%d", fpTemperature);
    logprint(tmp);
#endif
#if 0
    *temp_int = (i8) divideDown(fpTemperature, 128);
    *temp_decimals = 0;

    tval = (uint8_t) (abs(fpTemperature) & 0x7F);

    for (i = 3; i < 7; i++)
    {
        if ((tval >> i) & 0x01)
        {
            *temp_decimals += (10000/(128/(1 << i)));
        }
    }
#elseif 0
    *temperature_x100 = divideDown(fpTemperature, 128) * 100;
    tval = (uint8_t) (abs(fpTemperature) & 0x7F);

    for (i = 3; i < 7; i++)
    {
        if ((tval >> i) & 0x01)
        {
            *temperature_x100 += (100/(128/(1 << i)));
        }
    }
#else
    /* With 12bit resolution LSB is 0.0625*/
    //fpTemperature = (fpTemperature * 625);
    fpTemperature = (fpTemperature * 78125);
    *temperature_x100 = (int16_t) (fpTemperature / 100000);
#endif

#if defined (DS_LOGPRINT_ENABLED) && 0
    snprintf(tmp, sizeof(tmp), "Scr= 0x%02x%02x, x100:%d, fp:%d", scratchpad[TEMP_MSB], scratchpad[TEMP_LSB], *temperature_x100, fpTemperature);
    logprint(tmp);
#endif
    return true;
}
