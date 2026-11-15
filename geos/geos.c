#include "geos.h"
#include <string.h>

#ifndef OSCAR_NATIVE_ALL
#error The GEOS runtime requires native code (-n).
#endif
#ifdef GEOS_C128_80
#ifndef __C128__
#error GEOS_C128_80 requires the C128 target (-tm=c128).
#endif
#elif !defined(__C64__)
#error Select the C64 target or GEOS_C128_80 with the C128 target.
#endif
#ifndef OSCAR_TARGET_BIN
#error Build the GEOS payload as a raw binary (-tf=bin).
#endif

/* Retain the compiler's runtime helpers, but enter through our GEOS bootstrap. */
#include <crt.c>

#pragma section(geos_entry, 0)
#pragma section(startup, 0)
#pragma section(geos_state, 0, , , bss)
#pragma region(geos_boot, 0x0400, 0x0500, , , {geos_entry})
#pragma region(startup, 0x0500, 0x0600, , , {startup})
#pragma region(main, 0x0600, 0x6000, , , {code, data, bss, geos_state, heap, stack})
#pragma stacksize(512)
#pragma heapsize(0)

/* This snapshot must survive BSS initialization. $00/$01 remain GEOS-owned. */
#pragma bss(geos_state)
static char kernel_zp[256];
#pragma bss(bss)
static char compiler_zp[256];
static char callback_zp[0x22];
static char entry_stack;
static const void *table_pointer;
static const char *text_pointer;
static char text_y;
static unsigned int text_x;
char geos_callback_active;
static GeosAction previous_idle;
static bool idle_installed;
static GeosAction second_action;
static char second_time;
static GeosAction previous_other_press;
static bool other_press_installed;
static char dialog[24];
static char *dialog_buffer;
static char os_result;
static const char *io_name;
static char *io_buffer;
static unsigned int io_length;
static char area_pattern;

struct GeosDataHeader {
    const char *name;
    char icon_size[3];
    char icon[63];
    char dos_type, geos_type, structure;
    unsigned int load, end, execute;
    char class_name[19];
    char columns;
    char author[63];
    char note[96];
};
static struct GeosDataHeader data_header;

int main(void);

/**
 * @brief Save GEOS zero page and restore the compiler's zero-page workspace.
 * @note Requires interrupts disabled; leaves the GEOS-owned bytes $00/$01 alone.
 */
__asm kernel_to_c
{
    ldx #2
.swap:
    lda $00, x
    sta kernel_zp, x
    lda compiler_zp, x
    sta $00, x
    inx
    bne .swap
    cld
    rts
}

/**
 * @brief Save the compiler workspace and restore GEOS zero page for kernel calls.
 * @note Requires interrupts disabled; swaps only $02..$ff.
 */
__asm c_to_kernel
{
    ldx #2
.swap:
    lda $00, x
    sta compiler_zp, x
    lda kernel_zp, x
    sta $00, x
    inx
    bne .swap
    rts
}

/** @brief Restore the original idle and other-press vectors installed by this runtime. */
__asm reset_idle
{
    lda idle_installed
    beq .mouse
    lda previous_idle
    sta $849b
    lda previous_idle + 1
    sta $849c
    lda #0
    sta idle_installed
.mouse:
    lda other_press_installed
    beq .done
    lda previous_other_press
    sta $84a9
    lda previous_other_press + 1
    sta $84aa
    lda #0
    sta other_press_installed
.done:
    rts
}

/**
 * @brief Enter compiler context from a GEOS callback thunk.
 * @note Saves GEOS virtual registers and resets the C software stack. Nested
 * callbacks unwind the thunk without invoking C; call only from GEOS_CALLBACK.
 */
void GeosCallbackEnter(void)
{
    __asm volatile {
        lda geos_callback_active
        beq .enter
        // Discard this JSR and unwind the thunk without entering C again.
        pla
        pla
        pla
        tay
        pla
        tax
        pla
        plp
        rts
    .enter:
        inc geos_callback_active
        ldx #2
.save:
        lda $00, x
        sta callback_zp, x
        inx
        cpx #$22
        bne .save
        jsr kernel_to_c
        lda #<StackEnd - 2
        sta __sp
        lda #>StackEnd - 2
        sta __sp + 1
    }
}

/**
 * @brief Return to GEOS context after a C callback and restore virtual registers.
 * @note Retains kernel changes outside $02..$21; pairs with GeosCallbackEnter().
 */
void GeosCallbackLeave(void)
{
    __asm volatile {
        jsr c_to_kernel
        ldx #2
.restore:
        lda callback_zp, x
        sta $00, x
        sta kernel_zp, x
        inx
        cpx #$22
        bne .restore
        dec geos_callback_active
    }
}

#pragma code(geos_entry)
/**
 * @brief Bootstrap the raw GEOS application at $0400 and invoke main().
 * @note Preserves kernel zero page across BSS initialization, establishes the
 * compiler stack and returns to the desktop if main() returns.
 */
__export void geos_startup(void)
{
    __asm {
    sei
    cld
    ldx #2
.save:
    lda $00, x
    sta kernel_zp, x
    inx
    bne .save

    lda #<BSSStart
    sta __ip
    lda #>BSSStart
    sta __ip + 1
    ldy #0
.clear:
    lda __ip + 1
    cmp #>BSSEnd
    bne .store
    lda __ip
    cmp #<BSSEnd
    beq .ready
.store:
    lda #0
    sta (__ip), y
    inc __ip
    bne .clear
    inc __ip + 1
    jmp .clear
.ready:
    tsx
    stx entry_stack
    lda #<StackEnd - 2
    sta __sp
    lda #>StackEnd - 2
    sta __sp + 1
    jsr main
    jsr c_to_kernel
    jsr reset_idle
    ldx entry_stack
    txs
    cli
    jmp $c22c
    }
}
#pragma code(code)

/**
 * @brief Select foreground/background drawing and clear the full display to white.
 * @note Clears 320x200 on C64 or 640x200 on C128, selecting 80-column mode if needed.
 */
void GeosClearScreen(void)
{
    __asm {
        jsr c_to_kernel
#ifdef GEOS_C128_80
        lda $3f
        bmi .mode_ready
        ora #$80
        sta $3f
        cli
        jsr $c2dd
        sei
.mode_ready:
#endif
        lda #$c0
        sta $2f
        lda #0
        sta $2e
        cli
        jsr $c14b
        lda #0
        jsr $c139
        sei
        lda #0
        sta $06
        lda #199
        sta $07
        lda #0
        sta $08
        sta $09
#ifdef GEOS_C128_80
        lda #$7f
#else
        lda #$3f
#endif
        sta $0a
#ifdef GEOS_C128_80
        lda #2
#else
        lda #1
#endif
        sta $0b
        cli
        jsr $c124
        sei
        jsr kernel_to_c
    }
}

/**
 * @brief Draw text with the current GEOS font and text attributes.
 * @param text NUL-terminated GEOS text, including any native control codes.
 * @param y Text baseline in physical pixels.
 * @param x Horizontal position in physical pixels.
 */
void PutString(const char *text, char y, unsigned int x)
{
    __asm {
        lda text
        sta text_pointer
        lda text + 1
        sta text_pointer + 1
        lda y
        sta text_y
        lda x
        sta text_x
        lda x + 1
        sta text_x + 1
        jsr c_to_kernel
        lda text_pointer
        sta $02
        lda text_pointer + 1
        sta $03
        lda text_y
        sta $05
        lda text_x
        sta $18
        lda text_x + 1
        sta $19
        cli
        jsr $c148
        sei
        jsr kernel_to_c
    }
}

/**
 * @brief Fill a rectangle using the pattern selected in area_pattern.
 * @param area Inclusive bounds in physical pixels.
 */
static void pattern_area(const struct window *area)
{
    __asm {
        lda area
        sta table_pointer
        lda area + 1
        sta table_pointer + 1
        jsr c_to_kernel
        lda table_pointer
        sta $02
        lda table_pointer + 1
        sta $03
        ldy #0
.copy:
        lda ($02), y
        sta $06, y
        iny
        cpy #6
        bne .copy
        cli
        lda area_pattern
        jsr $c139
        jsr $c124
        sei
        jsr kernel_to_c
    }
}

/**
 * @brief Clear a rectangle to white using GEOS pattern zero.
 * @param area Inclusive bounds in physical pixels.
 */
void GeosClearArea(const struct window *area)
{
    area_pattern = 0;
    pattern_area(area);
}

/**
 * @brief Draw and activate a native GEOS menu table.
 * @param table Menu definition that remains valid while installed.
 * @note C action entries must point to GEOS_CALLBACK-generated thunks.
 */
void DoMenu(const struct menu *table)
{
    __asm {
        lda table
        sta table_pointer
        lda table + 1
        sta table_pointer + 1
        jsr c_to_kernel
        lda table_pointer
        sta $02
        lda table_pointer + 1
        sta $03
        lda #0
        cli
        jsr $c151
        sei
        jsr kernel_to_c
    }
}

/**
 * @brief Draw a solid rectangular outline without filling its interior.
 * @param area Inclusive bounds in physical pixels.
 */
void GeosFrameArea(const struct window *area)
{
    __asm {
        lda area
        sta table_pointer
        lda area + 1
        sta table_pointer + 1
        jsr c_to_kernel
        lda table_pointer
        sta $02
        lda table_pointer + 1
        sta $03
        ldy #0
.copy:
        lda ($02), y
        sta $06, y
        iny
        cpy #6
        bne .copy
        lda #$ff
        cli
        jsr $c127
        sei
        jsr kernel_to_c
    }
}

/**
 * @brief Fill a rectangle with black using GEOS pattern one.
 * @param area Inclusive bounds in physical pixels.
 */
void GeosFillArea(const struct window *area)
{
    area_pattern = 1;
    pattern_area(area);
}

/**
 * @brief Draw a GEOS compact bitmap using its native picture descriptor.
 * @param picture Bitmap data, X/width in eight-pixel cards and Y/height in pixels.
 * @note Coordinates and bitmap width must already match the target display.
 */
void BitmapUp(const struct iconpic *picture)
{
    __asm {
        lda picture
        sta table_pointer
        lda picture + 1
        sta table_pointer + 1
        jsr c_to_kernel
        lda table_pointer
        sta $16
        lda table_pointer + 1
        sta $17
        ldy #0
.copy:
        lda ($16), y
        sta $02, y
        iny
        cpy #6
        bne .copy
        cli
        jsr $c142
        sei
        jsr kernel_to_c
    }
}

/** @brief Close the current menu and recover the display beneath it. */
void RecoverMenu(void)
{
    __asm {
        jsr c_to_kernel
        cli
        jsr $c154
        sei
        jsr kernel_to_c
    }
}

/**
 * @brief Draw and activate a native GEOS icon table.
 * @param table Icon definitions and initial mouse position, valid while installed.
 * @note C icon actions must point to GEOS_CALLBACK-generated thunks.
 */
void DoIcons(const struct icontab *table)
{
    __asm {
        lda table
        sta table_pointer
        lda table + 1
        sta table_pointer + 1
        jsr c_to_kernel
        lda table_pointer
        sta $02
        lda table_pointer + 1
        sta $03
        cli
        jsr $c15a
        sei
        jsr kernel_to_c
    }
}

/**
 * @brief Handle a GEOS key event by restoring vectors and returning to the desktop.
 * @note Runs directly in kernel context and discards the event-loop hardware stack.
 */
__asm exit_on_key
{
    sei
    jsr reset_idle
    ldx entry_stack
    txs
    cli
    jmp $c22c
}

/** @brief Install a native key-event handler that exits on any key press. */
void ExitOnKey(void)
{
    __asm {
        lda #<exit_on_key
        sta $84a3
        lda #>exit_on_key
        sta $84a4
    }
}

/**
 * @brief Restore kernel context and transfer control to the GEOS event loop.
 * @note Does not return; resets the hardware stack to its application-entry value.
 */
void MainLoop(void)
{
    __asm {
        jsr c_to_kernel
        ldx entry_stack
        txs
        cli
        jmp $c1c3
    }
}

/**
 * @brief Restore kernel context and installed vectors, then enter the desktop.
 * @note Does not return; application-level cleanup must happen before this call.
 */
void EnterDeskTop(void)
{
    __asm {
        jsr c_to_kernel
        jsr reset_idle
        ldx entry_stack
        txs
        cli
        jmp $c22c
    }
}

/**
 * @brief Replace the GEOS idle vector, retaining its original value for exit.
 * @param action Kernel-context handler; use a GEOS_CALLBACK thunk for C code.
 * @note Runs at event-loop idle frequency and replaces any second-action dispatch.
 */
void GeosSetIdleAction(GeosAction action)
{
    __asm {
        lda idle_installed
        bne .install
        lda $849b
        sta previous_idle
        lda $849c
        sta previous_idle + 1
        inc idle_installed
    .install:
        lda action
        sta $849b
        lda action + 1
        sta $849c
    }
}

/**
 * @brief Dispatch the second action at most once per observed GEOS second.
 * @note Runs in kernel context; skips active C callbacks, menus, input/busy
 * states and held mouse buttons rather than queueing missed ticks.
 */
static void second_dispatch(void)
{
    __asm volatile {
        lda geos_callback_active
        bne .done
        lda $84b7
        bne .done
        lda $39
        and #$a0
        bne .done
        lda $8505
        bpl .done
        lda $851b
        cmp second_time
        beq .done
        sta second_time
        jmp (second_action)
    .done:
    }
}

/**
 * @brief Install a guarded, second-based action through the GEOS idle vector.
 * @param action GEOS_CALLBACK thunk for the periodic C handler.
 * @note Replaces the idle action; dispatch may be delayed while GEOS is busy.
 */
void GeosSetSecondAction(GeosAction action)
{
    second_action = action;
    __asm {
        lda $851b
        sta second_time
    }
    GeosSetIdleAction(second_dispatch);
}

/**
 * @brief Replace the GEOS other-press mouse vector and retain its original value.
 * @param action Kernel-context handler; use a GEOS_CALLBACK thunk for C code.
 */
void GeosSetOtherPressAction(GeosAction action)
{
    __asm {
        lda other_press_installed
        bne .install
        lda $84a9
        sta previous_other_press
        lda $84aa
        sta previous_other_press + 1
        inc other_press_installed
    .install:
        lda action
        sta $84a9
        lda action + 1
        sta $84aa
    }
}

/**
 * @brief Read mouse coordinates from the saved kernel zero-page snapshot.
 * @param[out] x Physical pixel X, including the high byte for 80-column mode.
 * @param[out] y Physical pixel Y.
 */
void GeosGetMousePosition(unsigned int *x, char *y)
{
    *x = (unsigned int)(unsigned char)kernel_zp[0x3a] |
        ((unsigned int)(unsigned char)kernel_zp[0x3b] << 8);
    *y = kernel_zp[0x3c];
}

/**
 * @brief Initialize the shared modal-dialog definition with two text lines.
 * @param line1 NUL-terminated first line, kept valid until the dialog closes.
 * @param line2 NUL-terminated second line, kept valid until the dialog closes.
 */
static void dialog_text(const char *line1, const char *line2)
{
    dialog[0] = 0x81;
    dialog[1] = 11;
    dialog[2] = 16;
    dialog[3] = 16;
    dialog[4] = (unsigned int)line1;
    dialog[5] = (unsigned int)line1 >> 8;
    dialog[6] = 11;
    dialog[7] = 16;
    dialog[8] = 32;
    dialog[9] = (unsigned int)line2;
    dialog[10] = (unsigned int)line2 >> 8;
}

/**
 * @brief Run the prepared native GEOS dialog and capture its result.
 * @return Native dialog result/button identifier.
 * @note Uses the shared dialog definition and dialog_buffer for text input.
 */
static char run_dialog(void)
{
    __asm {
        jsr c_to_kernel
        lda #<dialog
        sta $02
        lda #>dialog
        sta $03
        lda dialog_buffer
        sta $58
        lda dialog_buffer + 1
        sta $59
        cli
        jsr $c256
        sei
        lda $02
        sta os_result
        jsr kernel_to_c
    }
    return os_result;
}

/**
 * @brief Show a two-line modal message with an OK button.
 * @param line1 NUL-terminated first line.
 * @param line2 NUL-terminated second line.
 * @return Native dialog result, normally GEOS_OK.
 */
char GeosMessage(const char *line1, const char *line2)
{
    dialog_text(line1, line2);
    dialog[11] = GEOS_OK;
    dialog[12] = 1;
    dialog[13] = 72;
    dialog[14] = 0;
    return run_dialog();
}

/**
 * @brief Show a two-line modal question with Yes and No buttons.
 * @param line1 NUL-terminated first line.
 * @param line2 NUL-terminated second line.
 * @return Native dialog result, normally GEOS_YES or GEOS_NO.
 */
char GeosConfirm(const char *line1, const char *line2)
{
    dialog_text(line1, line2);
    dialog[11] = GEOS_YES;
    dialog[12] = 1;
    dialog[13] = 72;
    dialog[14] = GEOS_NO;
    dialog[15] = 17;
    dialog[16] = 72;
    dialog[17] = 0;
    return run_dialog();
}

/**
 * @brief Edit a text value in a two-line modal dialog with a Cancel button.
 * @param line1 NUL-terminated first line.
 * @param line2 NUL-terminated second line.
 * @param[in,out] buffer Initial text and edited result; room for maximum + 1 bytes.
 * @param maximum Maximum number of input characters, excluding the NUL.
 * @return Native dialog result; GEOS_CANCEL indicates cancellation.
 * @note Callers must not commit the edited buffer when cancellation is returned.
 */
char GeosInput(const char *line1, const char *line2, char *buffer, char maximum)
{
    dialog_text(line1, line2);
    dialog_buffer = buffer;
    dialog[11] = 13;
    dialog[12] = 16;
    dialog[13] = 48;
    dialog[14] = 0x58;
    dialog[15] = maximum;
    dialog[16] = GEOS_CANCEL;
    dialog[17] = 17;
    dialog[18] = 72;
    dialog[19] = 0;
    return run_dialog();
}

/**
 * @brief Find a sequential GEOS data file and read the requested byte count.
 * @param name NUL-terminated filename on the current disk.
 * @param[out] buffer Destination with room for length bytes; may change on failure.
 * @param length Number of bytes to read.
 * @return Zero on success, a GEOS error, or GEOS_DATA_MISMATCH for incompatible
 * file structure/type or an incomplete read.
 */
char GeosReadData(const char *name, char *buffer, unsigned int length)
{
    io_name = name;
    io_buffer = buffer;
    io_length = length;
    __asm {
        jsr c_to_kernel
        lda io_name
        sta $0e
        lda io_name + 1
        sta $0f
        cli
        jsr $c20b
        sei
        stx os_result
        txa
        bne .done
        lda $8415
        bne .bad
        lda $8416
        cmp #7
        bne .bad
        lda $8401
        sta $04
        lda $8402
        sta $05
        lda io_length
        sta $06
        lda io_length + 1
        sta $07
        lda io_buffer
        sta $10
        lda io_buffer + 1
        sta $11
        cli
        jsr $c1ff
        sei
        stx os_result
        txa
        bne .done
        lda $06
        ora $07
        beq .done
    .bad:
        lda #GEOS_DATA_MISMATCH
        sta os_result
    .done:
        jsr kernel_to_c
    }
    return os_result;
}

/**
 * @brief Delete a named file from the current GEOS disk.
 * @param name NUL-terminated filename.
 * @return Zero on success or a GEOS error, including GEOS_FILE_NOT_FOUND.
 */
char GeosDeleteFile(const char *name)
{
    io_name = name;
    __asm {
        jsr c_to_kernel
        lda io_name
        sta $02
        lda io_name + 1
        sta $03
        cli
        jsr $c238
        sei
        stx os_result
        jsr kernel_to_c
    }
    return os_result;
}

/**
 * @brief Save a sequential GEOS data file with a generated icon and class header.
 * @param name NUL-terminated GEOS filename.
 * @param buffer Source data, valid for length bytes.
 * @param length Byte count; buffer + length must fit the 16-bit address space.
 * @return Zero on success or the GEOS SaveFile error.
 * @note Does not delete an existing file or verify the saved contents.
 */
char GeosWriteData(const char *name, const char *buffer, unsigned int length)
{
    memset(&data_header, 0, sizeof(data_header));
    data_header.name = name;
    data_header.icon_size[0] = 3;
    data_header.icon_size[1] = 21;
    data_header.icon_size[2] = 0xbf;
    for (char row = 0; row != 21; ++row)
    {
        data_header.icon[row * 3] = row == 0 || row == 20 ? 0xff : 0x80;
        data_header.icon[row * 3 + 1] = row == 0 || row == 20 ? 0xff : 0;
        data_header.icon[row * 3 + 2] = row == 0 || row == 20 ? 0xff : 1;
    }
    data_header.dos_type = 0x83;
    data_header.geos_type = 7;
    data_header.load = (unsigned int)buffer;
    data_header.end = (unsigned int)buffer + length;
    memcpy(data_header.class_name, "OSCAR64 DATA", 12);
    __asm {
        jsr c_to_kernel
        lda #<data_header
        sta $14
        lda #>data_header
        sta $15
        lda #0
        sta $16
        cli
        jsr $c1ed
        sei
        stx os_result
        jsr kernel_to_c
    }
    return os_result;
}
