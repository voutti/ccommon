#include "ds2438.h"

#define SCRATCHPAD_LEN  8
#define CRC_LEN         1

static uint8_t scratchpad[SCRATCHPAD_LEN + CRC_LEN];
#ifdef DS_LOGPRINT_ENABLED
extern void logprint(char * text);
extern char tmp[40];
#endif

bool ds2438_is_conv_finished(void)
{
    if (OWReadByte() != 0xFF)
        return false;

    return true;
}

static bool ds2438_write_scratchpad(uint8_t *dev_id, uint8_t page, uint8_t len)
{
    uint8_t i;

    // select the device
    if (!OWSelectDevice(dev_id))
    {
        return false;
    }

    OWWriteByte(DS2438_WRITE_SCRATCHPAD_COMMAND);
    OWWriteByte(page);

    for (i = 0; i < len; i++)
        OWWriteByte(scratchpad[i]);

    // select the device
    if (!OWSelectDevice(dev_id))
    {
        return false;
    }
    OWWriteByte(DS2438_COPY_SCRATCHPAD_COMMAND);
    OWWriteByte(page);
    return true;
}

static bool ds2438_write_data(uint8_t *dev_id, uint8_t *data, uint8_t len)
{
    uint8_t i;

    // select the device
    if (!OWSelectDevice(dev_id))
    {
        return false;
    }

    for (i = 0; i < len; i++)
        OWWriteByte(data[i]);

    return true;
}

bool ds2438_read_scratchpad(uint8_t *dev_id, uint8_t page, uint8_t len)
{
    uint8_t i;

    memset(scratchpad, 0xFF, sizeof(scratchpad));

    // select the device
    if (!OWSelectDevice(dev_id))
    {
        return false;
    }

    OWWriteByte(DS2438_RECALL_MEMORY_COMMAND);
    OWWriteByte(page);

    // select the device
    if (!OWSelectDevice(dev_id))
    {
        return false;
    }
    OWWriteByte(DS2438_READ_SCRATCHPAD_COMMAND);
    OWWriteByte(page);

    for (i = 0; i < len; i++)
        scratchpad[i] = OWReadByte();

    /* Check if device is actually online */
#if 1
    for (i = 1; i < 9; i++)
    {
        if (scratchpad[i] != 0xFF)
        {
            return true;
        }
    };
#endif

#if 0
    {
        uint8_t tm[20];
        snprintf(tm, sizeof(tm), "%02x%02x%02x%02x%02x%02x%02x%02x%02x",
                scratchpad[0], scratchpad[1], scratchpad[2], scratchpad[3], scratchpad[4],
                scratchpad[5], scratchpad[6], scratchpad[7], scratchpad[8]);
        logprint(tm);
    }
#endif
    return false;
}

bool ds2438_set_config(uint8_t *dev_id, uint8_t config)
{
    memset(scratchpad, 0, sizeof(scratchpad));
    scratchpad[0] = config;

    if (ds2438_write_scratchpad(dev_id, DS2438_PAGE_0, 1) == false)
    {
        return false;
    }
    return true;
}
//
bool ds2438_request_conversion(uint8_t *dev_id, uint8_t conv_cmd)
{

    if (ds2438_write_data(dev_id, &conv_cmd, sizeof(conv_cmd)) == false)
    {
        return false;
    }
    return true;
}

bool ds2438_read_temperature_bytes_to_scratchpad(uint8_t *dev_id)
{

    /* To save time we choose to read only until temp bytes - no CRC is read at the moment */
    return ds2438_read_scratchpad(dev_id, DS2438_PAGE_0, 3);
}

void ds2438_get_temp_from_scratchpad(int16_t *temperature_x_100)
{
    //char iii[30];
    //snprintf(iii, sizeof(iii), "int:%d,dec:%d", scratchpad[SP_P0_INDEX_TEMP_MSB], scratchpad[SP_P0_INDEX_TEMP_LSB]);
    //logprint(iii);
    uint16_t temp_decimals_x_1000 = (3125 * ((uint32_t)scratchpad[SP_P0_INDEX_TEMP_LSB] >> 3) / 10);
    int8_t   temp_int = scratchpad[SP_P0_INDEX_TEMP_MSB];
    *temperature_x_100 = (int16_t)(temp_int * 100);
    if (*temperature_x_100 < 0)
        {
        *temperature_x_100 -= ((temp_decimals_x_1000 + 50) / 100);
        }
    else
    {
        *temperature_x_100 += ((temp_decimals_x_1000 + 50) / 100);
    }
#if 0
    snprintf(tmp, sizeof(tmp), "dec:%d.%d", temp_int, temp_decimals_x_1000);
    logprint(tmp);
#endif
}

void ds2438_get_voltage_from_scratchpad(int16_t *volt_mv)
{
    *volt_mv = scratchpad[SP_P0_INDEX_VOLT_MSB];
    *volt_mv <<= 8;
    *volt_mv |= scratchpad[SP_P0_INDEX_VOLT_LSB];
    *volt_mv *= 10;
}

void ds2438_get_current_from_scratchpad(int16_t *current, uint16_t r_sens)
{
    *current = scratchpad[SP_P0_INDEX_CURR_MSB];
    *current <<= 8;
    *current |= (scratchpad[SP_P0_INDEX_CURR_MSB] & 0x03);
    /* Check sign bit (LSB) */
    if (scratchpad[SP_P0_INDEX_CURR_MSB] | 0x80)
    {
        *current =  *current * (-1);
    }

    /* Change from raw to mA */
    /*I = Current Register / (4096 * RSENS) (where RSENS is in ohm) */
    /* note, that Taaralabs module RSENS is 240ohm */
    *current = (*current)/ (4096 * r_sens);
}

#ifdef DS_LOGPRINT_ENABLED
uint8_t ds2438_print_page0_data(uint8_t *page0_ptr, uint8_t desc_color, uint8_t data_color)
{
    ds2438_scratchpad_page0_t *ptr = (ds2438_scratchpad_page0_t*)page0_ptr;
    uint16_t uword;
    int16_t iword;

    textcolor(desc_color);
    printf("StatReg (uint8_t) X ADB NVB TB AD EE CA IAD\n");
    textcolor(data_color);
    printf("        0x%02x %d  %d   %d   %d  %d  %d  %d  %d\n", ptr->status,
            (ptr->status >> ST_X_POS) & 1,
            (ptr->status >> ST_ADB_POS) & 1,
            (ptr->status >> ST_NVB_POS) & 1,
            (ptr->status >> ST_TB_POS) & 1,
            (ptr->status >> ST_AD_POS) & 1,
            (ptr->status >> ST_EE_POS) & 1,
            (ptr->status >> ST_CA_POS) & 1,
            (ptr->status >> ST_IAD_POS) & 1
            );

    ds2438_get_temp_from_scratchpad(&iword);
    textcolor(desc_color);
    printf("Temp    (int16_t)  Celsius\n");
    textcolor(data_color);
    //TODO : This is wrong!!
    printf("        0x%04x %d.%.2dC\n", ((ptr->temp_msb << 8) | ptr->temp_lsb), iword / 100, (iword - (iword / 100) * 100) * (iword < 0 ? (-1) : 1));

    ds2438_get_voltage_from_scratchpad(&iword);
    textcolor(desc_color);
    printf("Volt %s    (uint16_t)     converted\n", "chanX"); //TODO: choose chan based on config
    textcolor(data_color);
    printf("           0x%04x %dmV\n", ((ptr->volt_msb << 8) | ptr->volt_lsb), uword);

    ds2438_get_current_from_scratchpad(&iword, 25); // TODO : make rsens user defineable!!
    textcolor(desc_color);
    printf("Current    (uint16_t)  converted\n");
    textcolor(data_color);
    printf("           0x%04x %dmV\n", ((ptr->curr_msb << 8) | ptr->curr_lsb), iword);

    return 0;
}

void ds2438_print_page1_data(uint8_t *page1_ptr, uint8_t desc_color, uint8_t data_color)
{
    ds2438_scratchpad_page1_t *ptr = (ds2438_scratchpad_page1_t *)page1_ptr;
    uint16_t uword;

    textcolor(desc_color);
    printf("ETM Timestamp: ");
    textcolor(data_color);
    printf("%d\n", ptr->etm_timestamp);

    textcolor(desc_color);
    printf("Integrated Current Accumulator: ");
    textcolor(data_color);
    printf("%d\n", ptr->ica);

    textcolor(desc_color);
    printf("ADC Offset: ");
    textcolor(data_color);
    uword = (ptr->offset_msb & 0x0F) << 5;
    uword |= ((ptr->offset_lsb) >> 3);
    if (ptr->offset_msb & 0x10)
    {
        uword = uword * -1;
    }
    printf("%d\n", uword);
}

void ds2438_print_det_data(uint8_t *dev_id)
{
    uint8_t i = 0;

#if 0
    /*For debugging */
    snprintf(tmp, sizeof(tmp), "Read %02x%02x%02x%02x%02x%02x%02x%02x",
            dev_id[7],
            dev_id[6],
            dev_id[5],
            dev_id[4],
            dev_id[3],
            dev_id[2],
            dev_id[1],
            dev_id[0]);
    logprint(tmp);
#endif

    /* Set status register */
    ds2438_set_config(dev_id, 0x0F);

    /* Perform all possible conversions */
    ds2438_request_conversion(dev_id, DS2438_TEMPERATURE_CONVERSION_COMMAND);
    while (ds2438_is_conv_finished() == false && i++ < 10);

    i = 0;
    ds2438_request_conversion(dev_id, DS2438_VOLTAGE_CONVERSION_COMMAND);
    while (ds2438_is_conv_finished() == false && i++ < 10);

    /* Read all 8 pages to scratchpad one at a time */
    for (i = 0; i < 8; i++)
    {
        snprintf(tmp, sizeof(tmp), "Reading page %d", i);
        logprint(tmp);

        if (ds2438_read_scratchpad(dev_id, i, 9) == false)
        {
            snprintf(tmp, sizeof(tmp), "Failed to read page %d", i);
            logprint(tmp);
            continue;
        }
        switch(i)
        {
        case 0:
            ds2438_print_page0_data(scratchpad, COLOR_BLUE, COLOR_YELLOW);
            break;
        case 1:
            ds2438_print_page1_data(scratchpad, COLOR_BLUE, COLOR_YELLOW);
            break;
        default:
            break;
        }
    }

}
#endif // DS_LOGPRINT_ENABLED

