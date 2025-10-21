#ifndef __STRING_H__
#define __STRING_H__

#pragma compile("_string.c")

// Some missing standard functions that are not, yet included in oscar64.

char    *strtok(char *str, const char *delim);
int     strcasecmp(const char * ptr1, const char * ptr2);

#endif //__STRING_H__

