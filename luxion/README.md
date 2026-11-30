# LUXION — lenguaje de programación (0.4 Alpha)

LUXION es un lenguaje interpretado en desarrollo, implementado en C17. Esta versión incorpora entrada interactiva, variables, expresiones, comparaciones, conversión numérica, condicionales y bibliotecas opcionales para matemáticas y ventanas gráficas.

## Convenciones actuales

- Programas: `.lux` (por ejemplo, `main.lux`).
- Bibliotecas/módulos: `.l` (por ejemplo, `stdlib/maths.l`).
- Importación: `#include <maths.l>`.
- Ejecutable: `./lux`.
- Variable de entorno opcional para la biblioteca estándar: `LUXION_STDLIB`.

## Compilar

```bash
make
```

Esto compila el ejecutable `lux` con Clang y enlaza `libm` (`-lm`). Si `pkg-config` encuentra GTK4, también habilita y enlaza el soporte de ventanas. GTK4 es opcional: si no está disponible, los programas de consola siguen compilando normalmente. También puedes elegir otro compilador:

```bash
make CC=gcc
```

## Ejecutar

```bash
./lux main.lux
./lux examples/math_calculator.lux
./lux examples/interactive_calculator.lux
./lux examples/conditionals.lux
./lux examples/window.lux
```

## Bibliotecas opcionales

### Matemáticas: `maths.l`

```lux
#include <maths.l>

radius = 5
area = pi * power(radius, 2)
root = square_root(81)

say "Circle area: {area}"
say "Square root: {root}"
```

### Ventanas gráficas: `windows.l`

`windows.l` habilita la función nativa `open_window(title, message, width, height)`. La llamada abre una ventana GTK4 y espera hasta que se cierre. Devuelve el código entero `0` al cerrarse correctamente:

```lux
#include <windows.l>

window_status = open_window("LUXION", "Hello from LUXION!", 720, 480)
say "Window closed: {window_status}"
end 0;
```

Para compilar con soporte gráfico en CachyOS/Arch Linux instala GTK4 y pkgconf:

```bash
sudo pacman -S gtk4 pkgconf
make clean
make
```

El programa debe ejecutarse dentro de una sesión gráfica Wayland o X11. Sin GTK4, el intérprete y los programas de consola siguen funcionando; una llamada a `open_window()` informa que el ejecutable fue compilado sin soporte GTK4.

## Ejemplo

`main.lux`:

```lux
#include <maths.l>

radius = 5
area = pi * power(radius, 2)
root = square_root(81)

say "Circle area: {area}"
say "Square root: {root}"

end 0;
```

`stdlib/maths.l` proporciona `pi`, `e` y `tau`, y habilita las funciones matemáticas nativas implementadas en C. `stdlib/windows.l` es un marcador de biblioteca nativa que habilita `open_window()` cuando el ejecutable se compila con GTK4.

## Entrada interactiva

`ask` es una instrucción nativa. Muestra un prompt, lee una línea desde la
entrada estándar y guarda el contenido como `string` en la variable indicada.
No necesita importar una biblioteca:

```lux
ask "What is your name? " and input: username
say "Hello, {username}!"
```

El prompt no agrega un salto de línea automáticamente; incluye el espacio o
los signos que quieras dentro del texto. Se acepta una línea vacía. La entrada
puede terminar con LF o CRLF, y también se acepta una última línea sin salto de
línea. Si la entrada estándar llega a EOF antes de recibir una línea, LUXION
detiene el programa con un error de ejecución. La entrada se conserva solo en
la memoria del programa, no se escribe automáticamente en un archivo.

## Conversión numérica

`ask` siempre guarda texto. `to_number()` convierte ese texto de forma explícita y no necesita importar una biblioteca:

```lux
ask "Amount: " and input: amount_text
amount = to_number(amount_text)
```

La función acepta enteros decimales, decimales con punto y notación exponencial. Recorta espacios al principio y al final. Devuelve un `integer` cuando el valor cabe en un entero con signo de 64 bits; en los demás valores numéricos válidos devuelve `float`. Los textos vacíos, mal formados o fuera del rango de `double` generan un error de ejecución. No existe conversión implícita de cadenas en operaciones matemáticas.

## Comparaciones

Los operadores disponibles son `==`, `!=`, `>`, `<`, `>=` y `<=`. Producen un valor `boolean`. La igualdad admite valores del mismo tipo y comparaciones entre números enteros y decimales. Si los tipos no coinciden, `==` devuelve `false` y `!=` devuelve `true`. Las comparaciones de orden (`>`, `<`, `>=`, `<=`) solo admiten valores numéricos.

La precedencia de comparaciones es menor que la de `+` y `-`, que a su vez es menor que la de `*`, `/` y `%`. Las comparaciones encadenadas como `a < b < c` no están permitidas; combina expresiones en sentencias separadas cuando sea necesario.

## Condicionales

`if`, `else if` y `else` ejecutan bloques delimitados por un `end` sin código de salida. El `end 0;` final sigue siendo la instrucción opcional de terminación del programa.

```lux
score = 82

if score >= 90
    say "Excellent"
else if score >= 70
    say "Passed"
else
    say "Try again"
end
```

Las condiciones deben producir un booleano. Por ejemplo, `if score` no es válido; utiliza `if score > 0`. Los bloques pueden contener otros condicionales. El parser limita el anidamiento condicional a 128 niveles para proteger la pila de llamadas. `#include` debe permanecer en el nivel superior del archivo, fuera de los bloques. Los códigos de salida `end 0;` se reservan para el nivel superior.

## Pruebas

Ejecuta todas las suites funcionales:

```bash
make test
```

Para compilar el parser de pruebas y ejecutar solo esa suite:

```bash
make parse_dump
CC=clang tests/run_parser_tests.sh ./parse_dump
```

Las suites individuales también pueden ejecutarse así:

```bash
CC=clang tests/modules/run_tests.sh
CC=clang tests/input/run_tests.sh
CC=clang tests/control/run_tests.sh
CC=clang tests/windows/run_tests.sh
CC=clang tests/math/run_tests.sh
CC=clang tests/math/edge_tests.sh
```

## Sanitizadores

```bash
export ASAN_OPTIONS="detect_leaks=1:abort_on_error=1:strict_string_checks=1"
export UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=1"
SAN_CFLAGS="-std=c17 -Wall -Wextra -Wpedantic -Werror -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer"
CC=clang CFLAGS="$SAN_CFLAGS" tests/modules/run_tests.sh
CC=clang CFLAGS="$SAN_CFLAGS" tests/control/run_tests.sh
CC=clang CFLAGS="$SAN_CFLAGS" tests/math/run_tests.sh
CC=clang CFLAGS="$SAN_CFLAGS" tests/math/edge_tests.sh
```

## Límites conocidos

- Los tokens tienen un límite de 255 bytes y se rechazan explícitamente si lo superan.
- La división produce `double`; operaciones mixtas entero/decimal pueden perder precisión para enteros mayores que 2^53.
- No hay todavía funciones definidas por el usuario, bucles, operadores lógicos (`and`, `or`, `not`) ni compilación a código máquina.
- `windows.l` ofrece por ahora una ventana sencilla con un mensaje; todavía no hay botones, campos, eventos ni diseño de interfaces complejas.
- `ask` siempre almacena la entrada como texto. `to_number()` permite convertirla explícitamente a entero o decimal; no hay conversión implícita.
- La auditoría del ejecutable auxiliar `parse_dump` conserva algunos hallazgos históricos sobre NUL/BOM/UTF-8/CRLF y lectura de archivos. El cargador real de módulos tiene pruebas propias para lectura dinámica y archivos NUL.

## Estado de LUXION 0.4 Alpha

LUXION 0.4 Alpha añade expresiones de comparación, bloques `if` / `else if` / `else` y la función nativa `to_number()`. La base continúa siendo un intérprete escrito en C17; los archivos `.lux` no se compilan a código máquina.
