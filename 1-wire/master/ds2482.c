// For more information - check https://www.analog.com/en/resources/technical-articles/how-to-use-the-ds2482-isup2c-1wirereg-master.html


#include "ds2482.h"


#define CONFIG_APU                  0x01
#define POLL_LIMIT                  100

#define I2C_STATUS_REG              0xF0
#define I2C_READ_DATA_REG           0xE1
#define I2C_CFG_REG                 0xC3
//#define I2C_CHANNEL_REG           0xD2    /* DS2482-800 only */

#define DS2482_CMD_RESET            0xF0    /* No param */
#define DS2482_CMD_SET_READ_PTR     0xE1    /* Param: DS2482_PTR_CODE_xxx */
#define DS2482_CMD_CHANNEL_SELECT   0xC3    /* Param: Channel byte - DS2482-800 only */
#define DS2482_CMD_WRITE_CONFIG     0xD2    /* Param: Config byte */
#define DS2482_CMD_1WIRE_RESET      0xB4    /* Param: None */
#define DS2482_CMD_1WIRE_SINGLE_BIT 0x87    /* Param: Bit byte (bit7) */
#define DS2482_CMD_1WIRE_WRITE_BYTE 0xA5    /* Param: Data byte */
#define DS2482_CMD_1WIRE_READ_BYTE  0x96    /* Param: None */
/* Note to read the byte, Set the ReadPtr to Data then read (any addr) */
#define DS2482_CMD_1WIRE_TRIPLET    0x78    /* Param: Dir byte (bit7) */

/**
 * Configure Register bit definitions
 * The top 4 bits always read 0.
 * To write, the top nibble must be the 1's compl. of the low nibble.
 */
#define DS2482_REG_CFG_1WS          0x08
#define DS2482_REG_CFG_SPU          0x04
#define DS2482_REG_CFG_PPM          0x02
#define DS2482_REG_CFG_APU          0x01

/**
 * Status Register bit definitions (read only)
 */
#define DS2482_REG_STS_DIR          0x80
#define DS2482_REG_STS_TSB          0x40
#define DS2482_REG_STS_SBR          0x20
#define DS2482_REG_STS_RST          0x10
#define DS2482_REG_STS_LL           0x08
#define DS2482_REG_STS_SD           0x04
#define DS2482_REG_STS_PPD          0x02
#define DS2482_REG_STS_1WB          0x01

#define OW_WRITE_SCRTCHPAD_CMD      0x4E
#define OW_COPY_SCRTCHPAD_CMD       0x48
#define OW_READ_SCRTCHPAD_CMD       0xBE

static uint8_t I2C_address;
static uint8_t c1WS, cSPU, cPPM, cAPU;
static bool    short_detected;

// Search state
uint8_t ROM_NO[ONEWIRE_DEVID_LEN];
static uint8_t LastDiscrepancy;
static uint8_t LastFamilyDiscrepancy;
static bool    LastDeviceFlag;
static uint8_t crc8;
static uint8_t sendpacket[10];

static const uint8_t crc_table[256] =
        {0, 94, 188, 226, 97, 63, 221, 131, 194, 156, 126, 32, 163, 253, 31, 65,
        157, 195, 33, 127, 252, 162, 64, 30, 95, 1, 227, 189, 62, 96, 130, 220,
        35, 125, 159, 193, 66, 28, 254, 160, 225, 191, 93, 3, 128, 222, 60, 98,
        190, 224, 2, 92, 223, 129, 99, 61, 124, 34, 192, 158, 29, 67, 161, 255,
        70, 24, 250, 164, 39, 121, 155, 197, 132, 218, 56, 102, 229, 187, 89, 7,
        219, 133, 103, 57, 186, 228, 6, 88, 25, 71, 165, 251, 120, 38, 196, 154,
        101, 59, 217, 135, 4, 90, 184, 230, 167, 249, 27, 69, 198, 152, 122, 36,
        248, 166, 68, 26, 153, 199, 37, 123, 58, 100, 134, 216, 91, 5, 231, 185,
        140, 210, 48, 110, 237, 179, 81, 15, 78, 16, 242, 172, 47, 113, 147, 205,
        17, 79, 173, 243, 112, 46, 204, 146, 211, 141, 111, 49, 178, 236, 14, 80,
        175, 241, 19, 77, 206, 144, 114, 44, 109, 51, 209, 143, 12, 82, 176, 238,
        50, 108, 142, 208, 83, 13, 239, 177, 240, 174, 76, 18, 145, 207, 45, 115,
        202, 148, 118, 40, 171, 245, 23, 73, 8, 86, 180, 234, 105, 55, 213, 139,
        87, 9, 235, 181, 54, 104, 138, 212, 149, 203, 41, 119, 244, 170, 72, 22,
        233, 183, 85, 11, 136, 214, 52, 106, 43, 117, 151, 201, 74, 20, 246, 168,
        116, 42, 200, 150, 21, 75, 169, 247, 182, 232, 10, 84, 215, 137, 107, 53};


static void calc_crc8(uint8_t value)
{
    crc8 = crc_table[crc8 ^ value];
}
//--------------------------------------------------------------------------
// DS2428 Detect routine that sets the I2C address and then performs a
// device reset followed by writing the configuration byte to default values:
//   1-Wire speed (c1WS) = standard (0)
//   Strong pullup (cSPU) = off (0)
//   Presence pulse masking (cPPM) = off (0)
//   Active pullup (cAPU) = on (CONFIG_APU = 0x01)
//
// Returns: true if device was detected and written
//          false device not detected or failure to write configuration byte
//
bool DS2482_detect(uint8_t addr)
{
   // set global address
   I2C_address = addr;

   // reset the DS2482 ON selected address
   if (DS2482_reset() == false)
   {
      return false;
   }

   // default configuration
   c1WS = 0;
   cSPU = 0;
   cPPM = 0;
   cAPU = CONFIG_APU;

   // write the default configuration setup
   if (DS2482_write_config(c1WS | cSPU | cPPM | cAPU) == false)
   {
      return false;
   }

   return true;
}

//--------------------------------------------------------------------------
// Perform a device reset on the DS2482
//
// Returns: true if device was reset
//          false device not detected or failure to perform reset
//
bool DS2482_reset(void)
{
   volatile uint8_t status;

   // Device Reset
   //   S AD,0 [A] DRST [A] Sr AD,1 [A] [SS] A\ P
   //  [] indicates from slave
   //  SS status byte to read to verify state

   i2c_write_start_bit();
   i2c_write_a_byte(I2C_address, WRITEBIT);
   i2c_write_a_byte(DS2482_CMD_RESET, PURE_BYTE);
   i2c_write_start_bit(); // Note, Repeated start
   i2c_write_a_byte(I2C_address, READBIT);
   status = i2c_read_byte();
   i2c_write_master_nack();
   i2c_wait_slave_sda_release();
   i2c_write_stop_bit();

   // check for failure due to incorrect read back of status
   return ((status & 0xF7) == 0x10);
}

//--------------------------------------------------------------------------
// Write the configuration register in the DS2482. The configuration
// options are provided in the lower nibble of the provided config byte.
// The uppper nibble in bitwise inverted when written to the DS2482.
//
// Returns:  true: config written and response correct
//           false: response incorrect
//
bool DS2482_write_config(uint8_t config)
{
   volatile uint8_t read_config;

   // Write configuration (Case A)
   //   S AD,0 [A] WCFG [A] CF [A] Sr AD,1 [A] [CF] A\ P
   //  [] indicates from slave
   //  CF configuration byte to write

   i2c_write_start_bit();
   i2c_write_a_byte(I2C_address, WRITEBIT);
   i2c_write_a_byte(DS2482_CMD_WRITE_CONFIG, PURE_BYTE);
   i2c_write_a_byte(config | (~config << 4), PURE_BYTE);
   i2c_write_start_bit();
   i2c_write_a_byte(I2C_address, READBIT);
   read_config = i2c_read_byte();
   i2c_write_master_nack();
   i2c_wait_slave_sda_release();
   i2c_write_stop_bit();

   // check for failure due to incorrect read back
   if (config != read_config)
   {
      // handle error
      // ...
      DS2482_reset();

      return false;
   }

   return true;
}

//--------------------------------------------------------------------------
// Reset all of the devices on the 1-Wire Net and return the result.
//
// Returns: true(1):  presence pulse(s) detected, device(s) reset
//          false(0): no presence pulses detected
//
bool OWReset(void)
{
   volatile uint8_t  status;
   uint8_t           poll_count = 0;

   // 1-Wire reset (Case B)
   //   S AD,0 [A] 1WRS [A] Sr AD,1 [A] [Status] A [Status] A\ P
   //                                   \--------/
   //                       Repeat until 1WB bit has changed to 0
   //  [] indicates from slave

   i2c_write_start_bit();
   i2c_write_a_byte(I2C_address, WRITEBIT);
   i2c_write_a_byte(DS2482_CMD_1WIRE_RESET, PURE_BYTE);
   i2c_write_start_bit();
   i2c_write_a_byte(I2C_address, READBIT);

   // loop checking 1WB bit for completion of 1-Wire operation
   // abort if poll limit reached
   //status = i2c_read_byte();
   //i2c_write_master_ack();
   do
   {
      status = i2c_read_byte();
      if (status & DS2482_REG_STS_1WB)
      {
          i2c_write_master_ack();
      }
      else
      {
          //i2c_write_master_nack();
      }
   }
   while ((status & DS2482_REG_STS_1WB) && (poll_count++ < POLL_LIMIT));

   i2c_wait_slave_sda_release();
   i2c_write_stop_bit();

   // check for failure due to poll limit reached
   if (poll_count >= POLL_LIMIT)
   {
      // handle error
      // ...
      DS2482_reset();
      return false;
   }

   // check for short condition
   if (status & DS2482_REG_STS_SD)
   {
      short_detected = true;
   }
   else
   {
      short_detected = false;
   }

   // check for presence detect
   if (status & DS2482_REG_STS_PPD)
   {
      return true;
   }
   else
   {
      return false;
   }
}

//--------------------------------------------------------------------------
// Send 1 bit of communication to the 1-Wire Net.
// The parameter 'sendbit' least significant bit is used.
//
// 'sendbit' - 1 bit to send (least significant byte)
//
#if 0
void OWWriteBit(uint8_t sendbit)
{
   OWTouchBit(sendbit);
}
#endif

//--------------------------------------------------------------------------
// Reads 1 bit of communication from the 1-Wire Net and returns the
// result
//
// Returns:  1 bit read from 1-Wire Net
//
uint8_t OWReadBit(void)
{
   return OWTouchBit(0x01);
}

//--------------------------------------------------------------------------
// Send 1 bit of communication to the 1-Wire Net and return the
// result 1 bit read from the 1-Wire Net. The parameter 'sendbit'
// least significant bit is used and the least significant bit
// of the result is the return bit.
//
// 'sendbit' - the least significant bit is the bit to send
//
// Returns: 0:   0 bit read from sendbit
//          1:   1 bit read from sendbit
//
uint8_t OWTouchBit(uint8_t sendbit)
{
   volatile uint8_t  status;
   uint8_t           poll_count = 0;

   // 1-Wire bit (Case B)
   //   S AD,0 [A] 1WSB [A] BB [A] Sr AD,1 [A] [Status] A [Status] A\ P
   //                                          \--------/
   //                           Repeat until 1WB bit has changed to 0
   //  [] indicates from slave
   //  BB indicates byte containing bit value in msbit

   i2c_write_start_bit();
   i2c_write_a_byte(I2C_address, WRITEBIT);
   i2c_write_a_byte(DS2482_CMD_1WIRE_SINGLE_BIT, PURE_BYTE);
   i2c_write_a_byte(sendbit ? 0x80 : 0x00, PURE_BYTE);
   i2c_write_start_bit();
   i2c_write_a_byte(I2C_address, READBIT);

   // loop checking 1WB bit for completion of 1-Wire operation
   // abort if poll limit reached
   //status = i2c_read_byte();
   //i2c_write_master_ack();
   do
   {
      status = i2c_read_byte();
      if (status & DS2482_REG_STS_1WB)
      {
          i2c_write_master_ack();
      }
      else
      {
          //i2c_write_master_nack();
      }
   }
   while ((status & DS2482_REG_STS_1WB) && (poll_count++ < POLL_LIMIT));

   i2c_wait_slave_sda_release();
   i2c_write_stop_bit();

   // check for failure due to poll limit reached
   if (poll_count >= POLL_LIMIT)
   {
      // handle error
      // ...
      DS2482_reset();
      return 0;
   }

   // return bit state
   if (status & DS2482_REG_STS_SBR)
   {
      return 1;
   }
   else
   {
      return 0;
   }
}

//--------------------------------------------------------------------------
// Send 8 bits of communication to the 1-Wire Net and verify that the
// 8 bits read from the 1-Wire Net are the same (write operation).
// The parameter 'sendbyte' least significant 8 bits are used.
//
// 'sendbyte' - 8 bits to send (least significant byte)
//
// Returns:  true: bytes written and echo was the same
//           false: echo was not the same
//           TODO: Currently returns void
void OWWriteByte(uint8_t sendbyte)
{
   volatile uint8_t  status;
   uint8_t           poll_count = 0;

   // 1-Wire Write Byte (Case B)
   //   S AD,0 [A] 1WWB [A] DD [A] Sr AD,1 [A] [Status] A [Status] A\ P
   //                                          \--------/
   //                             Repeat until 1WB bit has changed to 0
   //  [] indicates from slave
   //  DD data to write

   i2c_write_start_bit();
   i2c_write_a_byte(I2C_address, WRITEBIT);
   i2c_write_a_byte(DS2482_CMD_1WIRE_WRITE_BYTE, PURE_BYTE);
   i2c_write_a_byte(sendbyte, PURE_BYTE);
   i2c_write_start_bit();
   i2c_write_a_byte(I2C_address, READBIT);

   // loop checking 1WB bit for completion of 1-Wire operation
   // abort if poll limit reached

   //status = i2c_read_byte();
   //i2c_write_master_ack();
   do
   {
      status = i2c_read_byte();
      if (status & DS2482_REG_STS_1WB)
      {
          i2c_write_master_ack();
      }
      else
      {
          //i2c_write_master_nack();
      }
   }
   while ((status & DS2482_REG_STS_1WB) && (poll_count++ < POLL_LIMIT));

   i2c_wait_slave_sda_release();
   i2c_write_stop_bit();

   // check for failure due to poll limit reached
   if (poll_count >= POLL_LIMIT)
   {
      // handle error
      // ...
      DS2482_reset();
   }
}

//--------------------------------------------------------------------------
// Send 8 bits of read communication to the 1-Wire Net and return the
// result 8 bits read from the 1-Wire Net.
//
// Returns:  8 bits read from 1-Wire Net
//
uint8_t OWReadByte(void)
{
   volatile uint8_t  status;
   volatile uint8_t  data;
   uint8_t           poll_count = 0;

   // 1-Wire Read Bytes (Case C)
   //   S AD,0 [A] 1WRB [A] Sr AD,1 [A] [Status] A [Status] A\
   //                                   \--------/
   //                     Repeat until 1WB bit has changed to 0
   //   Sr AD,0 [A] SRP [A] E1 [A] Sr AD,1 [A] DD A\ P
   //
   //  [] indicates from slave
   //  DD data read

   i2c_write_start_bit();
   i2c_write_a_byte(I2C_address, WRITEBIT);
   i2c_write_a_byte(DS2482_CMD_1WIRE_READ_BYTE, PURE_BYTE);
   i2c_write_start_bit();
   i2c_write_a_byte(I2C_address, READBIT);

   // loop checking 1WB bit for completion of 1-Wire operation
   // abort if poll limit reached
   //status = i2c_read_byte();
   //i2c_write_master_ack();
   do
   {
      status = i2c_read_byte();
      if (status & DS2482_REG_STS_1WB)
      {
          i2c_write_master_ack();
      }
      else
      {
          //i2c_write_master_nack();
      }
   }
   while ((status & DS2482_REG_STS_1WB) && (poll_count++ < POLL_LIMIT));

   // check for failure due to poll limit reached
   if (poll_count >= POLL_LIMIT)
   {
      // handle error
      // ...
      i2c_wait_slave_sda_release();
      i2c_write_stop_bit();
      DS2482_reset();
      return 0;
   }

   i2c_write_start_bit();
   i2c_write_a_byte(I2C_address, WRITEBIT);
   i2c_write_a_byte(DS2482_CMD_SET_READ_PTR, PURE_BYTE);
   i2c_write_a_byte(0xE1, PURE_BYTE);
   i2c_write_start_bit();
   i2c_write_a_byte(I2C_address, READBIT);
   data = i2c_read_byte();
   i2c_wait_slave_sda_release();
   i2c_write_stop_bit();

   return data;
}

//--------------------------------------------------------------------------
// The 'OWBlock' transfers a block of data to and from the
// 1-Wire Net. The result is returned in the same buffer.
//
// 'tran_buf' - pointer to a block of unsigned
//              chars of length 'tran_len' that will be sent
//              to the 1-Wire Net
// 'tran_len' - length in bytes to transfer
//
void OWBlock(uint8_t *tran_buf, uint8_t tran_len)
{
   uint8_t i;

   for (i = 0; i < tran_len; i++)
   {
      tran_buf[i] = OWTouchByte(tran_buf[i]);
   }
}

//--------------------------------------------------------------------------
// Send 8 bits of communication to the 1-Wire Net and return the
// result 8 bits read from the 1-Wire Net. The parameter 'sendbyte'
// least significant 8 bits are used and the least significant 8 bits
// of the result are the return byte.
//
// 'sendbyte' - 8 bits to send (least significant byte)
//
// Returns:  8 bits read from sendbyte
//
uint8_t OWTouchByte(uint8_t sendbyte)
{
    if (sendbyte == 0xFF)
    {
        return OWReadByte();
    }
    else
    {
        OWWriteByte(sendbyte);
        return sendbyte;
    }
}

//--------------------------------------------------------------------------
// Setup the search to find the device type 'family_code' on the next call
// to OWNext() if it is present.
//
#if 0
void OWTargetSetup(uint8_t family_code)
{
   uint8_t i;

   // set the search state to find SearchFamily type devices
   ROM_NO[0] = family_code;
   for (i = 1; i < 8; i++)
      ROM_NO[i] = 0;
   LastDiscrepancy = 64;
   LastFamilyDiscrepancy = 0;
   LastDeviceFlag = false;
}
#endif

//--------------------------------------------------------------------------
// Setup the search to skip the current device type on the next call
// to OWNext().
//
#if 0
void OWFamilySkipSetup(void)
{
   // set the Last discrepancy to last family discrepancy
   LastDiscrepancy = LastFamilyDiscrepancy;

   // clear the last family discrpepancy
   LastFamilyDiscrepancy = 0;

   // check for end of list
   if (LastDiscrepancy == 0)
   {
      LastDeviceFlag = true;
   }
}
#endif

//--------------------------------------------------------------------------
// Verify the device with the ROM number in ROM_NO buffer is present.
// Return true  : device verified present
//        false : device not present
//
bool OWVerify(void)
{
   uint8_t rom_backup[8];
   uint8_t i, ld_backup, lfd_backup;
   bool    result, ldf_backup;

   // keep a backup copy of the current state
   for (i = 0; i < 8; i++)
   {
      rom_backup[i] = ROM_NO[i];
   }
   ld_backup = LastDiscrepancy;
   ldf_backup = LastDeviceFlag;
   lfd_backup = LastFamilyDiscrepancy;

   // set search to find the same device
   LastDiscrepancy = 64;
   LastDeviceFlag = false;

   if (OWSearch())
   {
      // check if same device found
      result = true;
      for (i = 0; i < 8; i++)
      {
         if (rom_backup[i] != ROM_NO[i])
         {
            result = false;
            break;
         }
      }
   }
   else
   {
     result = false;
   }

   // restore the search state
   for (i = 0; i < 8; i++)
   {
      ROM_NO[i] = rom_backup[i];
   }
   LastDiscrepancy = ld_backup;
   LastDeviceFlag = ldf_backup;
   LastFamilyDiscrepancy = lfd_backup;

   // return the result of the verify
   return result;
}

//--------------------------------------------------------------------------
// Find the 'first' devices on the 1-Wire network
// Return true  : device found, ROM number in ROM_NO buffer
//        false : no device present
//
bool OWFirst(void)
{
   // reset the search state
   LastDiscrepancy = 0;
   LastDeviceFlag = false;
   LastFamilyDiscrepancy = 0;

   return OWSearch();
}

//--------------------------------------------------------------------------
// Find the 'next' devices on the 1-Wire network
// Return true  : device found, ROM number in ROM_NO buffer
//        false : device not found, end of search
//
bool OWNext(void)
{
   // leave the search state alone
   return OWSearch();
}

//--------------------------------------------------------------------------
// The 'OWSearch' function does a general search. This function
// continues from the previous search state. The search state
// can be reset by using the 'OWFirst' function.
// This function contains one parameter 'alarm_only'.
// When 'alarm_only' is true (1) the find alarm command
// 0xEC is sent instead of the normal search command 0xF0.
// Using the find alarm command 0xEC will limit the search to only
// 1-Wire devices that are in an 'alarm' state.
//
// Returns:   true (1) : when a 1-Wire device was found and its
//                       Serial Number placed in the global ROM
//            false (0): when no new device was found.  Either the
//                       last search was the last device or there
//                       are no devices on the 1-Wire Net.
//
bool OWSearch(void)
{
   volatile uint8_t  status;
   uint8_t           id_bit_number;
   uint8_t           last_zero, rom_byte_number;
   uint8_t           id_bit, cmp_id_bit;
   uint8_t           rom_byte_mask, search_direction;
   bool              search_result;


   // initialize for search
   id_bit_number = 1;
   last_zero = 0;
   rom_byte_number = 0;
   rom_byte_mask = 1;
   search_result = false;
   crc8 = 0;

   // if the last call was not the last one
   if (LastDeviceFlag == false)
   {
      // 1-Wire reset
      if (OWReset() == false)
      {
         // reset the search
         LastDiscrepancy = 0;
         LastDeviceFlag = false;
         LastFamilyDiscrepancy = 0;
         return false;
      }

      // issue the search command
      OWWriteByte(CMD_SEARCH_ROM);

      // loop to do the search
      do
      {
         // if this discrepancy is before the Last Discrepancy
         // on a previous next then pick the same as last time
         if (id_bit_number < LastDiscrepancy)
         {
            if ((ROM_NO[rom_byte_number] & rom_byte_mask) > 0)
            {
               search_direction = 1;
            }
            else
            {
               search_direction = 0;
            }
         }
         else
         {
            // if equal to last pick 1, if not then pick 0
            if (id_bit_number == LastDiscrepancy)
            {
               search_direction = 1;
            }
            else
            {
               search_direction = 0;
            }
         }

         // Perform a triple operation on the DS2482 which will perform
         // 2 read bits and 1 write bit
         status = DS2482_search_triplet(search_direction);

         // check bit results in status byte
         id_bit = ((status & DS2482_REG_STS_SBR) == DS2482_REG_STS_SBR);
         cmp_id_bit = ((status & DS2482_REG_STS_TSB) == DS2482_REG_STS_TSB);
         search_direction = ((status & DS2482_REG_STS_DIR) == DS2482_REG_STS_DIR) ? 1 : 0;

         // check for no devices on 1-Wire
         if ((id_bit) && (cmp_id_bit))
         {
            break;
         }
         else
         {
            if ((!id_bit) && (!cmp_id_bit) && (search_direction == 0))
            {
               last_zero = id_bit_number;

               // check for Last discrepancy in family
               if (last_zero < 9)
               {
                  LastFamilyDiscrepancy = last_zero;
               }
            }

            // set or clear the bit in the ROM byte rom_byte_number
            // with mask rom_byte_mask
            if (search_direction == 1)
            {
               ROM_NO[rom_byte_number] |= rom_byte_mask;
            }
            else
            {
               ROM_NO[rom_byte_number] &= ~rom_byte_mask;
            }

            // increment the byte counter id_bit_number
            // and shift the mask rom_byte_mask
            id_bit_number++;
            rom_byte_mask <<= 1;

            // if the mask is 0 then go to new SerialNum byte rom_byte_number
            // and reset mask
            if (rom_byte_mask == 0)
            {
               calc_crc8(ROM_NO[rom_byte_number]);  // accumulate the CRC
               rom_byte_number++;
               rom_byte_mask = 1;
            }
         }
      }
      while(rom_byte_number < 8);  // loop until through all ROM bytes 0-7

      // if the search was successful then
      if (!((id_bit_number < 65) || (crc8 != 0)))
      {
         // search successful so set LastDiscrepancy,LastDeviceFlag
         // search_result
         LastDiscrepancy = last_zero;

         // check for last device
         if (LastDiscrepancy == 0)
         {
            LastDeviceFlag = true;
         }

         search_result = true;
      }
   }

   // if no device found then reset counters so next
   // 'search' will be like a first

   if ((search_result == false) || (ROM_NO[0] == 0))
   {
      LastDiscrepancy = 0;
      LastDeviceFlag = false;
      LastFamilyDiscrepancy = 0;
      search_result = false;
   }

   return search_result;
}

//--------------------------------------------------------------------------
// Use the DS2482 help command '1-Wire triplet' to perform one bit of a
// 1-Wire search.
// This command does two read bits and one write bit. The write bit
// is either the default direction (all device have same bit) or in case of
// a discrepancy, the 'search_direction' parameter is used.
//
// Returns – The DS2482 status byte result from the triplet command
//
uint8_t DS2482_search_triplet(uint8_t search_direction)
{
   volatile uint8_t  status;
   uint8_t           poll_count = 0;

   // 1-Wire Triplet (Case B)
   //   S AD,0 [A] 1WT [A] SS [A] Sr AD,1 [A] [Status] A [Status] A\ P
   //                                         \--------/
   //                           Repeat until 1WB bit has changed to 0
   //  [] indicates from slave
   //  SS indicates byte containing search direction bit value in msbit

   i2c_write_start_bit();
   i2c_write_a_byte(I2C_address, WRITEBIT);
   i2c_write_a_byte(DS2482_CMD_1WIRE_TRIPLET, PURE_BYTE);
   i2c_write_a_byte(search_direction ? 0x80 : 0x00, PURE_BYTE);
   i2c_write_start_bit();
   i2c_write_a_byte(I2C_address, READBIT);

   // loop checking 1WB bit for completion of 1-Wire operation
   // abort if poll limit reached
   //status = i2c_read_byte();
   //i2c_write_master_ack();
   do
   {
      status = i2c_read_byte();
      if (status & DS2482_REG_STS_1WB)
      {
          i2c_write_master_ack();
      }
      else
      {
          //i2c_write_master_nack();
      }
   }
   while ((status & DS2482_REG_STS_1WB) && (poll_count++ < POLL_LIMIT));

   i2c_wait_slave_sda_release();
   i2c_write_stop_bit();

   // check for failure due to poll limit reached
   if (poll_count >= POLL_LIMIT)
   {
      // handle error
      // ...
      DS2482_reset();
      return 0;
   }

   // return status byte
   return status;
}

//--------------------------------------------------------------------------
// Set the 1-Wire Net communication speed.
//
// 'new_speed' - new speed defined as
//                MODE_STANDARD   0x00
//                MODE_OVERDRIVE  0x01
//
// Returns:  current 1-Wire Net speed
//
#if 0
uint8_t OWSpeed(uint8_t new_speed)
{
   // set the speed
   if (new_speed == MODE_OVERDRIVE)
      c1WS = DS2482_REG_CFG_1WS;
   else
      c1WS = false;

   // write the new config
   DS2482_write_config(c1WS | cSPU | cPPM | cAPU);

   return new_speed;
}
#endif

//--------------------------------------------------------------------------
// Set the 1-Wire Net line level pullup to normal. The DS2482 only
// allows enabling strong pullup on a bit or byte event. Consequently this
// function only allows the MODE_STANDARD argument. To enable strong pullup
// use OWWriteBytePower or OWReadBitPower.
//
// 'new_level' - new level defined as
//                MODE_STANDARD     0x00
//
// Returns:  current 1-Wire Net level
//
uint8_t OWLevel(uint8_t new_level)
{
   // function only will turn back to non-strong pullup
   if (new_level != MODE_STANDARD)
   {
      return MODE_STRONG;
   }

   // clear the strong pullup bit in the global config state
   cSPU = false;

   // write the new config
   DS2482_write_config(c1WS | cSPU | cPPM | cAPU);

   return MODE_STANDARD;
}

//--------------------------------------------------------------------------
// Send 1 bit of communication to the 1-Wire Net and verify that the
// response matches the 'applyPowerResponse' bit and apply power delivery
// to the 1-Wire net.  Note that some implementations may apply the power
// first and then turn it off if the response is incorrect.
//
// 'applyPowerResponse' - 1 bit response to check, if correct then start
//                        power delivery
//
// Returns:  true: bit written and response correct, strong pullup now on
//           false: response incorrect
//
#if 0
uint8_t OWReadBitPower(uint8_t applyPowerResponse)
{
   uint8_t rdbit;

   // set strong pullup enable
   cSPU = DS2482_REG_CFG_SPU;

   // write the new config
   if (!DS2482_write_config(c1WS | cSPU | cPPM | cAPU))
   {
      return false;
   }

   // perform read bit
   rdbit = OWReadBit();

   // check if response was correct, if not then turn off strong pullup
   if (rdbit != applyPowerResponse)
   {
      OWLevel(MODE_STANDARD);
      return false;
   }

   return true;
}
#endif

//--------------------------------------------------------------------------
// Send 8 bits of communication to the 1-Wire Net and verify that the
// 8 bits read from the 1-Wire Net are the same (write operation).
// The parameter 'sendbyte' least significant 8 bits are used. After the
// 8 bits are sent change the level of the 1-Wire net.
//
// 'sendbyte' - 8 bits to send (least significant bit)
//
// Returns:  true: bytes written and echo was the same, strong pullup now on
//           false: echo was not the same
//
bool OWWriteBytePower(uint8_t sendbyte)
{
   // set strong pullup enable
   cSPU = DS2482_REG_CFG_SPU;

   // write the new config
   if (!DS2482_write_config(c1WS | cSPU | cPPM | cAPU))
   {
      return false;
   }

   // perform write byte
   OWWriteByte(sendbyte);

   return true;
}

bool OWSelectDevice(uint8_t *dev_id)
{
    uint8_t i;

    // select the device
    sendpacket[0] = CMD_MATCH;
    for (i = 0; i < 8; i++)
    {
        ROM_NO[i] = dev_id[i];
        sendpacket[i+1] = ROM_NO[i];
    }
    if (OWReset())
    {
        OWBlock(sendpacket,9);
#if 0
        /*12.3.2017 Added checking if device actually responded - no affect */
        for (i = 0; i < 8; i++)
        {
            if (sendpacket[i+1] != ROM_NO[i])
            {
                return false;
            }
        }
#endif
    }
    else
    {
        return false;
    }
    return true;
}


