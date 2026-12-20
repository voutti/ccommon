/* Hello World: the smallest useful C64 OS application on the Oscar64 runtime.
 *
 * Shows a greeting on its own screen layer. Press C (or use the menu) to
 * change the text color; Go Home in the menu quits. */
#include "c64os.h"

#define ACTION_QUIT  0x21   /* '!' in menu.ascii */
#define ACTION_COLOR 0x43   /* 'c' in menu.ascii: PETSCII lowercase c */

/* Draw goes through the runtime thunks; keys arrive at c64os_key(). The
 * mouse and key-command vectors are left to the OS (C64OS_SEC_RTS). */
static struct C64OSLayer layer = {
    (void *)c64os_draw_thunk,
    C64OS_SEC_RTS,
    C64OS_SEC_RTS,
    (void *)c64os_kprnt_thunk,
    0
};

static const char colors[] = { C_LBLUE, C_YELLOW, C_LGREEN, C_ORANGE, C_WHITE };
static char color_index;

/**
 * @brief Application init: push the screen layer.
 * @note Called once through the init vector (c64os_init_thunk).
 */
void c64os_init(void)
{
    os_layerpush(&layer);
}

/** @brief Quit notification: nothing to release. */
void c64os_willquit(void)
{
}

/**
 * @brief Layer draw: clear the screen and write the greeting and help text.
 * @note Draws directly into the compositing buffers; the greeting uses the
 * current entry of colors[].
 */
void c64os_draw(void)
{
    /* Rows 0 and 24 belong to the menu bar and status bar. */
    c64os_clear_text(C_LGREY, ' ');
    c64os_put_text(11, 13, colors[color_index], p"Hello, World!");
    c64os_put_text(14, 8, C_MGREY, p"C  change color");
    c64os_put_text(15, 8, C_MGREY, p"Menu: Go Home to quit");
}

/** @brief Timer notification: unused, no timers are queued. */
void c64os_tick(void)
{
}

/**
 * @brief Printable key: C cycles the greeting color.
 * @param petscii The key pressed.
 * @return true if the key was handled (C), false to pass it on.
 * @note Also called for the "Next color" menu action, whose code is the
 * same 'c'.
 */
bool c64os_key(char petscii)
{
    if (petscii == ACTION_COLOR) {
        color_index = (color_index + 1) % sizeof(colors);
        os_markredraw(layer.index);
        return true;
    }
    return false;
}

/**
 * @brief Mouse event: not used by this application.
 * @param x Pixel x coordinate.
 * @param y Pixel y coordinate.
 * @param flags Event type and modifiers.
 * @return Always false (not handled).
 * @note Not expected to be called: the layer's mouse vector is
 * C64OS_SEC_RTS and the app never enters fullscreen graphics (MC_MOUS).
 */
bool c64os_mouse(unsigned x, char y, char flags)
{
    return false;
}

/**
 * @brief Message handler: menu enquiries and menu actions.
 *
 * MC_MENQ: every menu item is enabled. MC_MNU: "Go Home" quits; other
 * actions are handled as keys by c64os_key.
 *
 * @param cmd Message command (MC_*).
 * @param x Message argument (menu action code for MC_MNU/MC_MENQ).
 * @param handled Set to true when the message was handled.
 * @return MNU_ENABLED for MC_MENQ, otherwise 0.
 */
char c64os_msgcmd(char cmd, char x, bool *handled)
{
    switch (cmd) {
    case MC_MENQ:
        *handled = true;
        return MNU_ENABLED;
    case MC_MNU:
        if (x == ACTION_QUIT) {
            *handled = true;
            os_quitapp();
        } else
            *handled = c64os_key(x);
        break;
    }
    return 0;
}
