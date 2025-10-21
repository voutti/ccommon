
#ifndef __DS2482_H__
#define __DS2482_H__

#pragma compile("ds2482.c")

#include <stdio.h>
#include <string.h>
#include <conio.h>
#include <ctype.h>
#include "i2c.h"

#define ONEWIRE_DEVID_LEN   8

#define MODE_STANDARD       0x00
#define MODE_OVERDRIVE      0x01

#define MODE_STRONG         0x01

/* Commands*/
#define CMD_MATCH           0x55
#define CMD_READ_ROM        0x33
#define CMD_SEARCH_ROM      0xF0
#define CMD_SKIP_ROM        0xCC

typedef void (*detfunc_ptr)(uint8_t *dev_id);

bool    DS2482_detect(uint8_t addr);
bool    DS2482_reset(void);
bool    DS2482_write_config(uint8_t config);
bool    OWReset(void);
uint8_t OWReadBit(void);
void    OWWriteBit(uint8_t sendbit);
uint8_t OWTouchBit(uint8_t sendbit);
void    OWWriteByte(uint8_t sendbyte);
uint8_t OWReadByte(void);
void    OWBlock(uint8_t *tran_buf, uint8_t tran_len);
uint8_t OWTouchByte(uint8_t sendbyte);
void    OWTargetSetup(uint8_t family_code);
void    OWFamilySkipSetup(void);
bool    OWVerify(void);
bool    OWFirst(void);
bool    OWNext(void);
bool    OWSearch(void);
uint8_t DS2482_search_triplet(uint8_t search_direction);
uint8_t OWSpeed(uint8_t new_speed);
uint8_t OWLevel(uint8_t new_level);
uint8_t OWReadBitPower(uint8_t applyPowerResponse);
bool    OWWriteBytePower(uint8_t sendbyte);
bool    OWSelectDevice(uint8_t *dev_id);

#endif //__DS2482_H__
