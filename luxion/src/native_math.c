#include <inttypes.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "native_math.h"

static int set_error(char *error, size_t size, const char *message)
{
    if (error && size > 0)
        snprintf(error, size, "%s", message);
    return -1;
}

static int require_arity(const char *name, size_t actual, size_t expected,
                         char *error, size_t error_size)
{
    if (actual == expected)
        return 0;
    if (error && error_size > 0)
        snprintf(error, error_size,
                 "%s() expects %zu argument(s), received %zu",
                 name, expected, actual);
    return -1;
}

static int numeric_argument(const LuxionValue *arguments, size_t index,
                             double *number, char *error, size_t error_size)
{
    if (!luxion_value_is_numeric(&arguments[index])) {
        if (error && error_size > 0)
            snprintf(error, error_size,
                     "Argument %zu must be a number", index + 1);
        return -1;
    }
    *number = luxion_value_as_double(&arguments[index]);
    return 0;
}

static int set_finite_float(LuxionValue *result, double number,
                            char *error, size_t error_size)
{
    if (!isfinite(number))
        return set_error(error, error_size,
                         "Mathematical result is not finite or is out of range");
    luxion_value_set_float(result, number);
    return 0;
}

static int set_integral_result(LuxionValue *result, long double number,
                               char *error, size_t error_size)
{
    const long double signed_limit = ldexpl(1.0L, 63);
    if (!isfinite(number) || number < -signed_limit ||
        number >= signed_limit)
        return set_error(error, error_size,
                         "Integer result is out of range");
    luxion_value_set_integer(result, (int64_t)number);
    return 0;
}

static int round_function(const char *name, double input, LuxionValue *result,
                          char *error, size_t error_size)
{
    long double rounded;
    if (strcmp(name, "round") == 0)
        rounded = roundl((long double)input);
    else if (strcmp(name, "round_down") == 0)
        rounded = floorl((long double)input);
    else if (strcmp(name, "round_up") == 0)
        rounded = ceill((long double)input);
    else
        rounded = truncl((long double)input);
    return set_integral_result(result, rounded, error, error_size);
}

int native_math_is_known(const char *name)
{
    static const char *const names[] = {
        "absolute", "minimum", "maximum", "clamp", "power",
        "square_root", "cube_root", "hypotenuse", "round",
        "round_down", "round_up", "truncate", "remainder",
        "sine", "cosine", "tangent", "arc_sine", "arc_cosine",
        "arc_tangent", "degrees_to_radians", "radians_to_degrees",
        "natural_log", "log_base_10", "log_base_2", "exponential"
    };
    size_t i;
    if (!name)
        return 0;
    for (i = 0; i < sizeof names / sizeof names[0]; ++i) {
        if (strcmp(name, names[i]) == 0)
            return 1;
    }
    return 0;
}

int native_math_call(const char *name,
                     const LuxionValue *arguments,
                     size_t argument_count,
                     LuxionValue *result,
                     char *error,
                     size_t error_size)
{
    double a = 0.0, b = 0.0, c = 0.0;

    if (error && error_size > 0)
        error[0] = '\0';
    if (!name || !result)
        return set_error(error, error_size, "Invalid native function call");
    if (argument_count > 0 && !arguments)
        return set_error(error, error_size,
                         "Invalid null argument array for native function call");

#define REQUIRE(n) do { \
    if (require_arity(name, argument_count, (n), error, error_size) < 0) \
        return -1; \
} while (0)
#define ARG(i, target) do { \
    if (numeric_argument(arguments, (i), &(target), error, error_size) < 0) \
        return -1; \
} while (0)
#define FLOAT_RESULT(expression) \
    return set_finite_float(result, (expression), error, error_size)

    if (strcmp(name, "absolute") == 0) {
        REQUIRE(1);
        if (arguments[0].type == LUXION_VALUE_INTEGER) {
            int64_t value = arguments[0].as.integer;
            if (value == INT64_MIN)
                return set_error(error, error_size,
                                 "absolute() result is out of integer range");
            luxion_value_set_integer(result, value < 0 ? -value : value);
            return 0;
        }
        ARG(0, a);
        FLOAT_RESULT(fabs(a));
    }
    if (strcmp(name, "minimum") == 0 || strcmp(name, "maximum") == 0) {
        int want_minimum = strcmp(name, "minimum") == 0;
        REQUIRE(2);
        if (arguments[0].type == LUXION_VALUE_INTEGER &&
            arguments[1].type == LUXION_VALUE_INTEGER) {
            int64_t left = arguments[0].as.integer;
            int64_t right = arguments[1].as.integer;
            luxion_value_set_integer(result,
                want_minimum ? (left < right ? left : right)
                              : (left > right ? left : right));
            return 0;
        }
        ARG(0, a);
        ARG(1, b);
        FLOAT_RESULT(want_minimum ? fmin(a, b) : fmax(a, b));
    }
    if (strcmp(name, "clamp") == 0) {
        REQUIRE(3);
        if (arguments[0].type == LUXION_VALUE_INTEGER &&
            arguments[1].type == LUXION_VALUE_INTEGER &&
            arguments[2].type == LUXION_VALUE_INTEGER) {
            int64_t value = arguments[0].as.integer;
            int64_t minimum = arguments[1].as.integer;
            int64_t maximum = arguments[2].as.integer;
            if (minimum > maximum)
                return set_error(error, error_size,
                                 "clamp() minimum cannot be greater than maximum");
            if (value < minimum) value = minimum;
            if (value > maximum) value = maximum;
            luxion_value_set_integer(result, value);
            return 0;
        }
        ARG(0, a);
        ARG(1, b);
        ARG(2, c);
        if (b > c)
            return set_error(error, error_size,
                             "clamp() minimum cannot be greater than maximum");
        FLOAT_RESULT(a < b ? b : (a > c ? c : a));
    }
    if (strcmp(name, "power") == 0) {
        REQUIRE(2);
        ARG(0, a);
        ARG(1, b);
        FLOAT_RESULT(pow(a, b));
    }
    if (strcmp(name, "square_root") == 0) {
        REQUIRE(1);
        ARG(0, a);
        if (a < 0.0)
            return set_error(error, error_size,
                             "square_root() requires a non-negative number");
        FLOAT_RESULT(sqrt(a));
    }
    if (strcmp(name, "cube_root") == 0) {
        REQUIRE(1);
        ARG(0, a);
        FLOAT_RESULT(cbrt(a));
    }
    if (strcmp(name, "hypotenuse") == 0) {
        REQUIRE(2);
        ARG(0, a);
        ARG(1, b);
        FLOAT_RESULT(hypot(a, b));
    }
    if (strcmp(name, "round") == 0 || strcmp(name, "round_down") == 0 ||
        strcmp(name, "round_up") == 0 || strcmp(name, "truncate") == 0) {
        REQUIRE(1);
        ARG(0, a);
        return round_function(name, a, result, error, error_size);
    }
    if (strcmp(name, "remainder") == 0) {
        REQUIRE(2);
        ARG(0, a);
        ARG(1, b);
        if (b == 0.0)
            return set_error(error, error_size,
                             "remainder() cannot divide by zero");
        FLOAT_RESULT(fmod(a, b));
    }
    if (strcmp(name, "sine") == 0 || strcmp(name, "cosine") == 0 ||
        strcmp(name, "tangent") == 0 || strcmp(name, "arc_sine") == 0 ||
        strcmp(name, "arc_cosine") == 0 || strcmp(name, "arc_tangent") == 0) {
        REQUIRE(1);
        ARG(0, a);
        if (strcmp(name, "sine") == 0) FLOAT_RESULT(sin(a));
        if (strcmp(name, "cosine") == 0) FLOAT_RESULT(cos(a));
        if (strcmp(name, "tangent") == 0) FLOAT_RESULT(tan(a));
        if (strcmp(name, "arc_sine") == 0) {
            if (a < -1.0 || a > 1.0)
                return set_error(error, error_size,
                                 "arc_sine() input must be between -1 and 1");
            FLOAT_RESULT(asin(a));
        }
        if (strcmp(name, "arc_cosine") == 0) {
            if (a < -1.0 || a > 1.0)
                return set_error(error, error_size,
                                 "arc_cosine() input must be between -1 and 1");
            FLOAT_RESULT(acos(a));
        }
        FLOAT_RESULT(atan(a));
    }
    if (strcmp(name, "degrees_to_radians") == 0 ||
        strcmp(name, "radians_to_degrees") == 0) {
        REQUIRE(1);
        ARG(0, a);
        FLOAT_RESULT(strcmp(name, "degrees_to_radians") == 0
                         ? a * (acos(-1.0) / 180.0)
                         : a * (180.0 / acos(-1.0)));
    }
    if (strcmp(name, "natural_log") == 0 ||
        strcmp(name, "log_base_10") == 0 ||
        strcmp(name, "log_base_2") == 0) {
        REQUIRE(1);
        ARG(0, a);
        if (a <= 0.0)
            return set_error(error, error_size,
                             "Logarithm input must be greater than zero");
        if (strcmp(name, "natural_log") == 0) FLOAT_RESULT(log(a));
        if (strcmp(name, "log_base_10") == 0) FLOAT_RESULT(log10(a));
        FLOAT_RESULT(log2(a));
    }
    if (strcmp(name, "exponential") == 0) {
        REQUIRE(1);
        ARG(0, a);
        FLOAT_RESULT(exp(a));
    }

#undef REQUIRE
#undef ARG
#undef FLOAT_RESULT
    return 1;
}
