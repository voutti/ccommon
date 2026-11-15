/*
 * i2c.c - I2C module for C64
 *
 * Copyright (c) 2025 Timo Voutilainen
 *
 *
 * Notes about using cassette port for I2C
 *  - Cassette port pins
 *  0             $0             D6510
 * 6510 On-Chip I/O DATA Direction Register (Default value = 47 = 0x2f)
 *
 * Bit 0: Direction of Bit 0 I/O on port at next address.  Default = 1 (output)
 * Bit 1: Direction of Bit 1 I/O on port at next address.  Default = 1 (output)
 * Bit 2: Direction of Bit 2 I/O on port at next address.  Default = 1 (output)
 * Bit 3: Direction of Bit 3 I/O on port at next address.  Default = 1 (output) - cassette write
 * Bit 4: Direction of Bit 4 I/O on port at next address.  Default = 0 (input) - cassette sense
 * Bit 5: Direction of Bit 5 I/O on port at next address.  Default = 1 (output) - cassette motor
 * Bit 6: Direction of Bit 6 I/O on port at next address.  Not used.
 * Bit 7: Direction of Bit 7 I/O on port at next address.  Not used.
 *
 * 1             $1             R6510
 *
 * Bit 0: LORAM signal.  Selects ROM or RAM at 40960 ($A000).  1=BASIC, 0=RAM
 * Bit 1: HIRAM signal.  Selects ROM or RAM at 57344 ($E000).  1=Kernal, 0=RAM
 * Bit 2: CHAREN signal.  Selects character ROM or I/O devices.  1=I/O, 0=ROM
 * Bit 3: Cassette Data Output line.
 * Bit 4: Cassette Switch Sense.  Reads 0 if a button is pressed, 1 if not.
 * Bit 5: Cassette Motor Switch Control.  A 1 turns the motor on, 0 turns it off.
 * Bits 6-7: Not connected--no function presently defined.
 *
 * Cassette cable color coding
 * - Black = GND
 * - Green = 5V
 * - White = Read
 * - Brown = Write
 * - Red = Motor
 * - Blue = Sense
 *
 * Cassette port C64 side male connector pinout
 * The opponent contacts are connected with each other, A with 1, B with 2, and so on
 *
 * 1 2  3 4 5 6
 * - -  - - - -
 * A B  C D E F
 *
 * A-1  GND Ground
 * B-2  + 5V    5 Volt DC
 * C-3  MOTOR   Motor Control, approx. 6 Volt power supply of the motor
 * D-4  READ    Data Input, read data from datasette
 * E-5  WRITE   Data Output, write data to datasette (Used for I2C CLK)
 * F-6  SENSE   Detection, if one of the keys PLAY, RECORD, F.FWD or REW is pressed (Used for I2C DAT)
 */


#include "i2c.h"
#include "common.h"

//#define I2C_DEBUG	1
//#define USE_HARDCODED_I2C_PINS

#ifdef I2C_DEBUG
#include "c64/vic.h"
#endif

static volatile uint8_t sda = 0;
static volatile uint8_t scl = 0;

#if !defined (USE_HARDCODED_I2C_PINS) && !defined (I2C_IN_CASSETTE_PORT)
    static uint8_t sda_pin;
    static uint8_t scl_pin;
    static uint8_t sda_high;
    static uint8_t scl_high;
    static uint8_t sda_mask;
    static uint8_t scl_mask;
    static uint8_t both_outputs;
    static uint8_t sda_input_scl_out;
    static uint8_t sda_output_scl_input;

    #define SDA_HIGH        (sda_high)
    #define SCL_HIGH        (scl_high)
    #define SDA_MASK        (sda_mask)
    #define SCL_MASK        (scl_mask)
    #define ALL_HIGH        (sda_high | scl_high)
    #define BOTH_OUTPUTS    (both_outputs)
    #define SDA_IN_SCL_OUT  (sda_input_scl_out)
    #define SDA_OUT_SCL_IN  (sda_output_scl_input)
#else
    // All is hard coded
    #define SDA_HIGH        (1 << SDA_PIN)
    #define SCL_HIGH        (1 << SCL_PIN)
    #define SDA_MASK        SDA_HIGH
    #define SCL_MASK        SCL_HIGH
    #define RESET_MASK      RESET_HIGH
    #if defined (I2C_IN_CASSETTE_PORT)
        #define BOTH_OUTPUTS	(SDA_HIGH | SCL_HIGH | 7)
        #define SDA_IN_SCL_OUT  (SCL_HIGH | 7)
        #define SDA_OUT_SCL_IN  (SDA_HIGH | 7)
        #define ALL_HIGH        (SDA_HIGH | SCL_HIGH | 7)
    #elif defined (SI4702)
        #define RESET_HIGH      (1 << RESET_PIN)
        #define BOTH_OUTPUTS    (SDA_HIGH | SCL_HIGH | RESET_HIGH)
        #define ALL_HIGH        (SDA_HIGH | SCL_HIGH | RESET_HIGH)
        #define SDA_IN_SCL_OUT  (SCL_HIGH | RESET_HIGH)
        #define SDA_OUT_SCL_IN  (SDA_HIGH | RESET_HIGH)
    #else
        #define BOTH_OUTPUTS    (SDA_HIGH | SCL_HIGH)
        #define ALL_HIGH        (SDA_HIGH | SCL_HIGH)
        #define SDA_IN_SCL_OUT  (SCL_HIGH)
        #define SDA_OUT_SCL_IN  (SDA_HIGH)
    #endif
#endif

#ifndef I2C_IN_CASSETTE_PORT
#if defined (USE_HARDCODED_I2C_PINS)
    // SDA_PIN and SCL_PIN are given in build.sh
    #ifdef SI4702
        #define RESET_PIN 2 // PB2
    #endif //SI4702
#else
    #define SDA_PIN (sda_pin)
    #define SCL_PIN (scl_pin)
    #ifdef SI4702
        #define RESET_PIN (reset_pin)
    #endif //SI4702
#endif
#endif

#define SLAVE_ACK_WAIT_TIME 50 /* How long we wait if the slave acks the address*/
//#define CLOCK_STRETCHING_SUPPORTED

#define I2CDELAY time_delay();
//#define I2CDELAY

#if defined (SI4702)
    #define BOTH_INPUTS         (0x00 | RESET_HIGH) // Reset pin always output
#else
    #define BOTH_INPUTS         0x00
#endif
#define READ_SDA            ((PEEK(PORTREG) & SDA_MASK) >> SDA_PIN)
#define READ_SCL            ((PEEK(PORTREG) & SCL_MASK) >> SCL_PIN)

#ifdef I2C_IN_CASSETTE_PORT
    #define SET_SDA(x)                                      \
        do {                                                    \
            sda = (x);                                          \
            *(volatile char*)PORTREG =                          \
                ((*(volatile char*)PORTREG & 0xE7) | sda | scl); \
        } while (0)

    #define SET_SCL(x)                                      \
        do {                                                    \
            scl = (x);                                          \
            *(volatile char*)PORTREG =                          \
                ((*(volatile char*)PORTREG & 0xE7) | sda | scl); \
        } while (0)
    #define SET_SDA_AND_SCL(x, y)                           \
        do {                                                    \
            sda = (x);                                          \
            scl = (y);                                          \
            *(volatile char*)PORTREG =                          \
                ((*(volatile char*)PORTREG & 0xE7) | sda | scl); \
        } while (0)
    #define SET_BOTH_INPUTS (*(volatile char*)DIRREG &= 0xE7);
    #define SET_BOTH_OUTPUTS (*(volatile char*)DIRREG |= 0x18);
#else // User port
    #if defined (SI4702)
        #define SET_SDA(x)          {       \
                                    sda = (x); \
                                         *(char*) PORTREG = (sda|scl|RESET_HIGH); }
        #define SET_SCL(x)          {       \
                                    scl = (x); \
                                         *(char*) PORTREG = (sda|scl|RESET_HIGH); }
        #define SET_SDA_AND_SCL(x, y)  {       \
                                    sda = (x); \
                                    scl = (y); \
                                    *(char*) PORTREG = (sda|scl|RESET_HIGH); }
    #else
        #define SET_SDA(x)          {       \
                                    sda = (x); \
                                         *(char*) PORTREG = (sda|scl); }
        #define SET_SCL(x)          {       \
                                    scl = (x); \
                                         *(char*) PORTREG = (sda|scl); }
        #define SET_SDA_AND_SCL(x, y)  {       \
                                    sda = (x); \
                                    scl = (y); \
                                    *(char*) PORTREG = (sda|scl); }
    #endif
    #define SET_BOTH_INPUTS *(char*) DIRREG = BOTH_INPUTS;// | 0x03; //TODO : this sets all pins as inputs, perhaps just the needed ones(?)
    #define SET_BOTH_OUTPUTS *(char*) DIRREG = BOTH_OUTPUTS;

#endif

#ifdef I2C_SHARED_PORT
/* Only the bus pins belong to this driver; in particular, preserve $00 bits 0-2. */
#ifdef SI4702
#define I2C_OWNED_PINS (SDA_HIGH | SCL_HIGH | RESET_HIGH)
#else
#define I2C_OWNED_PINS (SDA_HIGH | SCL_HIGH)
#endif
#define SET_DIRECTION(value) \
    POKE(DIRREG, (PEEK(DIRREG) & ~I2C_OWNED_PINS) | ((value) & I2C_OWNED_PINS))
#undef SET_SDA
#undef SET_SCL
#undef SET_SDA_AND_SCL
#undef SET_BOTH_INPUTS
#undef SET_BOTH_OUTPUTS
#define SET_SDA_AND_SCL(x, y) do { \
    sda = (x); \
    scl = (y); \
    POKE(PORTREG, (PEEK(PORTREG) & ~(SDA_HIGH | SCL_HIGH)) | sda | scl); \
} while (0)
#define SET_SDA(x) SET_SDA_AND_SCL(x, scl)
#define SET_SCL(x) SET_SDA_AND_SCL(sda, x)
#define SET_BOTH_INPUTS SET_DIRECTION(BOTH_INPUTS);
#define SET_BOTH_OUTPUTS SET_DIRECTION(BOTH_OUTPUTS);
#else
#define SET_DIRECTION(value) POKE(DIRREG, value)
#endif

#if defined(I2C_NO_STDIO) && defined(I2C_DEBUG)
#error "I2C_DEBUG requires stdio; disable it when using I2C_NO_STDIO."
#endif


#ifdef I2C_DEBUG
static uint8_t start_bit_color = VCOL_MED_GREY;
static uint8_t stop_bit_color = VCOL_MED_GREY;
static uint8_t master_ack_color = VCOL_GREEN;
static uint8_t master_nack_color = VCOL_LT_GREEN;
static uint8_t slave_ack_color = VCOL_ORANGE;
//static uint8_t slave_nack_color = VCOL_LT_RED;
static uint8_t write_color = VCOL_WHITE;
static uint8_t read_color = VCOL_YELLOW;
static uint8_t original_color = VCOL_LT_BLUE;
static uint8_t error_color = VCOL_LT_RED;

#endif

/* --------------------------------------------------------------- */

/* This one checks if all is ok to start and initializes globals */
#if defined (I2C_IN_CASSETTE_PORT) || defined (USE_HARDCODED_I2C_PINS)
app_ret_code_t init_i2c_bus(void)
{
    app_ret_code_t status = APP_RET_SUCCESS;
    uint8_t st2;

    SET_BOTH_INPUTS; // Hack to prevent SCL pulse at init
    SET_SDA_AND_SCL(SDA_HIGH, SCL_HIGH);

    SET_BOTH_OUTPUTS;
    I2CDELAY
    SET_BOTH_INPUTS;

    st2 = PEEK(PORTREG);

#if 0
    printf("SDA-PIN:0x%02X, SCL-PIN:0x%02X, BOTH-OUTPUTS:0x%02X, SDA-IN_SCL-OUT:0x%02X, SDA-OUT-SCL-IN:0x%02X, SDA-MASK:0x%02X, SCL-MASK:0x%02X, READ-SDA::0x%02X, READ-SCL:0x%02X",
        SDA_PIN, SCL_PIN, BOTH_OUTPUTS, SDA_IN_SCL_OUT, SDA_OUT_SCL_IN, SDA_MASK, SCL_MASK, READ_SDA, READ_SCL);
#endif

    if (!(st2 & SDA_HIGH))
    {
#ifndef I2C_NO_STDIO
        printf("sda pin (%d) pulled down!\r", SDA_PIN);
#endif
        status = APP_RET_ERR_COMMUNICATION;
    }
    else if (!(st2 & SCL_HIGH))
    {
#ifndef I2C_NO_STDIO
        printf("scl pin (%d) pulled down!\r", SCL_PIN);
#endif
        status = APP_RET_ERR_COMMUNICATION;
    }

    SET_BOTH_OUTPUTS;
    //SET_SDA(SDA_HIGH);
    //SET_SCL(SCL_HIGH);

#if 0
    //Send stop just in case...
    st2 = i2c_write_stop_bit();
    if (status == APP_RET_SUCCESS)
    {
        status = st2;
    }
#endif

    return (status);
}

#else // USER PORT

/* --------------------------------------------------------------- */

app_ret_code_t init_i2c_bus(uint8_t sda_p, uint8_t scl_p)
    {
    app_ret_code_t status = APP_RET_SUCCESS;
    uint8_t st2;

    if ((sda_p == scl_p) ||
            sda_p > 7 ||
            scl_p > 7)
    {
#ifndef I2C_NO_STDIO
        printf("illegal pin config!\r");
#endif
        return APP_RET_ERR_CONFIG;
    }
    // Initialize variables

    SDA_PIN = sda_p;
    SCL_PIN = scl_p;

    SDA_HIGH = 1 << SDA_PIN;
    SCL_HIGH = 1 << SCL_PIN;
    sda = SDA_HIGH;
    scl = SCL_HIGH;

    BOTH_OUTPUTS = SDA_HIGH | SCL_HIGH;
    SDA_IN_SCL_OUT = SCL_HIGH;
    SDA_OUT_SCL_IN = SDA_HIGH;
    SDA_MASK = SDA_HIGH;
    SCL_MASK = SCL_HIGH;

#if 0
    printf("SDA-PIN:0x%02X, SCL-PIN:0x%02X, BOTH-OUTPUTS:0x%02X, SDA-IN_SCL-OUT:0x%02X, SDA-OUT-SCL-IN:0x%02X, SDA-MASK:0x%02X, SCL-MASK:0x%02X, READ-SDA::0x%02X, READ-SCL:0x%02X",
        SDA_PIN, SCL_PIN, BOTH_OUTPUTS, SDA_IN_SCL_OUT, SDA_OUT_SCL_IN, SDA_MASK, SCL_MASK, READ_SDA, READ_SCL);
#endif

    SET_BOTH_INPUTS; // Hack to prevent SCL pulse at init
    SET_SDA_AND_SCL(SDA_HIGH, SCL_HIGH);
    SET_BOTH_OUTPUTS;
    I2CDELAY
    SET_BOTH_INPUTS;

    st2 = PEEK(PORTREG);

    if (!(st2 & SDA_HIGH))
    {
#ifndef I2C_NO_STDIO
        printf("sda pin (%d) pulled down!\r", SDA_PIN);
#endif
        status = APP_RET_ERR_COMMUNICATION;
    }
    else if (!(st2 & SCL_HIGH))
    {
#ifndef I2C_NO_STDIO
        printf("scl pin (%d) pulled down!\r", SCL_PIN);
#endif
        status = APP_RET_ERR_COMMUNICATION;
    }

    SET_BOTH_OUTPUTS;
    //SET_SDA(SDA_HIGH);
    //SET_SCL(SCL_HIGH);

#if 0
    //Send stop just in case...
    st2 = i2c_write_stop_bit();
    if (status == APP_RET_SUCCESS)
    {
        status = st2;
    }
#endif

    return status;
    }
#endif

/* --------------------------------------------------------------- */

void time_delay(void)
{
	__asm {
        NOP
        NOP
        NOP
        NOP
        NOP
    };
}

/* --------------------------------------------------------------- */

void i2c_write_start_bit(void)
{
#ifdef I2C_DEBUG
    textcolor(start_bit_color);
    printf("s");
    textcolor(original_color);
#endif

    SET_BOTH_OUTPUTS;
    SET_SDA_AND_SCL(SDA_HIGH, SCL_HIGH);
    I2CDELAY
    SET_SDA(LOW);   /* First pull down SDA while SCL is still high */
    I2CDELAY /* Then pull down SCL also  */
    SET_SCL(LOW);
}

/* --------------------------------------------------------------- */

app_ret_code_t i2c_wait_slave_sda_release(void)
{
    uint8_t             backup_dir_state = PEEK(DIRREG);
    volatile uint16_t   retries = 0;

    // Slave should release the SDA first
    SET_DIRECTION(SDA_IN_SCL_OUT);
    
    while ((READ_SDA == 0) && (retries++ < 50000));

    SET_DIRECTION(backup_dir_state);
    if (retries >= 50000)
    {
        return APP_RET_ERR_TIMEOUT;
    }
    return APP_RET_SUCCESS;
}

/* --------------------------------------------------------------- */

app_ret_code_t i2c_write_stop_bit(void)
{
#ifdef I2C_DEBUG
    textcolor(stop_bit_color);
    printf("p\r");
    textcolor(original_color);
#endif

    SET_BOTH_OUTPUTS;
	SET_SDA(LOW);
    I2CDELAY
    SET_SCL(SCL_HIGH);
    I2CDELAY
    SET_SDA(SDA_HIGH);
    I2CDELAY

    //*(char*) DIRREG = SDA_IN_SCL_OUT;
    SET_DIRECTION(SDA_IN_SCL_OUT);

    /* See if SDA really went up or if slave keeps SDA low ... (Error)  */
    if (READ_SDA == 0)
    {
        return (APP_RET_ERR_COMMUNICATION);
    }
    return (APP_RET_SUCCESS);
}

/* --------------------------------------------------------------- */

void i2c_write_master_ack(void)
{
#ifdef I2C_DEBUG
    textcolor(master_ack_color);
    printf("m");
    textcolor(original_color);
#endif

    // Ack by pulsing a low SDA state
    SET_BOTH_OUTPUTS;
	SET_SDA(LOW);
    SET_SCL(SCL_HIGH);
    I2CDELAY
    SET_SCL(LOW);
    // Notice that both SDA and SCL are left low !!!
}

/* --------------------------------------------------------------- */

void i2c_write_master_nack(void)
{
#ifdef I2C_DEBUG
    textcolor(master_nack_color);
    printf("n");
    textcolor(original_color);
#endif

	SET_BOTH_OUTPUTS;
	SET_SDA(SDA_HIGH);
    SET_SCL(SCL_HIGH);
    I2CDELAY
    SET_SCL(LOW);
    I2CDELAY
    SET_SDA(LOW);
    //Notice that both SDA and SCL are left low !!!
}

/* --------------------------------------------------------------- */

uint8_t i2c_read_byte(void)
{
    uint8_t read_byte = 0;
    uint8_t bitcount = 8;

    SET_DIRECTION(SDA_IN_SCL_OUT);

    I2CDELAY
    for (; bitcount > 0; bitcount--)
    {
        SET_SCL(SCL_HIGH);
        I2CDELAY
        read_byte |= READ_SDA;

        if (bitcount > 1 )
        {
            read_byte = read_byte << 1;
        }

        SET_SCL(LOW);
        I2CDELAY
    }
#ifdef I2C_DEBUG
    textcolor(read_color);
    printf("%02x", read_byte);
    textcolor(original_color);
#endif
    return (read_byte);
}

/* --------------------------------------------------------------- */

app_ret_code_t i2c_write_a_byte(uint8_t bytetowrite, uint8_t rw_bit)
{
    /*
    0000000 0 General Call
    0000000 1 Start Byte
    0000001 X CBUS Addresses
    0000010 X Reserved for Different Bus Formats
    0000011 X Reserved for future purposes
    00001XX X High-Speed Master Code
    11110XX X 10-bit Slave Addressing
    11111XX X Reserved for future purposes

    ==> Address is 7-bits long. List of reserved addresses:
    0,1,2,3,4,5,6,7,0x78,0x79,0x7A,0x7B,0x7C,0x7D,0x7E,0x7F
    */
    uint8_t wait_time = SLAVE_ACK_WAIT_TIME;
    uint8_t bitcount = 8;

#ifdef I2C_DEBUG
    textcolor(write_color);
    printf("%02x", bytetowrite);
    if (rw_bit <= READBIT)
    {
        printf("%s", rw_bit == 0 ? "w" : "r");
    }
    textcolor(original_color);
#endif

    SET_BOTH_OUTPUTS;

    /* If this function should write an address then R/W bit needs to be added,
    otherwise do not shift and no r/w bit to be added */
    if (rw_bit <= READBIT) /* READBIT(1) or WRITEBIT(0) */
    {
        bytetowrite = bytetowrite << 1;
        bytetowrite = bytetowrite | rw_bit;
    }

    for (; bitcount > 0; --bitcount)          /* Until all 8 bits have been written */
    {
        if (bytetowrite & 128)   /* IF MSB is 1 then write 1 to bus ...*/
        {
            SET_SDA(SDA_HIGH);
        }
        else
        {
            SET_SDA(LOW);  /* ... otherwise write 0     */
        }

        I2CDELAY
        SET_SCL(SCL_HIGH);
        I2CDELAY
        SET_SCL(LOW);
        I2CDELAY
        bytetowrite = bytetowrite << 1;
    }
    SET_DIRECTION(SDA_IN_SCL_OUT);
    SET_SDA(SDA_HIGH);
    SET_SCL(SCL_HIGH);
    // Some chips behave strange and pull the SDA low (slave ack already before the clock is up)
#ifdef I2C_ALWAYS_ASSUME_SLAVE_ACK
        goto slave_ack_received;
#endif // I2C_ALWAYS_ASSUME_SLAVE_ACK

    while ( (READ_SDA == 1) && (wait_time > 1) )
    {
        --wait_time;   /* Slave should acknowledge here = pull down the SDA */
        I2CDELAY
    }

    if (wait_time <= 1)
    {
        /* Error situation */
#ifdef I2C_DEBUG
        textcolor(error_color);
        printf("e");
        textcolor(original_color);
#endif
        return (APP_RET_ERR_COMMUNICATION);
    }
    else
    {
#ifdef I2C_ALWAYS_ASSUME_SLAVE_ACK

slave_ack_received:
#endif // I2C_ALWAYS_ASSUME_SLAVE_ACK

#ifdef I2C_DEBUG
        textcolor(slave_ack_color);
        printf("a");
        textcolor(original_color);
#endif
        SET_SCL(LOW);
        SET_SDA(SDA_HIGH);
        SET_BOTH_OUTPUTS;

        return (APP_RET_SUCCESS);
    }
}

/* --------------------------------------------------------------- */

app_ret_code_t i2c_read_register(uint8_t i2addr, uint8_t reg, uint8_t reg_size, uint8_t *bytes, bool skip_reg_write)
{
    app_ret_code_t status = APP_RET_SUCCESS;

	i2c_write_start_bit();
	if (skip_reg_write == false)
	{
        // Some devices support sequential read with pre defined first address

        status = i2c_write_a_byte(i2addr, WRITEBIT); //Address and write -bit
        if (status != APP_RET_SUCCESS)
        {
            i2c_write_stop_bit();
            return status;
        }
	    status = i2c_write_a_byte(reg, PURE_BYTE);
        if (status != APP_RET_SUCCESS)
        {
            i2c_write_stop_bit();
            return status;
        }
	    i2c_write_start_bit();
	}
	status = i2c_write_a_byte(i2addr, READBIT); //Address and read -bit
    if (status != APP_RET_SUCCESS)
    {
        i2c_write_stop_bit();
        return status;
    }
	while(reg_size)
	{
		*bytes = i2c_read_byte();
		reg_size--;
		if (reg_size == 0)
        {
			break;
        }
		bytes++;
		i2c_write_master_ack();
	    I2CDELAY
	    SET_SDA(SDA_HIGH);
#ifdef CLOCK_STRETCHING_SUPPORTED // This is not working, yet
	    SET_DIRECTION(SDA_OUT_SCL_IN);
	    //printf("SCL:%d\r", READ_SCL);
	    while (READ_SCL == 0)
	    {
	        /*TODO: This might hang*/
	    }
	    SET_BOTH_OUTPUTS;
#endif
	}
    i2c_write_master_nack();
    if (i2c_write_stop_bit() != APP_RET_SUCCESS)   /* And finally Stop */
    {
#ifdef I2C_DEBUG
	printf("i2c_read_register:write_stop failed!\r");
#endif
    	return APP_RET_ERR_COMMUNICATION;
    }

    return APP_RET_SUCCESS;
}

/* --------------------------------------------------------------- */

app_ret_code_t i2c_write_register(uint8_t i2caddr, uint8_t reg, uint8_t reg_size, uint8_t *bytes)
{
	app_ret_code_t status;
    app_ret_code_t stop_status;

	i2c_write_start_bit();
	status = i2c_write_a_byte(i2caddr, WRITEBIT); //Address and write -bit
    if (status != APP_RET_SUCCESS)
        goto stop;
    status = i2c_write_a_byte(reg, PURE_BYTE);
    if (status != APP_RET_SUCCESS)
        goto stop;
	for(; reg_size > 0; --reg_size)
	{
		status = i2c_write_a_byte(*bytes, PURE_BYTE);
        if (status != APP_RET_SUCCESS)
            break;
		++bytes;
	}

stop:
    stop_status = i2c_write_stop_bit();
    if (status != APP_RET_SUCCESS)
        return status;
	return stop_status;
}

/* --------------------------------------------------------------- */

app_ret_code_t i2c_write_register_without_address(uint8_t i2caddr, uint8_t reg_size, uint8_t *bytes)
{
    app_ret_code_t status;

    i2c_write_start_bit();
    status = i2c_write_a_byte(i2caddr, WRITEBIT); //Address and write -bit
    for(; reg_size > 0; --reg_size)
    {
        status |= i2c_write_a_byte(*bytes, PURE_BYTE);
        ++bytes;
    }

    i2c_write_stop_bit();
    return status;
}

/* --------------------------------------------------------------- */

app_ret_code_t i2c_update_register(uint8_t i2caddr, uint8_t reg, uint8_t himask, uint8_t lomask, uint8_t hibyte, uint8_t lobyte)
{
	uint8_t bytes[2];
    app_ret_code_t status;

	// First read the current state of the register
    status = i2c_read_register(i2caddr, reg, 2, bytes, 0);
	if (status == APP_RET_SUCCESS)
	{
#ifdef I2C_DEBUG
		printf("upd_reg/read:reg=0x%x,hi=0x%x,lo=0x%x\r", reg, bytes[0], bytes[1]);
#endif
		// Apply data via masks
		bytes[0] = hibyte | (bytes[0] & ~himask);
		bytes[1] = lobyte | (bytes[1] & ~lomask);

		// Write updated register contents back to chip
#ifdef I2C_DEBUG
		printf("upd_reg/write:reg=0x%x,hi=0x%x,lo=0x%x\r", reg, bytes[0], bytes[1]);
#endif
		return i2c_write_register(i2caddr, reg, 2, bytes);
    }
	return status;
}

/* --------------------------------------------------------------- */

app_ret_code_t i2c_update_register_uint8_t(uint8_t i2caddr, uint8_t reg, uint8_t mask, uint8_t byte)
{
	uint8_t bytes;
    app_ret_code_t status;

	// First read the current state of the register
    status = i2c_read_register(i2caddr, reg, 1, &bytes, 0);
	if (status == APP_RET_SUCCESS)
	{
		// Apply data via mask
		byte |= bytes & ~mask;
		// Write updated register contents back to chip
		return i2c_write_register(i2caddr, reg, 1, &byte);
    }
	else return status;
}

/* --------------------------------------------------------------- */

void i2c_bus_reset(void)
{
    //uint8_t cycles_to_clock = 9;
    SET_DIRECTION(SDA_IN_SCL_OUT);
    //while ((READ_SDA == LOW) && cycles_to_clock--)
    {
        I2CDELAY;
        SET_SCL(0);
        I2CDELAY;
        SET_SCL(1);
    }
    i2c_write_stop_bit();
}

// Special reset handling for si4702
#ifdef SI4702

#define SI4702_INIT_DELAY_COUNT 10000
//#define SI4702_INIT_DELAY_COUNT 100

/* --------------------------------------------------------------- */

void i2c_reset_si4702(void)
{
    u16 idx = 10000;

    SET_BOTH_INPUTS;
    SET_SDA(LOW);
    SET_SDA_AND_SCL(SDA_HIGH, SCL_HIGH);
    SET_DIRECTION(BOTH_OUTPUTS); // All outputs - including reset


    *(char*) PORTREG = 0 | (1 << SCL_PIN);  // RESET LOW, SDA LOW, SCL HIGH
    time_delay_by_count(10000);

    SET_SDA_AND_SCL(LOW, SCL_HIGH); // RESET - HIGH - KEEP SDA still LOW
    time_delay_by_count(10000);

    SET_SDA_AND_SCL(SDA_HIGH, SCL_HIGH); // Finally both SDA, SCL HIGH (and also reset)
    time_delay_by_count(10000);

}
#endif //SI4702

/* --------------------------------------------------------------- */

#ifdef TEST_CODE
void i2c_pulse_test_scl(void)
{
	u16 pulse_count = 1000;
#if !defined (__PLUS4__) || defined (I2C_IN_CASSETTE_PORT)
    SET_BOTH_OUTPUTS;
#endif
    while(--pulse_count)
    {
        SET_SCL(LOW);
        I2CDELAY;
        SET_SCL(SCL_HIGH);
        I2CDELAY;
    }
}

/* --------------------------------------------------------------- */

void i2c_pulse_test_sda(void)
{
	u16 pulse_count = 1000;
#if !defined (__PLUS4__) || defined (I2C_IN_CASSETTE_PORT)
    SET_BOTH_OUTPUTS;
#endif
    while(--pulse_count)
    {
        SET_SDA(LOW);
        I2CDELAY;
        SET_SDA(SDA_HIGH);
        I2CDELAY;
    }
}
#endif // TEST_CODE
