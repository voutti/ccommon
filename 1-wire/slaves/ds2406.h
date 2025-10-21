
#ifndef __DS2406_H__
#define __DS2406_H__

#pragma compile("ds2406.c")

#define DS2406_FAMILY_CODE                  0x12

#define DS2406_CMD_COND_SEARCH_ROM          0xEC

#define DS2406_READ_MEMORY                  0xF0
#define DS2406_EXTENDED_READ_MEMORY         0xA5
#define DS2406_WRITE_MEMORY                 0x0F
#define DS2406_WRITE_STATUS                 0x55
#define DS2406_READ_STATUS                  0xAA
#define DS2406_CHANNEL_ACCESS               0xF5

#define CH_CTRL_BYTE_CRC0   (1 << 0)
#define CH_CTRL_BYTE_CRC1   (1 << 1)
#define CH_CTRL_BYTE_CHS0   (1 << 2)
#define CH_CTRL_BYTE_CHS1   (1 << 3)
#define CH_CTRL_BYTE_IC     (1 << 4)
#define CH_CTRL_BYTE_TOG    (1 << 5)
#define CH_CTRL_BYTE_IM     (1 << 6)
#define CH_CTRL_BYTE_ALR    (1 << 7)

#define DS2406_CH_INVALID   0x10

#define WP0_POS     0
#define WP1_POS     1
#define WP2_POS     2
#define WP3_POS     3
#define BM0_POS     4
#define BM1_POS     5
#define BM2_POS     6
#define BM3_POS     7

#define SRAM_CSS0_POS           0
#define SRAM_CSS1_POS           1
#define SRAM_CSS2_POS           2
#define SRAM_CSS3_POS           3
#define SRAM_CSS4_POS           4
#define SRAM_PIOA_FLOP_POS      5
#define SRAM_PIOB_FLOP_POS      6
#define SRAM_SUPP_IND           7


typedef struct ds2406_scratchpad_page0
{

    uint8_t eprom_byte[7];
    uint8_t sram_byte;
}ds2406_scratchpad_page0_t;

bool    ds2406_get_pio_states(uint8_t *dev_id, uint8_t *ch_a, uint8_t *ch_a_latch, uint8_t *ch_b, uint8_t *ch_b_latch, uint8_t clear_latches);
bool    ds2406_set_pio_states(uint8_t *dev_id, uint8_t pio_a_state, uint8_t pio_b_state);
void    ds2406_print_det_data(uint8_t *dev_id);

#endif // __DS2406_H__
