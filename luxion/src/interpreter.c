#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "interpreter.h"
#include "lexer.h"
#include "native_math.h"
#include "native_windows.h"
#include "value.h"

typedef struct {
    char *name;
    LuxionValue value;
    int read_only;
} Variable;

typedef struct {
    Variable *items;
    size_t count;
    size_t capacity;
    unsigned int native_libraries;
} Environment;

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

static Variable *environment_find(Environment *environment, const char *name)
{
    size_t i;
    for (i = 0; i < environment->count; ++i) {
        if (strcmp(environment->items[i].name, name) == 0)
            return &environment->items[i];
    }
    return NULL;
}

static const Variable *environment_find_const(const Environment *environment,
                                              const char *name)
{
    size_t i;
    for (i = 0; i < environment->count; ++i) {
        if (strcmp(environment->items[i].name, name) == 0)
            return &environment->items[i];
    }
    return NULL;
}

static int environment_set(Environment *environment, const char *name,
                           const LuxionValue *value, int read_only)
{
    Variable *existing;
    LuxionValue replacement;
    if (!environment || !name || !value)
        return -1;
    existing = environment_find(environment, name);
    if (existing && existing->read_only)
        return -2;
    luxion_value_init(&replacement);
    if (luxion_value_copy(&replacement, value) < 0)
        return -1;
    if (existing) {
        luxion_value_destroy(&existing->value);
        existing->value = replacement;
        existing->read_only = read_only;
        return 0;
    }

    if (environment->count == environment->capacity) {
        size_t new_capacity = environment->capacity
                                  ? environment->capacity * 2 : 8;
        Variable *new_items;
        if (new_capacity < environment->capacity ||
            new_capacity > SIZE_MAX / sizeof *new_items) {
            luxion_value_destroy(&replacement);
            return -1;
        }
        new_items = realloc(environment->items,
                            new_capacity * sizeof *new_items);
        if (!new_items) {
            luxion_value_destroy(&replacement);
            return -1;
        }
        environment->items = new_items;
        environment->capacity = new_capacity;
    }
    environment->items[environment->count].name = copy_string(name);
    if (!environment->items[environment->count].name) {
        luxion_value_destroy(&replacement);
        return -1;
    }
    environment->items[environment->count].value = replacement;
    environment->items[environment->count].read_only = read_only;
    environment->count++;
    return 0;
}

static void environment_destroy(Environment *environment)
{
    size_t i;
    for (i = 0; i < environment->count; ++i) {
        free(environment->items[i].name);
        luxion_value_destroy(&environment->items[i].value);
    }
    free(environment->items);
    environment->items = NULL;
    environment->count = 0;
    environment->capacity = 0;
}

static int set_error(char *error, size_t size, const char *message)
{
    if (error && size > 0)
        snprintf(error, size, "%s", message);
    return -1;
}

static int integer_add(int64_t left, int64_t right, int64_t *result)
{
    if ((right > 0 && left > INT64_MAX - right) ||
        (right < 0 && left < INT64_MIN - right))
        return -1;
    *result = left + right;
    return 0;
}

static int integer_subtract(int64_t left, int64_t right, int64_t *result)
{
    if ((right < 0 && left > INT64_MAX + right) ||
        (right > 0 && left < INT64_MIN + right))
        return -1;
    *result = left - right;
    return 0;
}

static int integer_multiply(int64_t left, int64_t right, int64_t *result)
{
    if (left == 0 || right == 0) {
        *result = 0;
        return 0;
    }
    if (left == -1 && right == INT64_MIN)
        return -1;
    if (right == -1 && left == INT64_MIN)
        return -1;
    if (left > 0) {
        if (right > 0) {
            if (left > INT64_MAX / right)
                return -1;
        } else if (right < INT64_MIN / left) {
            return -1;
        }
    } else {
        if (right > 0) {
            if (left < INT64_MIN / right)
                return -1;
        } else if (right < INT64_MAX / left) {
            return -1;
        }
    }
    *result = left * right;
    return 0;
}

static int evaluate_expression(const Expression *expression,
                               Environment *environment,
                               LuxionValue *result,
                               char *error, size_t error_size);

static int parse_numeric_string(const char *text, LuxionValue *result,
                                char *error, size_t error_size)
{
    const char *start;
    const char *finish;
    char *number_text;
    char *parse_end;
    size_t length;
    size_t i = 0;
    int digits_before = 0;
    int digits_after = 0;
    int has_fraction = 0;
    int has_exponent = 0;
    long long integer_value;
    double floating_value;

    if (!text)
        return set_error(error, error_size, "to_number requires a string");
    start = text;
    while (*start && isspace((unsigned char)*start))
        start++;
    finish = text + strlen(text);
    while (finish > start && isspace((unsigned char)finish[-1]))
        finish--;
    if (finish == start)
        return set_error(error, error_size,
                         "Cannot convert an empty string to a number");

    length = (size_t)(finish - start);
    if (length == SIZE_MAX)
        return set_error(error, error_size, "Number string is too long");
    number_text = malloc(length + 1);
    if (!number_text)
        return set_error(error, error_size, "Out of memory");
    memcpy(number_text, start, length);
    number_text[length] = '\0';

    if (number_text[i] == '+' || number_text[i] == '-')
        i++;
    while (isdigit((unsigned char)number_text[i])) {
        digits_before++;
        i++;
    }
    if (number_text[i] == '.') {
        has_fraction = 1;
        i++;
        while (isdigit((unsigned char)number_text[i])) {
            digits_after++;
            i++;
        }
    }
    if (digits_before == 0 && digits_after == 0) {
        free(number_text);
        return set_error(error, error_size,
                         "Cannot convert text to a number: expected decimal digits");
    }
    if (number_text[i] == 'e' || number_text[i] == 'E') {
        int exponent_digits = 0;
        has_exponent = 1;
        i++;
        if (number_text[i] == '+' || number_text[i] == '-')
            i++;
        while (isdigit((unsigned char)number_text[i])) {
            exponent_digits++;
            i++;
        }
        if (exponent_digits == 0) {
            free(number_text);
            return set_error(error, error_size,
                             "Cannot convert text to a number: invalid exponent");
        }
    }
    if (number_text[i] != '\0') {
        free(number_text);
        return set_error(error, error_size,
                         "Cannot convert text to a number: invalid characters");
    }

    if (!has_fraction && !has_exponent) {
        errno = 0;
        integer_value = strtoll(number_text, &parse_end, 10);
        if (errno == 0 && parse_end && *parse_end == '\0') {
            luxion_value_set_integer(result, (int64_t)integer_value);
            free(number_text);
            return 0;
        }
        if (errno != ERANGE) {
            free(number_text);
            return set_error(error, error_size,
                             "Cannot convert text to a number");
        }
    }

    errno = 0;
    floating_value = strtod(number_text, &parse_end);
    if (!parse_end || *parse_end != '\0' || errno == ERANGE ||
        !isfinite(floating_value)) {
        free(number_text);
        return set_error(error, error_size,
                         "Number is outside the supported numeric range");
    }
    luxion_value_set_float(result, floating_value);
    free(number_text);
    return 0;
}

static int evaluate_to_number(const LuxionValue *argument,
                              LuxionValue *result,
                              char *error, size_t error_size)
{
    if (luxion_value_is_numeric(argument))
        return luxion_value_copy(result, argument);
    if (argument->type == LUXION_VALUE_STRING)
        return parse_numeric_string(argument->as.string, result,
                                    error, error_size);
    return set_error(error, error_size,
                     "to_number accepts only a string or numeric value");
}

static int evaluate_call(const Expression *expression,
                         Environment *environment,
                         LuxionValue *result,
                         char *error, size_t error_size)
{
    size_t i;
    LuxionValue *arguments = NULL;
    int call_status;

    if (expression->as.call.count > 0) {
        if (expression->as.call.count > SIZE_MAX / sizeof *arguments)
            return set_error(error, error_size,
                             "Too many function arguments");
        arguments = calloc(expression->as.call.count, sizeof *arguments);
        if (!arguments)
            return set_error(error, error_size, "Out of memory");
    }

    for (i = 0; i < expression->as.call.count; ++i) {
        luxion_value_init(&arguments[i]);
        if (evaluate_expression(expression->as.call.arguments[i],
                                environment, &arguments[i],
                                error, error_size) < 0) {
            size_t j;
            for (j = 0; j <= i; ++j)
                luxion_value_destroy(&arguments[j]);
            free(arguments);
            return -1;
        }
    }

    if (strcmp(expression->as.call.name, "to_number") == 0) {
        if (expression->as.call.count != 1) {
            if (error && error_size > 0)
                snprintf(error, error_size,
                         "to_number expects exactly one argument");
            for (i = 0; i < expression->as.call.count; ++i)
                luxion_value_destroy(&arguments[i]);
            free(arguments);
            return -1;
        }
        call_status = evaluate_to_number(&arguments[0], result,
                                        error, error_size);
        for (i = 0; i < expression->as.call.count; ++i)
            luxion_value_destroy(&arguments[i]);
        free(arguments);
        return call_status;
    }

    if (native_windows_is_known(expression->as.call.name)) {
        if (!(environment->native_libraries & LUXION_NATIVE_LIBRARY_WINDOWS)) {
            if (error && error_size > 0)
                snprintf(error, error_size,
                         "Window function '%s' requires #include <windows.l>",
                         expression->as.call.name);
            for (i = 0; i < expression->as.call.count; ++i)
                luxion_value_destroy(&arguments[i]);
            free(arguments);
            return -1;
        }
        call_status = native_windows_call(expression->as.call.name,
                                          arguments,
                                          expression->as.call.count,
                                          result, error, error_size);
        for (i = 0; i < expression->as.call.count; ++i)
            luxion_value_destroy(&arguments[i]);
        free(arguments);
        return call_status;
    }

    if (native_math_is_known(expression->as.call.name) &&
        !(environment->native_libraries & LUXION_NATIVE_LIBRARY_MATH)) {
        if (error && error_size > 0)
            snprintf(error, error_size,
                     "Math function '%s' requires #include <maths.l>",
                     expression->as.call.name);
        for (i = 0; i < expression->as.call.count; ++i)
            luxion_value_destroy(&arguments[i]);
        free(arguments);
        return -1;
    }

    call_status = native_math_call(expression->as.call.name,
                                   arguments, expression->as.call.count,
                                   result, error, error_size);
    for (i = 0; i < expression->as.call.count; ++i)
        luxion_value_destroy(&arguments[i]);
    free(arguments);

    if (call_status == 1) {
        if (error && error_size > 0)
            snprintf(error, error_size, "Unknown function '%.180s'",
                     expression->as.call.name);
        return -1;
    }
    return call_status;
}

static int evaluate_unary(const Expression *expression,
                          Environment *environment,
                          LuxionValue *result,
                          char *error, size_t error_size)
{
    LuxionValue operand;
    int status;
    luxion_value_init(&operand);
    status = evaluate_expression(expression->as.unary.operand,
                                 environment, &operand, error, error_size);
    if (status < 0) {
        luxion_value_destroy(&operand);
        return -1;
    }
    if (!luxion_value_is_numeric(&operand)) {
        luxion_value_destroy(&operand);
        return set_error(error, error_size,
                         "Unary arithmetic requires a number");
    }
    if (expression->as.unary.op == EXPR_UNARY_PLUS) {
        status = luxion_value_copy(result, &operand);
    } else if (operand.type == LUXION_VALUE_INTEGER) {
        if (operand.as.integer == INT64_MIN) {
            luxion_value_destroy(&operand);
            return set_error(error, error_size,
                             "Integer negation is out of range");
        }
        luxion_value_set_integer(result, -operand.as.integer);
        status = 0;
    } else {
        luxion_value_set_float(result, -operand.as.floating);
        status = 0;
    }
    luxion_value_destroy(&operand);
    return status;
}

static int is_comparison_operator(ExpressionBinaryOperator op)
{
    return op == EXPR_EQUAL || op == EXPR_NOT_EQUAL ||
           op == EXPR_GREATER || op == EXPR_LESS ||
           op == EXPR_GREATER_EQUAL || op == EXPR_LESS_EQUAL;
}

static int evaluate_comparison(ExpressionBinaryOperator op,
                               const LuxionValue *left,
                               const LuxionValue *right,
                               LuxionValue *result,
                               char *error, size_t error_size)
{
    int comparison = 0;
    int equal = 0;

    if (op == EXPR_EQUAL || op == EXPR_NOT_EQUAL) {
        if (luxion_value_is_numeric(left) && luxion_value_is_numeric(right)) {
            if (left->type == LUXION_VALUE_INTEGER &&
                right->type == LUXION_VALUE_INTEGER)
                equal = left->as.integer == right->as.integer;
            else
                equal = luxion_value_as_double(left) ==
                        luxion_value_as_double(right);
        } else if (left->type == right->type) {
            switch (left->type) {
                case LUXION_VALUE_STRING:
                    equal = strcmp(left->as.string, right->as.string) == 0;
                    break;
                case LUXION_VALUE_BOOLEAN:
                    equal = left->as.boolean == right->as.boolean;
                    break;
                case LUXION_VALUE_INTEGER:
                case LUXION_VALUE_FLOAT:
                    break;
            }
        }
        luxion_value_set_boolean(result,
            op == EXPR_EQUAL ? equal : !equal);
        return 0;
    }

    if (!luxion_value_is_numeric(left) ||
        !luxion_value_is_numeric(right))
        return set_error(error, error_size,
                         "Relational comparisons require numeric values");

    if (left->type == LUXION_VALUE_INTEGER &&
        right->type == LUXION_VALUE_INTEGER) {
        if (left->as.integer < right->as.integer) comparison = -1;
        else if (left->as.integer > right->as.integer) comparison = 1;
    } else {
        double a = luxion_value_as_double(left);
        double b = luxion_value_as_double(right);
        if (a < b) comparison = -1;
        else if (a > b) comparison = 1;
    }

    switch (op) {
        case EXPR_GREATER: luxion_value_set_boolean(result, comparison > 0); break;
        case EXPR_LESS: luxion_value_set_boolean(result, comparison < 0); break;
        case EXPR_GREATER_EQUAL: luxion_value_set_boolean(result, comparison >= 0); break;
        case EXPR_LESS_EQUAL: luxion_value_set_boolean(result, comparison <= 0); break;
        case EXPR_EQUAL:
        case EXPR_NOT_EQUAL:
        case EXPR_ADD:
        case EXPR_SUBTRACT:
        case EXPR_MULTIPLY:
        case EXPR_DIVIDE:
        case EXPR_MODULO:
            return set_error(error, error_size,
                             "Invalid relational comparison operator");
    }
    return 0;
}

static int evaluate_binary(const Expression *expression,
                           Environment *environment,
                           LuxionValue *result,
                           char *error, size_t error_size)
{
    LuxionValue left, right;
    int status = -1;
    int both_integer;
    int64_t integer_result = 0;
    double a, b, floating_result = 0.0;

    luxion_value_init(&left);
    luxion_value_init(&right);
    if (evaluate_expression(expression->as.binary.left, environment,
                            &left, error, error_size) < 0)
        goto done;
    if (evaluate_expression(expression->as.binary.right, environment,
                            &right, error, error_size) < 0)
        goto done;
    if (is_comparison_operator(expression->as.binary.op)) {
        status = evaluate_comparison(expression->as.binary.op, &left, &right,
                                     result, error, error_size);
        goto done;
    }
    if (!luxion_value_is_numeric(&left) || !luxion_value_is_numeric(&right)) {
        set_error(error, error_size,
                  "Arithmetic operators require numeric values");
        goto done;
    }

    both_integer = left.type == LUXION_VALUE_INTEGER &&
                   right.type == LUXION_VALUE_INTEGER;
    a = luxion_value_as_double(&left);
    b = luxion_value_as_double(&right);

    if (both_integer && expression->as.binary.op != EXPR_DIVIDE) {
        switch (expression->as.binary.op) {
            case EXPR_ADD:
                if (integer_add(left.as.integer, right.as.integer,
                                &integer_result) < 0)
                    set_error(error, error_size, "Integer addition overflow");
                else {
                    luxion_value_set_integer(result, integer_result);
                    status = 0;
                }
                break;
            case EXPR_SUBTRACT:
                if (integer_subtract(left.as.integer, right.as.integer,
                                     &integer_result) < 0)
                    set_error(error, error_size, "Integer subtraction overflow");
                else {
                    luxion_value_set_integer(result, integer_result);
                    status = 0;
                }
                break;
            case EXPR_MULTIPLY:
                if (integer_multiply(left.as.integer, right.as.integer,
                                     &integer_result) < 0)
                    set_error(error, error_size, "Integer multiplication overflow");
                else {
                    luxion_value_set_integer(result, integer_result);
                    status = 0;
                }
                break;
            case EXPR_MODULO:
                if (right.as.integer == 0) {
                    set_error(error, error_size, "Modulo by zero");
                } else {
                    if (left.as.integer == INT64_MIN &&
                        right.as.integer == -1)
                        integer_result = 0;
                    else
                        integer_result = left.as.integer % right.as.integer;
                    luxion_value_set_integer(result, integer_result);
                    status = 0;
                }
                break;
            case EXPR_DIVIDE:
            case EXPR_EQUAL:
            case EXPR_NOT_EQUAL:
            case EXPR_GREATER:
            case EXPR_LESS:
            case EXPR_GREATER_EQUAL:
            case EXPR_LESS_EQUAL:
                set_error(error, error_size, "Invalid arithmetic operator");
                break;
        }
        goto done;
    }

    switch (expression->as.binary.op) {
        case EXPR_ADD: floating_result = a + b; break;
        case EXPR_SUBTRACT: floating_result = a - b; break;
        case EXPR_MULTIPLY: floating_result = a * b; break;
        case EXPR_DIVIDE:
            if (b == 0.0) {
                set_error(error, error_size, "Division by zero");
                goto done;
            }
            floating_result = a / b;
            break;
        case EXPR_MODULO:
            if (b == 0.0) {
                set_error(error, error_size, "Modulo by zero");
                goto done;
            }
            floating_result = fmod(a, b);
            break;
        case EXPR_EQUAL:
        case EXPR_NOT_EQUAL:
        case EXPR_GREATER:
        case EXPR_LESS:
        case EXPR_GREATER_EQUAL:
        case EXPR_LESS_EQUAL:
            set_error(error, error_size, "Invalid arithmetic operator");
            goto done;
    }
    if (!isfinite(floating_result)) {
        set_error(error, error_size,
                  "Floating-point result is not finite or is out of range");
        goto done;
    }
    luxion_value_set_float(result, floating_result);
    status = 0;

done:
    luxion_value_destroy(&left);
    luxion_value_destroy(&right);
    return status;
}

static int evaluate_expression(const Expression *expression,
                               Environment *environment,
                               LuxionValue *result,
                               char *error, size_t error_size)
{
    const Variable *variable;
    if (!expression)
        return set_error(error, error_size, "Invalid expression");

    switch (expression->type) {
        case EXPR_INTEGER:
            luxion_value_set_integer(result, expression->as.integer);
            return 0;
        case EXPR_FLOAT:
            luxion_value_set_float(result, expression->as.floating);
            return 0;
        case EXPR_BOOLEAN:
            luxion_value_set_boolean(result, expression->as.boolean);
            return 0;
        case EXPR_STRING:
            if (luxion_value_set_string(result, expression->as.string) < 0)
                return set_error(error, error_size, "Out of memory");
            return 0;
        case EXPR_VARIABLE:
            variable = environment_find_const(environment,
                                              expression->as.variable);
            if (!variable) {
                if (error && error_size > 0)
                    snprintf(error, error_size, "Unknown variable '%s'",
                             expression->as.variable);
                return -1;
            }
            return luxion_value_copy(result, &variable->value);
        case EXPR_UNARY:
            return evaluate_unary(expression, environment, result,
                                  error, error_size);
        case EXPR_BINARY:
            return evaluate_binary(expression, environment, result,
                                   error, error_size);
        case EXPR_CALL:
            return evaluate_call(expression, environment, result,
                                 error, error_size);
    }
    return set_error(error, error_size, "Unsupported expression");
}

static int print_value(const LuxionValue *value)
{
    char *text = NULL;
    int status;
    if (luxion_value_to_string(value, &text) < 0)
        return -1;
    status = fputs(text, stdout) == EOF ? -1 : 0;
    free(text);
    return status;
}

static int valid_variable_name(const char *start, size_t length)
{
    size_t i;
    if (length == 0 || !(isalpha((unsigned char)start[0]) || start[0] == '_'))
        return 0;
    for (i = 1; i < length; ++i) {
        if (!(isalnum((unsigned char)start[i]) || start[i] == '_'))
            return 0;
    }
    return 1;
}

static int print_interpolated(const char *text, Environment *environment,
                              char *error, size_t error_size)
{
    const char *cursor = text;
    while (*cursor) {
        const char *open = strchr(cursor, '{');
        const char *close;
        if (!open) {
            if (fputs(cursor, stdout) == EOF)
                return set_error(error, error_size, "Output error");
            return 0;
        }
        if (open > cursor && fwrite(cursor, 1, (size_t)(open - cursor), stdout)
                                 != (size_t)(open - cursor))
            return set_error(error, error_size, "Output error");
        close = strchr(open + 1, '}');
        if (!close) {
            if (fputs(open, stdout) == EOF)
                return set_error(error, error_size, "Output error");
            return 0;
        }
        if (close == open + 1) {
            if (fwrite(open, 1, 2, stdout) != 2)
                return set_error(error, error_size, "Output error");
            cursor = close + 1;
            continue;
        }
        if (valid_variable_name(open + 1, (size_t)(close - open - 1))) {
            char name[TOKEN_VALUE_MAX];
            size_t length = (size_t)(close - open - 1);
            const Variable *variable;
            if (length >= sizeof name)
                return set_error(error, error_size,
                                 "Interpolated variable name is too long");
            memcpy(name, open + 1, length);
            name[length] = '\0';
            variable = environment_find_const(environment, name);
            if (!variable) {
                if (error && error_size > 0)
                    snprintf(error, error_size,
                             "Unknown variable '%.160s' in string interpolation", name);
                return -1;
            }
            if (print_value(&variable->value) < 0)
                return set_error(error, error_size, "Output error");
        } else {
            size_t length = (size_t)(close - open + 1);
            if (fwrite(open, 1, length, stdout) != length)
                return set_error(error, error_size, "Output error");
        }
        cursor = close + 1;
    }
    return 0;
}

/*
 * Read one complete line without imposing an arbitrary input-size limit.
 * Returns 0 on success and -1 on EOF-before-any-input, I/O error, invalid
 * embedded NUL, or allocation failure. The returned string is heap-owned.
 */
static int read_input_line(char **line_out, char *error, size_t error_size)
{
    char *buffer = NULL;
    size_t length = 0;
    size_t capacity = 0;
    int ended_with_newline = 0;

    if (!line_out)
        return set_error(error, error_size, "Invalid input destination");
    *line_out = NULL;

    for (;;) {
        int ch = fgetc(stdin);
        size_t required;

        if (ch == EOF) {
            if (ferror(stdin)) {
                free(buffer);
                return set_error(error, error_size,
                                 "Input error while reading standard input");
            }
            if (length == 0) {
                free(buffer);
                return set_error(error, error_size,
                                 "End of input while waiting for input");
            }
            break; /* A final line does not need a trailing newline. */
        }
        if (ch == '\n') {
            ended_with_newline = 1;
            break;
        }
        if (ch == '\0') {
            free(buffer);
            return set_error(error, error_size,
                             "Input contains a NUL byte");
        }
        if (length > SIZE_MAX - 2) {
            free(buffer);
            return set_error(error, error_size, "Input line is too large");
        }
        required = length + 2; /* New character plus terminating NUL. */
        if (required > capacity) {
            size_t new_capacity = capacity ? capacity : 64;
            char *new_buffer;
            while (new_capacity < required) {
                if (new_capacity > SIZE_MAX / 2) {
                    new_capacity = required;
                    break;
                }
                new_capacity *= 2;
            }
            new_buffer = realloc(buffer, new_capacity);
            if (!new_buffer) {
                free(buffer);
                return set_error(error, error_size, "Out of memory");
            }
            buffer = new_buffer;
            capacity = new_capacity;
        }
        buffer[length++] = (char)ch;
    }

    /* Accept CRLF input while keeping a literal CR inside the line intact. */
    if (ended_with_newline && length > 0 && buffer[length - 1] == '\r')
        length--;
    if (!buffer) {
        buffer = malloc(1);
        if (!buffer)
            return set_error(error, error_size, "Out of memory");
    }
    buffer[length] = '\0';
    *line_out = buffer;
    return 0;
}

static int is_math_constant_assignment(const Node *node)
{
    const char *base;
    const char *name;
    if (!node || node->type != NODE_ASSIGN || !node->source_file)
        return 0;
    base = strrchr(node->source_file, '/');
    base = base ? base + 1 : node->source_file;
    if (strcmp(base, "maths.l") != 0)
        return 0;
    name = node->as.assign.name;
    return strcmp(name, "pi") == 0 || strcmp(name, "e") == 0 ||
           strcmp(name, "tau") == 0;
}

static int report_runtime_error(const Node *node, const char *message)
{
    const char *file = node->source_file ? node->source_file : "<source>";
    if (node->line > 0)
        fprintf(stderr, "%s:%d:%d: runtime error: %s\n",
                file, node->line, node->col, message);
    else
        fprintf(stderr, "%s: runtime error: %s\n", file, message);
    return 1;
}

/* Returns 0 on normal completion, 1 on runtime error, 2 on explicit `end`. */
static int execute_program(const Program *program, Environment *environment,
                           int *exit_code)
{
    int i;

    for (i = 0; i < program->count; ++i) {
        const Node *node = program->nodes[i];
        char error[256] = "";

        switch (node->type) {
            case NODE_SAY:
                if (print_interpolated(node->as.say.text, environment,
                                       error, sizeof error) < 0 ||
                    putchar('\n') == EOF) {
                    if (!error[0])
                        snprintf(error, sizeof error, "Output error");
                    *exit_code = report_runtime_error(node, error);
                    return 1;
                }
                break;
            case NODE_SAY_VARIABLE: {
                const Variable *variable = environment_find_const(
                    environment, node->as.say_variable.name);
                if (!variable) {
                    snprintf(error, sizeof error, "Unknown variable '%s'",
                             node->as.say_variable.name);
                    *exit_code = report_runtime_error(node, error);
                    return 1;
                }
                if (print_value(&variable->value) < 0 || putchar('\n') == EOF) {
                    *exit_code = report_runtime_error(node, "Output error");
                    return 1;
                }
                break;
            }
            case NODE_ASK: {
                char *input_text = NULL;
                LuxionValue input_value;
                int set_status;

                if (print_interpolated(node->as.ask.prompt, environment,
                                       error, sizeof error) < 0 ||
                    fflush(stdout) == EOF) {
                    if (!error[0])
                        snprintf(error, sizeof error, "Output error");
                    *exit_code = report_runtime_error(node, error);
                    return 1;
                }
                if (read_input_line(&input_text, error, sizeof error) < 0) {
                    *exit_code = report_runtime_error(node, error);
                    return 1;
                }

                luxion_value_init(&input_value);
                if (luxion_value_set_string(&input_value, input_text) < 0) {
                    free(input_text);
                    *exit_code = report_runtime_error(node, "Out of memory");
                    return 1;
                }
                free(input_text);

                set_status = environment_set(environment, node->as.ask.name,
                                             &input_value, 0);
                luxion_value_destroy(&input_value);
                if (set_status < 0) {
                    *exit_code = report_runtime_error(node,
                        set_status == -2
                            ? "Cannot reassign a read-only math constant"
                            : "Out of memory");
                    return 1;
                }
                break;
            }
            case NODE_ASSIGN: {
                LuxionValue value;
                int set_status;
                luxion_value_init(&value);
                if (evaluate_expression(node->as.assign.value, environment,
                                        &value, error, sizeof error) < 0) {
                    luxion_value_destroy(&value);
                    *exit_code = report_runtime_error(node, error[0]
                        ? error : "Could not evaluate assignment");
                    return 1;
                }
                set_status = environment_set(
                    environment, node->as.assign.name, &value,
                    is_math_constant_assignment(node));
                if (set_status < 0) {
                    luxion_value_destroy(&value);
                    *exit_code = report_runtime_error(node,
                        set_status == -2
                            ? "Cannot reassign a read-only math constant"
                            : "Out of memory");
                    return 1;
                }
                luxion_value_destroy(&value);
                break;
            }
            case NODE_IF: {
                size_t branch;
                int branch_taken = 0;
                for (branch = 0;
                     branch < node->as.if_statement.branch_count;
                     ++branch) {
                    LuxionValue condition;
                    int nested_status;
                    luxion_value_init(&condition);
                    if (evaluate_expression(
                            node->as.if_statement.branches[branch].condition,
                            environment, &condition, error, sizeof error) < 0) {
                        luxion_value_destroy(&condition);
                        *exit_code = report_runtime_error(node,
                            error[0] ? error : "Could not evaluate if condition");
                        return 1;
                    }
                    if (condition.type != LUXION_VALUE_BOOLEAN) {
                        luxion_value_destroy(&condition);
                        *exit_code = report_runtime_error(
                            node, "If condition must evaluate to a boolean value");
                        return 1;
                    }
                    if (condition.as.boolean) {
                        luxion_value_destroy(&condition);
                        branch_taken = 1;
                        nested_status = execute_program(
                            node->as.if_statement.branches[branch].body,
                            environment, exit_code);
                        if (nested_status != 0)
                            return nested_status;
                        break;
                    }
                    luxion_value_destroy(&condition);
                }
                if (!branch_taken && node->as.if_statement.else_body) {
                    int nested_status = execute_program(
                        node->as.if_statement.else_body, environment, exit_code);
                    if (nested_status != 0)
                        return nested_status;
                }
                break;
            }
            case NODE_END:
                *exit_code = node->as.end.exit_code;
                return 2;
            case NODE_INCLUDE:
                *exit_code = report_runtime_error(
                    node, "Unresolved include reached the interpreter");
                return 1;
        }
    }
    return 0;
}

int interpreter_run(const Program *program)
{
    Environment environment = {0};
    int exit_code = 0;
    int status;

    if (!program)
        return 1;
    environment.native_libraries = program->native_libraries;
    status = execute_program(program, &environment, &exit_code);
    if (status == 1)
        exit_code = 1;
    environment_destroy(&environment);
    return exit_code;
}
