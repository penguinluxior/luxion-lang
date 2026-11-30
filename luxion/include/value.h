#ifndef LUXION_VALUE_H
#define LUXION_VALUE_H

#include <stdint.h>

typedef enum {
    LUXION_VALUE_INTEGER,
    LUXION_VALUE_FLOAT,
    LUXION_VALUE_BOOLEAN,
    LUXION_VALUE_STRING
} LuxionValueType;

typedef struct {
    LuxionValueType type;
    union {
        int64_t integer;
        double floating;
        int boolean;
        char *string;
    } as;
} LuxionValue;

void luxion_value_init(LuxionValue *value);
void luxion_value_destroy(LuxionValue *value);
void luxion_value_set_integer(LuxionValue *value, int64_t number);
void luxion_value_set_float(LuxionValue *value, double number);
void luxion_value_set_boolean(LuxionValue *value, int boolean);
int luxion_value_set_string(LuxionValue *value, const char *string);
int luxion_value_copy(LuxionValue *destination, const LuxionValue *source);
int luxion_value_to_string(const LuxionValue *value, char **text_out);
int luxion_value_is_numeric(const LuxionValue *value);
double luxion_value_as_double(const LuxionValue *value);

#endif
