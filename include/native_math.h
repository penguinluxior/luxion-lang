#ifndef LUXION_NATIVE_MATH_H
#define LUXION_NATIVE_MATH_H

#include <stddef.h>
#include "value.h"

int native_math_is_known(const char *name);

/* Returns 0 on success, 1 when the function is unknown, and -1 on error. */
int native_math_call(const char *name,
                     const LuxionValue *arguments,
                     size_t argument_count,
                     LuxionValue *result,
                     char *error,
                     size_t error_size);

#endif
