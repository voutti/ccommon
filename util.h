#ifndef UTIL_HEADER__
#define UTIL_HEADER__

#pragma compile("util.c")

#define POKE(addr, val)    (*(volatile unsigned char*) (addr) = (val))
#define PEEK(addr)         (*(volatile unsigned char*) (addr))

#define CHARCODE_LOWER_CASE         14
#define CHARCODE_UPPER_CASE         142
#define CHARCODE_REVERSE_ON         18
#define CHARCODE_REVERSE_OFF        146
#define CHARCODE_CLRSCR             147

#define NTSC                        0
#define PAL                         1

#ifndef MIN
#define MIN(a,b) (((a)<(b))?(a):(b))
#endif

#ifndef MAX
#define MAX(a,b) (((a)>(b))?(a):(b))
#endif

void delay_ms(unsigned int ms);

#endif // UTIL_HEADER__