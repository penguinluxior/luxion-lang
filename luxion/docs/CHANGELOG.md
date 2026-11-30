# Changelog

## LUXION 0.4 Alpha

### Added
- `if`, `else if` and `else` conditional blocks, including nested conditionals.
- Comparison operators: `==`, `!=`, `>`, `<`, `>=` and `<=`.
- Core conversion function `to_number()` for explicit string-to-number conversion.
- Interactive calculator example in `examples/interactive_calculator.lux`.
- Control-flow and conversion integration tests.
- A parser nesting limit of 128 conditional levels.

### Defined behavior
- `if` conditions must evaluate to `boolean`.
- Equality supports strings, booleans, and numeric values (including mixed integer/float comparisons).
- Relational comparisons require numeric operands.
- `to_number()` accepts decimal integer/floating text, optional sign, optional exponent, and surrounding whitespace.
- `ask` continues to store its input as `string`; conversion is explicit.
- A bare `end` closes an if-chain; `end <code>;` terminates the program at top level.

### Not included yet
- Boolean expression operators (`and`, `or`, `not`).
- Loops and user-defined functions.


## LUXION 0.4 Alpha - optional windows module

### Added
- Optional `windows.l` native module, enabled by `#include <windows.l>`.
- `open_window(title, message, width, height)`, a minimal GTK4 window with a centered message. The call blocks until the window is closed and returns integer `0` on success.
- Automatic GTK4 detection via `pkg-config` in the Makefile. Builds without GTK4 remain usable for console programs.
- Validation for argument count, argument types and dimensions.
- Dedicated tests for import gating and argument validation.

### Limitations
- The first GUI API is intentionally small: no buttons, input widgets, callbacks, or layout API yet.
- To use `open_window()`, GTK4 development files and `pkg-config` must be installed at build time, and the program must run in a graphical session.
