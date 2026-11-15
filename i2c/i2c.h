/*
 * i2c.h - I2C module for C64
 *
 * Copyright (c) 2025 Timo Voutilainen
 *
 *
 */

#ifndef I2C_HEADER__
#define I2C_HEADER__

#pragma compile("i2c.c")

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <ctype.h>

#include "common.h"
#include "util.h"


#define HIGH		    1
#define LOW			    0

#define WRITEBIT        0x00  /* In I2C Address byte */
#define READBIT         0x01  /* In I2C Address byte */
#define PURE_BYTE       0x02  /* Writer function knows that no R/W to be added */

#define USRPORT         0xDD01 /* 56577 */
#define USRPDIR         0xDD03 /* 56579, bit=1=Output */

#define CASPORT         0x01
#define CASPORTDIR      0x00
#define CAS_BIT_WRITE   3
#define CAS_BIT_SENSE   4
#define CAS_BIT_MOTOR   5

#if defined(I2C_CAS_SCL_WRITE) && defined(I2C_CAS_SDA_WRITE)
#error "Select only one cassette I2C pin assignment."
#endif
#if (defined(I2C_CAS_SCL_WRITE) || defined(I2C_CAS_SDA_WRITE)) && !defined(I2C_IN_CASSETTE_PORT)
#error "Cassette I2C pin selection requires I2C_IN_CASSETTE_PORT."
#endif

#ifdef I2C_IN_CASSETTE_PORT

#ifdef I2C_CAS_SDA_WRITE
#define SDA_PIN CAS_BIT_WRITE
#define SCL_PIN CAS_BIT_SENSE
#else
/* Keep the original assignment when neither selection macro is supplied. */
#define SDA_PIN CAS_BIT_SENSE
#define SCL_PIN CAS_BIT_WRITE
#endif

#define PORTREG	CASPORT
#define DIRREG 	CASPORTDIR

#else

#define PORTREG	USRPORT
#define DIRREG USRPDIR

#endif


void time_delay(void);
#if defined (I2C_IN_CASSETTE_PORT) || defined (USE_HARDCODED_I2C_PINS)
app_ret_code_t  init_i2c_bus(void);
#else
app_ret_code_t  init_i2c_bus(uint8_t sda_p, uint8_t scl_p);
#endif

// Low level API
void            i2c_write_start_bit(void);
app_ret_code_t  i2c_write_stop_bit(void);
void            i2c_write_master_ack(void);
void            i2c_write_master_nack(void);
void            i2c_bus_reset(void);
uint8_t         i2c_read_byte(void);
app_ret_code_t  i2c_wait_slave_sda_release(void);

// High level API
app_ret_code_t  i2c_update_register(uint8_t i2caddr, uint8_t reg, uint8_t himask, uint8_t lomask, uint8_t hibyte, uint8_t lobyte);
app_ret_code_t  i2c_write_a_byte(uint8_t bytetowrite, uint8_t rw_bit);
app_ret_code_t  i2c_read_register(uint8_t i2addr, uint8_t reg, uint8_t reg_size, uint8_t *bytes, bool skip_reg_write);
app_ret_code_t  i2c_write_register(uint8_t i2caddr, uint8_t reg, uint8_t reg_size, uint8_t *bytes);
app_ret_code_t  i2c_write_register_without_address(uint8_t i2caddr, uint8_t reg_size, uint8_t *bytes);

#ifdef SI4702
void i2c_reset_si4702(void);
#endif

#ifdef TEST_CODE
void i2c_pulse_test_scl(void);
void i2c_pulse_test_sda(void);
#endif

#endif // I2C_HEADER__
