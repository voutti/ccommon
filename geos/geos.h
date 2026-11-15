#ifndef OSCAR64_GEOS_H
#define OSCAR64_GEOS_H

/* Use -n -tf=bin -rt=<path>/geos.c; add GEOS_C128_80 with -tm=c128. */
typedef void (*GeosAction)(void);

struct window {
    char top;
    char bottom;
    unsigned int left;
    unsigned int right;
};

union menu_target {
    GeosAction action;
    const void *submenu;
};

struct menuitem {
    const char *name;
    char type;
    union menu_target target;
};

struct menu {
    struct window bounds;
    char number;
    struct menuitem items[12];
};

struct icondef {
    const char *picture;
    char x;
    char y;
    char width;
    char height;
    GeosAction action;
};

struct iconpic {
    const char *picture;
    char x;
    char y;
    char width;
    char height;
};

struct icontab {
    char number;
    unsigned int mouse_x;
    char mouse_y;
    struct icondef icons[25];
};

#define MENU_ACTION 0x00
#define SUB_MENU 0x80
#define HORIZONTAL 0x00
#define VERTICAL 0x80

/* GEOS enters these thunks, never an ordinary C handler directly. */
void GeosCallbackEnter(void);
void GeosCallbackLeave(void);
extern char geos_callback_active;
/**
 * @brief Define a kernel-safe thunk named handler_geos for a C event handler.
 * @param handler C function name with signature void handler(void).
 * @note Register the generated thunk, not the ordinary C function, with GEOS.
 * The thunk preserves CPU registers/flags and prevents nested entry into C.
 */
#define GEOS_CALLBACK(handler) \
    void handler(void); \
    void handler##_geos(void) { \
        __asm volatile { php } \
        __asm volatile { sei } \
        __asm volatile { pha } \
        __asm volatile { txa } \
        __asm volatile { pha } \
        __asm volatile { tya } \
        __asm volatile { pha } \
        __asm volatile { jsr GeosCallbackEnter } \
        __asm volatile { jsr handler } \
        __asm volatile { jsr GeosCallbackLeave } \
        __asm volatile { pla } \
        __asm volatile { tay } \
        __asm volatile { pla } \
        __asm volatile { tax } \
        __asm volatile { pla } \
        __asm volatile { plp } \
    }

void GeosClearScreen(void);
void GeosClearArea(const struct window *area);
void GeosFrameArea(const struct window *area);
void GeosFillArea(const struct window *area);
void BitmapUp(const struct iconpic *picture);
void PutString(const char *text, char y, unsigned int x);
void DoMenu(const struct menu *table);
void RecoverMenu(void);
void DoIcons(const struct icontab *table);
void ExitOnKey(void);
void MainLoop(void);
void EnterDeskTop(void);
void GeosSetIdleAction(GeosAction action);
void GeosSetSecondAction(GeosAction action);
void GeosSetOtherPressAction(GeosAction action);
void GeosGetMousePosition(unsigned int *x, char *y);
char GeosMessage(const char *line1, const char *line2);
char GeosConfirm(const char *line1, const char *line2);
char GeosInput(const char *line1, const char *line2, char *buffer, char maximum);
char GeosReadData(const char *name, char *buffer, unsigned int length);
char GeosWriteData(const char *name, const char *buffer, unsigned int length);
char GeosDeleteFile(const char *name);

#define GEOS_OK 1
#define GEOS_CANCEL 2
#define GEOS_YES 3
#define GEOS_NO 4
#define GEOS_FILE_NOT_FOUND 5
#define GEOS_DATA_MISMATCH 254

#endif
