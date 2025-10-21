/*
 * datetime.c - Date / Time module for C64
 *
 * Uses C64 TOD to keep track of time, date, year
 * 
 * Copyright (c) 2025 Timo Voutilainen
 *
 *
 */

#include "datetime.h"
#include "util.h"
#include "c64/cia.h"

static const uint8_t    days_in_month[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
static const uint16_t   days_before_month[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
static uint8_t          prev_hr = 0xFF, prev_min = 0xFF, prev_sec = 0xFF;
static struct DateTime  current_dt = {12,0,0,0, 1,1,2025};

/* --------------------------------------------------------------- */
static uint8_t is_leap(uint16_t y)
{
#if 0
    // Quick test: if not divisible by 4, not leap
    if (y & 3) return 0;

    // Divisible by 4
    // Century check only needed every 100 years
    uint8_t century = y % 100;
    if (century != 0) return 1;

    // If divisible by 100, must also be divisible by 400
    // 400 = 4 × 100, so we already know it's divisible by 4
    return (y % 400 == 0);
#else
    // Valid for years 1901–2099
    return (y & 3) == 0;  // divisible by 4
#endif
}

/* --------------------------------------------------------------- */

static void datetime_tick(struct DateTime *dt)
{
    dt->day++;
    uint8_t dim = days_in_month[dt->month - 1];

    if (dt->month == 2 && is_leap(dt->year)) dim = 29;
    if (dt->day > dim)
    {
        dt->day = 1;
        dt->month++;
        if (dt->month > 12)
        {
            dt->month = 1;
            dt->year++;
        }
    }
}

/* --------------------------------------------------------------- */

uint32_t datetime_24hclock_to_tenths(uint8_t hr, uint8_t min, uint8_t sec, uint8_t tenth)
{
    return (((uint32_t)hr * 3600UL) +
            ((uint32_t)min * 60UL) +
            (uint32_t)sec) * 10UL + tenth;
}

/* --------------------------------------------------------------- */

static void datetime_get_24hclock_from_tod(uint8_t *hr, uint8_t *min, uint8_t *sec, uint8_t *tenth)
{
    uint8_t raw_hr = cia1.todh;              // contains AM/PM flag in bit 7
    uint8_t pm = (raw_hr & 0x80) ? 1 : 0;    // bit 7 = 1 → PM
    uint8_t hour12 = datetime_bcd_to_bin(raw_hr & 0x7F); // strip PM bit

    // Convert 12-hour → 24-hour
    uint8_t hour24 = hour12;
    if (hour12 == 12)
        hour24 = 0;               // 12 AM → 0 hours
    if (pm)
        hour24 += 12;             // add 12 hours for PM times

    *hr    = hour24;
    *min   = datetime_bcd_to_bin(cia1.todm);
    *sec   = datetime_bcd_to_bin(cia1.tods);
    *tenth = datetime_bcd_to_bin(cia1.todt);
}

/* --------------------------------------------------------------- */

void datetime_get_current(struct DateTime *dt)
{
    datetime_update();
    memcpy(dt, &current_dt, sizeof(struct DateTime));
}

/* --------------------------------------------------------------- */

void datetime_set(uint8_t day, uint8_t month, uint8_t year,
                  uint8_t hours, uint8_t minutes, uint8_t seconds)
{
    volatile uint8_t dummy_tenths;

    // --- Stop the TOD clock before writing ---
    // Clear bit 7 of CIA1 Control Register A ($DC0E = 56335)
    POKE(56335, PEEK(56335) & 0x7F);

    // --- Convert 24h → 12h + AM/PM flag ---
    uint8_t hour24 = hours;
    uint8_t hour12;
    uint8_t pm = 0;

    if (hour24 == 0) {
        hour12 = 12;  // 00:00–00:59 → 12 AM
        pm = 0;
    } else if (hour24 < 12) {
        hour12 = hour24; // 01:00–11:59 → AM
        pm = 0;
    } else if (hour24 == 12) {
        hour12 = 12; // 12:00–12:59 → PM
        pm = 1;
    } else {
        hour12 = hour24 - 12; // 13:00–23:59 → PM
        pm = 1;
    }

    // --- Convert to BCD and apply PM bit (bit 7) ---
    uint8_t todh = datetime_bin_to_bcd(hour12);
    if (pm)
        todh |= 0x80;

    // --- Write TOD registers in the correct order ---
    cia1.todh = todh;
    cia1.todm = datetime_bin_to_bcd(minutes);
    cia1.tods = datetime_bin_to_bcd(seconds);
    cia1.todt = 0;  // reset tenths of a second

    // --- Restart TOD clock ---
    dummy_tenths = PEEK(56328); // $DC08 (CIA1 TOD tenth register)

    prev_hr  = hours;
    prev_min = minutes;
    prev_sec = seconds;
}

/* --------------------------------------------------------------- */

void datetime_setbasictime(unsigned char lsb, unsigned char mid, unsigned char msb)
{
    /*
            PHA        ; save A
            PHP        ; save status
            TXA        ; copy X to A
            PHA        ; push X
            TYA        ; copy Y to A
            PHA        ; push Y
            
            lda %0     ; lsb to A
            tay        ; lsb to Y
            lda %1     ; mid to A
            tax        ; mid to X
            lda %3     ; msb to A 
            jsr $FFDB  ; Call SETTIM

            PLA        ; pull Y
            TAY
            PLA        ; pull X
            TAX
            PLP        ; restore status
            PLA        ; restore A  
    */
    __asm
        {
            PHA
            PHP
            TXA
            PHA
            TYA
            PHA
            
            lda lsb
            tay
            lda mid
            tax
            lda msb
            jsr $FFDB

            PLA
            TAY
            PLA
            TAX
            PLP
            PLA
        }
}

/* --------------------------------------------------------------- */

void datetime_update(void)
{
    uint8_t hr, min, sec, tenth;

    datetime_get_24hclock_from_tod(&hr, &min, &sec, &tenth);
    current_dt.hour = hr;
    current_dt.min = min;
    current_dt.sec = sec;
    current_dt.tenth = tenth;

    if ((hr < prev_hr) ||
        (hr == prev_hr && min < prev_min) ||
        (hr == prev_hr && min == prev_min && sec < prev_sec))
    {
        datetime_tick(&current_dt);
        prev_hr = hr;
        prev_min = min;
        prev_sec = sec;
    }
}

/* --------------------------------------------------------------- */

// Convert normal decimal numbers to binary coded decimal
uint8_t datetime_bin_to_bcd(uint8_t val)
{
#if 0
  return ( ((val/10) << 4) + (val % 10) );
#else
    uint8_t tens = 0;
    while (val >= 10) { val -= 10; tens++; }
    return (tens << 4) | val;
#endif
}

/* --------------------------------------------------------------- */

// Convert binary coded decimal to normal decimal numbers
uint8_t datetime_bcd_to_bin(uint8_t val)
{
#if 0
  return ( ((val >> 4) * 10) + (val % 16) );
#else
    uint8_t tens = val >> 4;
    uint8_t ones = val & 0x0F;
    return (tens << 3) + (tens << 1) + ones;
#endif
}

/* --------------------------------------------------------------- */
// Note, this is just a simple blocking sleep - testing !
void datetime_sleep_s(uint16_t sleep_s)
{
    uint8_t hr, min, sec, ten;
    datetime_get_24hclock_from_tod(&hr, &min, &sec, &ten);
 
    uint32_t start = datetime_24hclock_to_tenths(hr, min, sec, ten);
    uint32_t wait  = (uint32_t)sleep_s * 10UL;
    uint32_t target = (start + wait) % (24UL * 36000UL); // wrap after 24h

    while (1)
    {
        datetime_get_24hclock_from_tod(&hr, &min, &sec, &ten);
        uint32_t now = datetime_24hclock_to_tenths(hr, min, sec, ten);

        // check if we've reached/passed the target, considering wrap
        if (start <= target)
        {
            if (now >= target)
            {
                break;
            }
        }
        else
        {
            // wrapped over midnight
            if (now >= target && now < start)
            {
                break;
            }
        }
    }
}

/* --------------------------------------------------------------- */

uint32_t datetime_to_epoch_seconds(struct DateTime *dt)
{
    uint32_t days;
    uint16_t yoffs = dt->year - 1970;

    // days = 365*y + leap_days
    days = (uint32_t)yoffs * 365UL + ((yoffs + 1) >> 2);

    days += days_before_month[dt->month - 1];
    if (dt->month > 2 && is_leap(dt->year)) days++;
    days += dt->day - 1;

    // Build seconds efficiently
    uint32_t secs = days;
    secs *= 24;
    secs += dt->hour;
    secs *= 60;
    secs += dt->min;
    secs *= 60;
    secs += dt->sec;

    return secs;
}

/* --------------------------------------------------------------- */

void datetime_epoch_seconds_to_datetime(uint32_t seconds, struct DateTime *dt)
{
    // Split into days and remaining seconds
    uint16_t days = seconds / 86400UL;
    uint32_t rem  = seconds % 86400UL;

    // --- Time of day ---
    dt->hour = rem / 3600UL;
    rem     %= 3600UL;
    dt->min  = rem / 60UL;
    dt->sec  = rem % 60UL;
    dt->tenth = 0;

    // --- Date ---
    uint16_t y = 1970;
    uint16_t dy;
    while (1) {
        dy = is_leap(y) ? 366 : 365;
        if (days >= dy) days -= dy, y++;
        else break;
    }
    dt->year = y;

    uint8_t m = 1;
    for (;;) {
        uint8_t dim = days_in_month[m - 1];
        if (m == 2 && is_leap(y)) dim++;
        if (days >= dim) days -= dim, m++;
        else break;
    }
    dt->month = m;
    dt->day   = (uint8_t)days + 1;
}

/* --------------------------------------------------------------- */

struct DateTime datetime_add_s(struct DateTime *dt, uint16_t add_s)
{
    struct DateTime res;
    uint32_t t = datetime_to_epoch_seconds(dt);
    t += add_s;
    datetime_epoch_seconds_to_datetime(t, &res);

    return res;
}

/* --------------------------------------------------------------- */

int32_t datetime_diff_s(struct DateTime *a, struct DateTime *b)
{
    uint32_t sa = datetime_to_epoch_seconds(a);
    uint32_t sb = datetime_to_epoch_seconds(b);

    return (int32_t)(sa - sb);
}

/* --------------------------------------------------------------- */

struct DateTime *datetime_init(void)
{
    return &current_dt;
}

/* --------------------------------------------------------------- */