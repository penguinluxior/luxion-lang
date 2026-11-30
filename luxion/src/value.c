#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "value.h"

static char *copy_string(const char *source)
{
    size_t length;
    char *copy;

    if (!source)
        return NULL;
    length = strlen(source);
    if (length == SIZE_MAX)
        return NULL;
    copy = malloc(length + 1);
    if (copy)
        memcpy(copy, source, length + 1);
    return copy;
}

void luxion_value_init(LuxionValue *value)
{
    if (!value)
        return;
    value->type = LUXION_VALUE_INTEGER;
    value->as.integer = 0;
}

void luxion_value_destroy(LuxionValue *value)
{
    if (!value)
        return;
    if (value->type == LUXION_VALUE_STRING)
        free(value->as.string);
    luxion_value_init(value);
}

void luxion_value_set_integer(LuxionValue *value, int64_t number)
{
    if (!value)
        return;
    luxion_value_destroy(value);
    value->type = LUXION_VALUE_INTEGER;
    value->as.integer = number;
}

void luxion_value_set_float(LuxionValue *value, double number)
{
    if (!value)
        return;
    luxion_value_destroy(value);
    value->type = LUXION_VALUE_FLOAT;
    value->as.floating = number;
}

void luxion_value_set_boolean(LuxionValue *value, int boolean)
{
    if (!value)
        return;
    luxion_value_destroy(value);
    value->type = LUXION_VALUE_BOOLEAN;
    value->as.boolean = boolean != 0;
}

int luxion_value_set_string(LuxionValue *value, const char *string)
{
    char *copy;
    if (!value || !string)
        return -1;
    copy = copy_string(string);
    if (!copy)
        return -1;
    luxion_value_destroy(value);
    value->type = LUXION_VALUE_STRING;
    value->as.string = copy;
    return 0;
}

int luxion_value_copy(LuxionValue *destination, const LuxionValue *source)
{
    if (!destination || !source)
        return -1;
    switch (source->type) {
        case LUXION_VALUE_INTEGER:
            luxion_value_set_integer(destination, source->as.integer);
            return 0;
        case LUXION_VALUE_FLOAT:
            luxion_value_set_float(destination, source->as.floating);
            return 0;
        case LUXION_VALUE_BOOLEAN:
            luxion_value_set_boolean(destination, source->as.boolean);
            return 0;
        case LUXION_VALUE_STRING:
            return luxion_value_set_string(destination, source->as.string);
    }
    return -1;
}

int luxion_value_to_string(const LuxionValue *value, char **text_out)
{
    char buffer[128];
    int written;
    char *copy;

    if (!value || !text_out)
        return -1;
    *text_out = NULL;

    switch (value->type) {
        case LUXION_VALUE_INTEGER:
            written = snprintf(buffer, sizeof buffer, "%" PRId64,
                               value->as.integer);
            break;
        case LUXION_VALUE_FLOAT:
            written = snprintf(buffer, sizeof buffer, "%.15g",
                               value->as.floating);
            break;
        case LUXION_VALUE_BOOLEAN:
            written = snprintf(buffer, sizeof buffer, "%s",
                               value->as.boolean ? "true" : "false");
            break;
        case LUXION_VALUE_STRING:
            copy = copy_string(value->as.string);
            if (!copy)
                return -1;
            *text_out = copy;
            return 0;
        default:
            return -1;
    }

    if (written < 0 || (size_t)written >= sizeof buffer)
        return -1;
    copy = copy_string(buffer);
    if (!copy)
        return -1;
    *text_out = copy;
    return 0;
}

int luxion_value_is_numeric(const LuxionValue *value)
{
    return value && (value->type == LUXION_VALUE_INTEGER ||
                     value->type == LUXION_VALUE_FLOAT);
}

double luxion_value_as_double(const LuxionValue *value)
{
    if (!value)
        return 0.0;
    if (value->type == LUXION_VALUE_INTEGER)
        return (double)value->as.integer;
    if (value->type == LUXION_VALUE_FLOAT)
        return value->as.floating;
    return 0.0;
}
