/*
 * timer.h - timer module for C64
 *
 * Copyright (c) 2025 Timo Voutilainen
 *
 *
 */

#ifndef TIMER_HEADER__
#define TIMER_HEADER__

#include "datetime.h"

#pragma compile("timer.c")

#define TIMER_ID_INVALID 0xFF

typedef enum timer_type
{
    TIMER_TYPE_ONE_SHOT = 0,
    TIMER_TYPE_CONTINUOUS,
}timer_type_t;

typedef enum timer_state
{
    TIMER_STATE_STOPPED = 0,
    TIMER_STATE_RUNNING,
}timer_state_t;

typedef struct timer_str
{
    struct DateTime trigger_dt;
    uint16_t        duration_s;
    timer_type_t    timer_type;
    timer_state_t   timer_state;
}timer_str;

void            timer_init(struct DateTime  *dt);
uint8_t         timer_create(uint8_t timer_type);
app_ret_code_t  timer_start(uint8_t timer_id, uint16_t delay_s);
app_ret_code_t  timer_stop(uint8_t timer_id);
uint8_t         timer_get_next_expired(void);

#endif //TIMER_HEADER__
