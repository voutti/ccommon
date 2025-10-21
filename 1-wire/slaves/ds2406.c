#include "ds2482.h"
#include "ds2406.h"

// Scratchpad locations (Note, command is the index 0)



#define SCRATCHPAD_LEN  32 /*Two address bytes*/
#define CMD_LEN         1

#define CH_INFO_PIO_A_FLIPFLOP  0
#define CH_INFO_PIO_b_FLIPFLOP  1
#define CH_INFO_PIO_A_SENSED    2
#define CH_INFO_PIO_B_SENSED    3
#define CH_INFO_PIO_A_ACT_LATCH 4
#define CH_INFO_PIO_B_ACT_LATCH 5
#define CH_INFO_NO_OF_CHANS     6
#define CH_INFO_SUPPLY_IND      7

extern uint8_t ROM_NO[ONEWIRE_DEVID_LEN];
#ifdef DS_LOGPRINT_ENABLED
extern void logprint(char * text);
extern char tmp[40];
#endif
static uint8_t scratchpad[SCRATCHPAD_LEN + CMD_LEN];
//static uint8_t sendlen = 0;

static bool ds2406_read_status(uint8_t *dev_id)
{
    uint8_t i;

    memset(scratchpad, 0, sizeof(scratchpad));

    // select the device
    if (!OWSelectDevice(dev_id))
    {
        return false;
    }

    OWWriteByte(DS2406_READ_STATUS);

    /* Set address (two bytes) where to start reading */
    OWWriteByte(0);
    OWWriteByte(0);

    // select the device
    //if (!OWSelectDevice(dev_id))
    //{
    //    return false;
   // }

    for (i = 0; i < 9; i++)
        scratchpad[i] = OWReadByte();

    /* Verify if device actually was online */
#if 1
    for (i = 1; i < 9; i++)
    {
        if (scratchpad[i] != 0)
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

static bool get_channel_info(uint8_t *dev_id, uint8_t control_byte, uint8_t *chan_info)
{
    if (dev_id)
    {
        // select the device
        //if (!OWSelectDevice(dev_id) || !OWVerify()) // Takes a bit too long to use OWverify...
        if (!OWSelectDevice(dev_id))
        {
            return false;
        }
    }

    OWWriteByte(DS2406_CHANNEL_ACCESS);
    OWWriteByte(control_byte);
    /*The bit assignments of Channel Control Byte 2 are reserved for future development.
     The bus master should always send FFh for the second Channel Control Byte.*/
    OWWriteByte(0xFF);

    *chan_info = OWReadByte();
    /* Hack way to determine if device is actually online - read another byte - if it is 0xFF then the device is offline */
    if (*chan_info == 0xFF && OWReadByte() == 0xFF)
    {
        return false;
    }

#if 0
    {
        char tm[4];
        snprintf(tm, sizeof(tm), "%02x", *chan_info);
        logprint(tm);
        snprintf(tm, sizeof(tm), "%02x", OWReadByte());
        logprint(tm);
    }
#endif
    return true;

}

bool ds2406_set_pio_states(uint8_t *dev_id, uint8_t pio_a_state, uint8_t pio_b_state)
{
    uint8_t state = (((!pio_a_state << 5) & 0x20) | ((!pio_b_state << 6) & 0x40)) | 0x0F;
    uint8_t i = 0;

    if (dev_id)
    {
        // select the device
        //if (!OWSelectDevice(dev_id) || !OWVerify()) // Takes a bit too long to use OWverify...
        if (!OWSelectDevice(dev_id))
        {
            return false;
        }
    }
    //snprintf(tmp, sizeof(tmp), "state:0x%02x", state);
    //logprint(tmp);
#if 0
    OWWriteByte(DS2406_WRITE_STATUS);
    OWWriteByte(0x07);
    OWWriteByte(0x00);
    OWWriteByte(state);

    for ( i = 0; i < 6; i++) {
        state = OWReadByte();
     }
    OWWriteByte(0xFF);
#else
    scratchpad[0] = DS2406_WRITE_STATUS;
    scratchpad[1] = 0x07;
    scratchpad[2] = 0x00;
    scratchpad[3] = state;
    scratchpad[4] = 0xFF; /* These will also read CRC */
    scratchpad[5] = 0xFF; /* These will also read CRC */
    OWBlock(scratchpad,6);
    //state = OWReadByte();
    //state = OWReadByte();
    OWWriteByte(0xFF);
#endif

    return true;
}

bool ds2406_get_pio_states(uint8_t *dev_id, uint8_t *ch_a, uint8_t *ch_a_latch, uint8_t *ch_b, uint8_t *ch_b_latch, uint8_t clear_latches)
{
    uint8_t chan_info = 0;

    if (get_channel_info(dev_id, (CH_CTRL_BYTE_CHS0 | CH_CTRL_BYTE_CHS1 | CH_CTRL_BYTE_IM |
            (clear_latches != 0 ? CH_CTRL_BYTE_ALR : 0)), &chan_info))
    {
        *ch_a = (chan_info >> CH_INFO_PIO_A_SENSED) & 0x01;
        *ch_a_latch = (chan_info >> CH_INFO_PIO_A_ACT_LATCH) & 0x01;
        *ch_b = (chan_info >> CH_INFO_PIO_B_SENSED) & 0x01;
        *ch_b_latch = (chan_info >> CH_INFO_PIO_B_ACT_LATCH) & 0x01;
        if (((chan_info >> CH_INFO_NO_OF_CHANS) & 0x01) == 0)
        {
            /* This 2406 only has one channel */
            *ch_b_latch = DS2406_CH_INVALID;
            *ch_b = DS2406_CH_INVALID;
        }

        return true;
    }

    return false;
}

#ifdef DS_LOGPRINT_ENABLED

uint8_t ds2406_print_page0_data(uint8_t *page0_ptr, uint8_t desc_color, uint8_t data_color)
{
    ds2406_scratchpad_page0_t *ptr = (ds2406_scratchpad_page0_t*)page0_ptr;
    uint8_t i;


    textcolor(desc_color);
    printf("EEPROM 0: BM3 BM2 BM1 BM0 WP3 WP2 WP1 WP0\n");
    textcolor(data_color);
    printf("          0x%02x %d  %d   %d   %d  %d  %d  %d  %d\n", ptr->eprom_byte[0],
            (ptr->eprom_byte[0] >> BM3_POS) & 1,
            (ptr->eprom_byte[0] >> BM2_POS) & 1,
            (ptr->eprom_byte[0] >> BM1_POS) & 1,
            (ptr->eprom_byte[0] >> BM0_POS) & 1,
            (ptr->eprom_byte[0] >> WP3_POS) & 1,
            (ptr->eprom_byte[0] >> WP2_POS) & 1,
            (ptr->eprom_byte[0] >> WP1_POS) & 1,
            (ptr->eprom_byte[0] >> WP0_POS) & 1
            );

    for (i = 1; i < 7; i++)
    {
        textcolor(desc_color);
        printf("EEPROM %d: ", i);
        textcolor(data_color);
        printf("0x%02x\n",  ptr->eprom_byte[i]);
    }

    textcolor(desc_color);
    printf("SRAM: SI PIOB PIOA CSS4 CSS3 CSS2 CSS1 CSS0\n");
    textcolor(data_color);
    printf("          0x%02x %d  %d   %d   %d  %d  %d  %d  %d\n", ptr->eprom_byte[6],
            (ptr->eprom_byte[6] >> SRAM_SUPP_IND) & 1,
            (ptr->eprom_byte[6] >> SRAM_PIOB_FLOP_POS) & 1,
            (ptr->eprom_byte[6] >> SRAM_PIOA_FLOP_POS) & 1,
            (ptr->eprom_byte[6] >> SRAM_CSS4_POS) & 1,
            (ptr->eprom_byte[6] >> SRAM_CSS3_POS) & 1,
            (ptr->eprom_byte[6] >> SRAM_CSS2_POS) & 1,
            (ptr->eprom_byte[6] >> SRAM_CSS1_POS) & 1,
            (ptr->eprom_byte[6] >> SRAM_CSS0_POS) & 1);

    return 0;
}


void ds2406_print_det_data(uint8_t *dev_id)
{
    uint8_t i = 0;
    uint8_t cha, cha_latch, chb, chb_latch;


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

    ds2406_read_status(dev_id);
    ds2406_print_page0_data(scratchpad, COLOR_BLUE, COLOR_YELLOW);
    if (ds2406_get_pio_states(dev_id, &cha, &cha_latch, &chb, &chb_latch, 0) == true)
    {
        printf("\ncha:%02x, latch %02x, chb:%02x, latch %02x", cha,cha_latch, chb,chb_latch);
    }

}
#endif // DS_LOGPRINT_ENABLED
