#include <stdint.h>

#pragma once

// delay_ms(ms) — wait for ms milliseconds (1..65535)
// Turbo-safe: counts VIC-II raster line transitions
// VIC-II raster is locked to video clock regardless of CPU speed
// PAL:  312 lines @ 50Hz  -> 1ms = ~15.6 lines  -> we use 16
// NTSC: 262 lines @ 60Hz  -> 1ms = ~15.7 lines  -> we use 16
// This blocks so be CAREFUL !!

void delay_ms(unsigned int ms)
{
    while (ms--)
    {
        __asm {
            ldx #16        // ~16 raster lines ≈ 1ms

        line_loop:
            // snapshot
            lda $D012
        wait:
            cmp $D012
            beq wait

            dex
            bne line_loop
        }
    }
}

