#include "stddef.h"
#include "_string.h"
#include "string.h"

char *strtok(char *str, const char *delim)
{
    static char *saved;   // static pointer to maintain state
    char *token_start;
    char *d;

    // If str == NULL, continue from saved
    if (str == NULL)
    {
        str = saved;
        if (str == NULL) return NULL;  // no more tokens
    }

    // Skip leading delimiters
    while (*str)
    {
        for (d = (char*)delim; *d; d++)
        {
            if (*str == *d)
            {
                str++;
                goto skip_delim;
            }
        }
        break;
    skip_delim: ;
    }

    if (*str == '\0')
    {
        saved = NULL;
        return NULL;
    }

    // Mark start of token
    token_start = str;

    // Find end of token
    while (*str)
    {
        for (d = (char*)delim; *d; d++)
        {
            if (*str == *d)
            {
                *str = '\0';      // terminate token
                saved = str + 1;  // save for next call
                return token_start;
            }
        }
        str++;
    }

    // End of string: last token
    saved = NULL;
    return token_start;
}

/* --------------------------------------------------------------- */

int strcasecmp(const char * ptr1, const char * ptr2)
{
    unsigned char c1, c2;

    while (*ptr1 && *ptr2)
    {
        c1 = (unsigned char)tolower((unsigned char)*ptr1);
        c2 = (unsigned char)tolower((unsigned char)*ptr2);

        if (c1 != c2)
            return c1 - c2;

        ptr1++;
        ptr2++;
    }

    return 0;
}
