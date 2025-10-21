#ifndef __DS2423_H__
#define __DS2423_H__

#pragma compile("ds2423.c")

#define DS2423_CMD_READ_MEM                 0xF0
#define DS2423_CMD_READ_MEM_AND_COUNTER     0xA5

#define DS2423_FAMILY_CODE                  0x1D

bool ds2423_read_mem_and_counter(uint8_t *dev_id, uint32_t *counter_val, uint8_t page_addr_lo, uint8_t page_addr_hi, uint8_t *read_mem);

#endif // __DS2423_H__
