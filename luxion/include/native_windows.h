#ifndef LUXION_NATIVE_WINDOWS_H
#define LUXION_NATIVE_WINDOWS_H

#include <stddef.h>
#include "value.h"

int native_windows_is_known(const char *name);

/* Returns 0 on success, 1 when unknown, and -1 on runtime error. */
int native_windows_call(const char *name,
                        const LuxionValue *arguments,
                        size_t argument_count,
                        LuxionValue *result,
                        char *error,
                        size_t error_size);

#endif
