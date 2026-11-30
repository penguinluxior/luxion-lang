#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "runtime.h"

int run_program(const char *source)
{
    int line = 1;
    const char *p = source;

    while (*p) {

        while (*p && isspace((unsigned char)*p)) {
            if (*p == '\n')
                line++;
            p++;
        }

        if (!*p)
            break;

        if (strncmp(p, "say", 3) == 0 &&
            isspace((unsigned char)p[3])) {

            p += 3;

            while (*p && isspace((unsigned char)*p) && *p != '\n')
                p++;

            if (*p != '"') {
                fprintf(stderr,
                    "LUXION ERROR [line %d]: Expected string after say\n",
                    line);
                return 1;
            }

            p++;

            while (*p && *p != '"' && *p != '\n') {
                putchar(*p);
                p++;
            }

            if (*p != '"') {
                fprintf(stderr,
                    "\nLUXION ERROR [line %d]: Unclosed string\n",
                    line);
                return 1;
            }

            putchar('\n');
            p++;
            continue;
        }

        if (strncmp(p, "end", 3) == 0 &&
            isspace((unsigned char)p[3])) {
            p += 3;

            while (*p && isspace((unsigned char)*p) && *p != '\n')
                p++;

            if (*p != '0') {
                fprintf(stderr,
                    "LUXION ERROR [line %d]: Expected exit code 0\n",
                    line);
                return 1;
            }

            return 0;
        }

        fprintf(stderr,
            "LUXION ERROR [line %d]: Unknown instruction\n",
            line);

        return 1;
    }

    return 0;
}
