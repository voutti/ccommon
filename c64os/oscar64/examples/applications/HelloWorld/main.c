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

void c64os_init(void)
{
    os_layerpush(&layer);
}

void c64os_willquit(void)
{
}

void c64os_draw(void)
{
    /* Rows 0 and 24 belong to the menu bar and status bar. */
    c64os_clear_text(C_LGREY, ' ');
    c64os_put_text(11, 13, colors[color_index], p"Hello, World!");
    c64os_put_text(14, 8, C_MGREY, p"C  change color");
    c64os_put_text(15, 8, C_MGREY, p"Menu: Go Home to quit");
}

void c64os_tick(void)
{
}

bool c64os_key(char petscii)
{
    if (petscii == ACTION_COLOR) {
        color_index = (color_index + 1) % sizeof(colors);
        os_markredraw(layer.index);
        return true;
    }
    return false;
}

bool c64os_mouse(unsigned x, char y, char flags)
{
    return false;
}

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
