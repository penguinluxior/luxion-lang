# LUXION Standard Library: maths.l 0.1

Status: implemented in the LUXION 0.3 math prototype. This is an early API and may evolve before the first stable standard-library release.

## Import

```luxion
#include <maths.l>
```

The standard module provides the predefined read-only values `pi`, `e`, and `tau`. It also enables the native mathematical functions listed below. The functions are implemented in C using the system math library; `maths.l` is the explicit module import that makes the mathematical API available to a LUXION program.

## Variables, expressions, and output

```luxion
#include <maths.l>

radius = 5
area = pi * power(radius, 2)
root = square_root(81)
distance = hypotenuse(3, 4)

say "Area: {area}"
say 'root'
say 'distance'

end 0;
```

Assignments infer the value type. Existing variables can be reassigned, except the imported mathematical constants. `say 'name'` prints a variable, while `{name}` interpolates a variable into a quoted string.

## Arithmetic operators

| Operator | Meaning | Example |
|---|---|---|
| `+` | Addition | `total = 5 + 3` |
| `-` | Subtraction | `delta = 5 - 3` |
| `*` | Multiplication | `area = 5 * 5` |
| `/` | Division | `ratio = 10 / 4` |
| `%` | Remainder | `rest = 10 % 3` |
| unary `-` | Negation | `temperature = -5` |
| `()` | Grouping | `result = (2 + 3) * 4` |

Multiplication, division, and remainder have higher precedence than addition and subtraction. Parentheses override the normal precedence. Integer addition, subtraction, multiplication, and integer remainder preserve integer values when possible. Division produces a decimal value. Division by zero and integer overflow are runtime errors.

For compatibility with the earlier syntax proposal, `result = calculate 1 + 2` is also accepted. The `calculate` prefix is optional; ordinary expressions are preferred.

## Function reference

All angles are in radians unless the function name explicitly converts degrees.

| Function | Arguments | Description |
|---|---:|---|
| `absolute(value)` | 1 | Absolute value |
| `minimum(a, b)` | 2 | Smaller value |
| `maximum(a, b)` | 2 | Larger value |
| `clamp(value, minimum, maximum)` | 3 | Restricts a value to a range |
| `power(base, exponent)` | 2 | Raises a number to a power |
| `square_root(value)` | 1 | Square root; rejects negative input |
| `cube_root(value)` | 1 | Cube root |
| `hypotenuse(a, b)` | 2 | Hypotenuse from two perpendicular sides |
| `round(value)` | 1 | Rounds to nearest integer; ties away from zero |
| `round_down(value)` | 1 | Rounds toward negative infinity |
| `round_up(value)` | 1 | Rounds toward positive infinity |
| `truncate(value)` | 1 | Removes the fractional part toward zero |
| `remainder(a, b)` | 2 | Floating-point remainder |
| `sine(angle)` | 1 | Sine |
| `cosine(angle)` | 1 | Cosine |
| `tangent(angle)` | 1 | Tangent |
| `arc_sine(value)` | 1 | Inverse sine; input must be in [-1, 1] |
| `arc_cosine(value)` | 1 | Inverse cosine; input must be in [-1, 1] |
| `arc_tangent(value)` | 1 | Inverse tangent |
| `degrees_to_radians(value)` | 1 | Converts degrees to radians |
| `radians_to_degrees(value)` | 1 | Converts radians to degrees |
| `natural_log(value)` | 1 | Natural logarithm; input must be positive |
| `log_base_10(value)` | 1 | Base-10 logarithm; input must be positive |
| `log_base_2(value)` | 1 | Base-2 logarithm; input must be positive |
| `exponential(value)` | 1 | Calculates e raised to the given power |

### Rounding details

- `round(value)` rounds to the nearest integer; exact half-way values round away from zero (`round(1.5) == 2`, `round(-1.5) == -2`).
- `round_down(value)` rounds toward negative infinity.
- `round_up(value)` rounds toward positive infinity.
- `truncate(value)` removes the fractional part toward zero.
- These four functions return signed 64-bit integers and report an error if the rounded result is outside the `int64` range.
- `square_root(-0.0)` preserves IEEE-754 negative zero.

## Value and error rules

- Integer literals are parsed as signed 64-bit integers.
- Decimal literals and non-integral results use IEEE-754 `double`.
- Arithmetic operators and math functions require numeric arguments.
- Math function calls require `#include <maths.l>`.
- The number of arguments is checked at runtime.
- Invalid mathematical domains, division by zero, non-finite results, out-of-range rounded results, and integer overflow produce runtime errors with the original source file and line/column.
- Mixed integer/decimal operations use `double`; integers above 2^53 may lose precision when converted to `double`. Division always produces `double`.
- Boolean and string values can be assigned and printed, but string concatenation and general type-conversion functions are not part of this prototype yet.

## Prototype limitations

- The lexer stores token text in a fixed 256-byte field. Tokens longer than 255 bytes are rejected explicitly instead of being silently truncated.
- Scientific notation is not supported in numeric literals yet.
- There are no user-defined functions, conditions, loops, or keyboard input yet.
- The imported `pi`, `e`, and `tau` values are read-only.
