
#include "ds2482.h"
#include "ds2423.h"

// Scratchpad locations (Note, command is the index 0)



#define SCRATCHPAD_LEN  32 /*Two address bytes*/
#define CMD_LEN         1

extern uint8_t ROM_NO[ONEWIRE_DEVID_LEN];
//static uint8_t scratchpad[SCRATCHPAD_LEN + CMD_LEN];
//static uint8_t sendlen = 0;

#if 0
static bool ds2423_transfer_scratchpad(uint8_t *dev_id, uint8_t command)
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
#endif

/* if dev_id == NULL --> Device is already selected */
bool ds2423_read_mem_and_counter(uint8_t *dev_id, uint32_t *counter_val, uint8_t page_addr_lo, uint8_t page_addr_hi, uint8_t *read_mem)
{
    uint8_t i = 0;
    uint8_t tmp = 0;
    uint8_t tmp2[4];

    if (dev_id)
    {
        // select the device
        if (!OWSelectDevice(dev_id))
        {
            return false;
        }
    }

    *counter_val = 0;

    OWWriteByte(DS2423_CMD_READ_MEM_AND_COUNTER);
    OWWriteByte(page_addr_lo);
    OWWriteByte(page_addr_hi);

    for (i = 0; i < (32 + 4 + 4 + 2); i++)
    {
        tmp = OWReadByte();

        /* First 32 bytes are page data from ds2423 */
        if (i < 32 && read_mem)
        {
            *read_mem = tmp;
            read_mem++;
        }
        else if (i < 32)
        {
            /* We're not interested on the page data */
        }
        else if (i >= 32 && i < (32 + 4))
        {
            /* Counter value */
            tmp2[i-32] = tmp;
            //val <<= (i - 32);
            //*counter_val |= tmp;
        }
        else
        {
        }
    }
#if 1
    *counter_val = tmp2[3]; *counter_val <<= 8;
    *counter_val |= tmp2[2]; *counter_val <<= 8;
    *counter_val |= tmp2[1]; *counter_val <<= 8;
    *counter_val |= tmp2[0];
    //nav_distance_to_target = data[3]; nav_distance_to_target <<= 8;
    //nav_distance_to_target |= data[2]; nav_distance_to_target <<= 8;
    //nav_distance_to_target |= data[1]; nav_distance_to_target <<= 8;
    //nav_distance_to_target |= data[0];
#endif
    return true;
}
