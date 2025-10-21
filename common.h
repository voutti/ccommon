#ifndef COMMON_HEADER__
#define COMMON_HEADER__

#include "stdint.h"

typedef enum
{
    APP_RET_SUCCESS             = 0x00,
    APP_RET_ERR_INVALID_PARAM   = 0x01,
    APP_RET_ERR_INVALID_STATE   = 0x02,
    APP_RET_ERR_NULL_PTR        = 0x03,
    APP_RET_ERR_COMMUNICATION   = 0x04,
    APP_RET_ERR_CONFIG          = 0x05,
    APP_RET_ERR_FILE_IO         = 0x06,
    APP_RET_ERR_TIMEOUT         = 0x07,
    APP_RET_ERR_OUT_OF_RANGE    = 0x08,
}app_ret_code_t;

#endif // COMMON_HEADER__