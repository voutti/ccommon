#include "timer.h"
#include "util.h"

// Note that accuracy of this timer module is +/- 1 seconds

static timer_str timers[MAX_TIMERS];
static uint8_t   timer_count = 0;
static struct DateTime *dt_ptr;

void timer_init(struct DateTime  *dt)
{

    // For now - just restart running timers
    for (uint8_t timer_id = 0; timer_id < MAX_TIMERS; timer_id++)
    {
        if (timers[timer_id].timer_state == TIMER_STATE_RUNNING)
        {
            timer_start(timer_id, timers[timer_id].duration_s);
        }
    }

    dt_ptr = dt;
}

/* --------------------------------------------------------------- */

uint8_t timer_create(uint8_t timer_type)
{
    if (timer_count >= MAX_TIMERS)
    {
        return TIMER_ID_INVALID;
    }
    timers[timer_count].timer_type = timer_type;
    timers[timer_count].timer_state = TIMER_STATE_STOPPED;
    timer_count++;

    return timer_count - 1;
}

/* --------------------------------------------------------------- */

app_ret_code_t timer_start(uint8_t timer_id, uint16_t delay_s)
{
    if (timer_id >= timer_count)
    {
        return APP_RET_ERR_INVALID_PARAM;
    }
    // Set new DateTime when timer expires
    timers[timer_id].duration_s = delay_s;
    timers[timer_id].trigger_dt = datetime_add_s(dt_ptr, delay_s);
    timers[timer_id].timer_state = TIMER_STATE_RUNNING;

    return APP_RET_SUCCESS;
}

/* --------------------------------------------------------------- */

app_ret_code_t timer_stop(uint8_t timer_id)
{
    if (timer_id >= timer_count)
    {
        return APP_RET_ERR_INVALID_PARAM;
    }
    timers[timer_count].timer_state = TIMER_STATE_STOPPED;

    return APP_RET_SUCCESS;
}

/* --------------------------------------------------------------- */

uint8_t timer_get_next_expired(void)
{
    static uint8_t  timer_to_check = 0;
    uint32_t        current_time_seconds;

    // Make sure we've got the current datetime
    datetime_get_current(dt_ptr);
    current_time_seconds = datetime_to_epoch_seconds(dt_ptr);

    for (uint8_t i = 0; i < timer_count; i++)
    {
        if ((timers[timer_to_check].timer_state == TIMER_STATE_RUNNING) &&
             datetime_to_epoch_seconds(&timers[timer_to_check].trigger_dt) <= current_time_seconds)
        {
            if (timers[timer_to_check].timer_type == TIMER_TYPE_ONE_SHOT)
            {
                timers[timer_to_check].timer_state = TIMER_STATE_STOPPED;
            }
            else
            {
                timer_start(timer_to_check, timers[timer_to_check].duration_s);
            }
            i = timer_to_check; // since we're exiting the loop anyway
            timer_to_check++;
            if (timer_to_check >= timer_count)
            {
                timer_to_check = 0;
            }
            return i;
        }
    }

    return TIMER_ID_INVALID;
}

/* --------------------------------------------------------------- */

