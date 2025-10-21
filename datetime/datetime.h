/*
 * datetime.h - calendar module for C64
 *
 * Copyright (c) 2025 Timo Voutilainen
 *
 *
 */

#ifndef DATETIME_HEADER__
#define DATETIME_HEADER__

#pragma compile("datetime.c")

#include "common.h"

struct DateTime
{
    uint8_t     hour, min, sec, tenth;
    uint8_t     day, month;
    uint16_t    year;
};

struct DateTime *datetime_init(void); 
void            datetime_update(void);
uint8_t         datetime_bin_to_bcd(uint8_t val);
uint8_t         datetime_bcd_to_bin(uint8_t val);
void            datetime_get_current(struct DateTime *dt);
//void            datetime_set(const struct DateTime *new_dt);
void            datetime_set(uint8_t day, uint8_t month, uint8_t year, uint8_t hours, uint8_t minutes, uint8_t seconds);
void            datetime_setbasictime(unsigned char lsb, unsigned char mid, unsigned char msb);
void            datetime_sleep_s(uint16_t sleep_s);
void            datetime_epoch_seconds_to_datetime(uint32_t seconds, struct DateTime *dt);
uint32_t        datetime_to_epoch_seconds(struct DateTime *dt);
uint32_t        datetime_24hclock_to_tenths(uint8_t hr, uint8_t min, uint8_t sec, uint8_t tenth);
struct DateTime datetime_add_s(struct DateTime *dt, uint16_t add_s);
int32_t         datetime_diff_s(struct DateTime *a, struct DateTime *b);

#endif //DATETIME_HEADER__
