# LUXION 0.4 Alpha
## Especificación del lenguaje

**Estado:** Alpha  
**Implementación:** intérprete escrito en C17  
**Archivo de programa:** `.lux`  
**Archivo de biblioteca:** `.l`  
**Ejecutable:** `lux`  
**Lema:** *A language designed for clarity.*

---

## 1. Resumen

LUXION es un lenguaje interpretado, de sintaxis explícita y legible. La versión 0.4 amplía la base 0.3 con:

- Conversión explícita de texto a número mediante `to_number()`.
- Operadores de comparación.
- Condicionales `if`, `else if` y `else`.
- Bloques condicionales anidados.

LUXION 0.4 sigue siendo un intérprete. Los archivos `.lux` no se compilan a código máquina.

## 2. Archivos y ejecución

| Elemento | Convención |
|---|---|
| Programa | `main.lux` |
| Biblioteca | `maths.l` |
| Importación | `#include <maths.l>` |
| Ejecutable local | `./lux` |

Compilación:

```sh
make
```

Ejecución:

```sh
./lux main.lux
```

Se puede compilar con Clang o GCC:

```sh
make CC=clang
make CC=gcc
```

## 3. Tipos de datos

LUXION 0.4 dispone de cuatro tipos:

| Tipo | Ejemplo | Representación |
|---|---|---|
| `integer` | `42` | Entero con signo de 64 bits |
| `float` | `3.14` | Número de punto flotante `double` |
| `boolean` | `true` | `true` o `false` |
| `string` | `"hello"` | Cadena de bytes terminada en NUL internamente |

Los tipos se infieren al asignar un valor. No se escribe una declaración de tipo.

```lux
name = "Alex"
age = 14
height = 1.74
active = true
```

Los identificadores actuales usan letras ASCII, números y guion bajo. Deben comenzar con una letra o `_`. Por ejemplo, `ubicacion` es válido; `ubicación` todavía no lo es.

## 4. Instrucciones nativas

### 4.1. `say`

` say ` escribe una línea en la salida estándar. No necesita importar una biblioteca.

```lux
say "Hello, world!"
say 'name'
say "Hello, {name}!"
```

- Una cadena entre comillas dobles imprime texto.
- Una referencia entre comillas simples imprime el valor de una variable.
- `{identifier}` interpola una variable dentro de una cadena.

La interpolación acepta nombres de variables, no expresiones arbitrarias.

### 4.2. `ask`

`ask` muestra un prompt, lee una línea de la entrada estándar y guarda la respuesta como `string` en la variable indicada.

```lux
ask "What is your name? " and input: username
say "Hello, {username}!"
```

La variable se crea si no existía o se actualiza si ya existía y es modificable. La respuesta vive en el entorno de ejecución, en memoria, y no se guarda automáticamente en disco.

`ask` acepta líneas vacías, entradas largas, UTF-8, LF, CRLF y una última línea que no termine en salto de línea. Un EOF antes de recibir una línea, un error de lectura o un byte NUL producen un error de ejecución.

### 4.3. `end`

La terminación explícita del programa usa un código entero y punto y coma:

```lux
end 0;
```

El código `0` suele representar éxito. Otro código puede indicar un resultado distinto. La instrucción es opcional al final del archivo; si se alcanza EOF normalmente, el proceso termina con código `0`.

Dentro de un bloque condicional, un `end` sin argumentos cierra el bloque. `end <code>;` solo se admite en el nivel superior del programa.

## 5. Variables y asignación

La asignación utiliza `=`:

```lux
first = 10
second = 20
result = first + second
```

No se necesita `let`, `var` ni `const`. La primera asignación crea la variable; las asignaciones posteriores reemplazan su valor. Las constantes expuestas por `maths.l` (`pi`, `e` y `tau`) son de solo lectura.

## 6. Expresiones aritméticas

Los operadores aritméticos son:

| Operador | Significado |
|---|---|
| `+` | Suma |
| `-` | Resta |
| `*` | Multiplicación |
| `/` | División |
| `%` | Residuo |

También se admiten operadores unarios `+` y `-`, paréntesis y llamadas a funciones.

```lux
a = 10
b = 5
c = 2

result = a + b * c
other = (a + b) * c

say "Result: {result}"
say "Other: {other}"
```

La precedencia, de mayor a menor, es: llamadas/agrupación y operadores unarios; `*`, `/`, `%`; `+`, `-`; comparaciones.

Las operaciones aritméticas requieren valores numéricos. No existe conversión implícita de cadenas a números.

La sintaxis heredada `result = calculate 1 + 2` sigue aceptándose, pero la forma recomendada es `result = 1 + 2`.

## 7. Conversión numérica: `to_number()`

`ask` siempre entrega un `string`. `to_number()` permite convertirlo explícitamente. Es una función integrada en el núcleo y no requiere `#include`.

```lux
ask "First number: " and input: first_text
first = to_number(first_text)
```

La función exige exactamente un argumento:

```lux
integer_value = to_number("42")
float_value = to_number("3.125")
scientific_value = to_number("1.25e2")
```

Reglas:

- Acepta una cadena numérica decimal con signo opcional.
- Acepta punto decimal y notación exponencial `e`/`E`.
- Ignora espacios en blanco al inicio y al final.
- Devuelve `integer` si el texto representa un entero dentro del rango de 64 bits.
- Si el entero queda fuera de ese rango, pero todavía puede representarse como `double` finito, devuelve `float`.
- Si recibe un valor numérico, lo devuelve sin cambiar su tipo.
- No acepta booleanos, cadenas vacías, texto adicional ni valores fuera del rango de `double`.

Ejemplo con `ask`:

```lux
ask "Age: " and input: age_text
age = to_number(age_text)
say "Age: {age}"
```

## 8. Operadores de comparación

Las comparaciones producen un valor `boolean`.

| Operador | Significado |
|---|---|
| `==` | Igual |
| `!=` | Distinto |
| `>` | Mayor que |
| `<` | Menor que |
| `>=` | Mayor o igual que |
| `<=` | Menor o igual que |

La igualdad (`==`, `!=`) admite números, cadenas y booleanos del mismo tipo. También admite comparar un `integer` con un `float`. Dos valores de tipos distintos no numéricos se consideran distintos. Las comparaciones de orden solo admiten valores numéricos.

```lux
a = 10
b = 20
same = a == b
larger = b > a

say "Same: {same}"
say "Is b larger? {larger}"
```

Las comparaciones encadenadas (`a < b < c`) no están admitidas. Debe hacerse una comparación por expresión.

## 9. Condicionales

La estructura básica es `if` y `end`:

```lux
score = 82

if score >= 70
    say "Passed"
end
```

Se admiten `else if` y `else`:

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

Reglas:

- La condición debe producir un `boolean`.
- `if score` no es válido si `score` es un número; debe escribirse una comparación como `if score > 0`.
- Solo se ejecuta el primer bloque cuya condición sea verdadera.
- `else` es opcional y solo puede aparecer una vez, al final de la cadena.
- Se permiten condicionales anidados hasta un máximo de 128 niveles.
- Cada cadena completa se cierra con un único `end` sin código ni punto y coma.
- `#include` se escribe en el nivel superior, fuera de bloques condicionales.
- `end <code>;` se reserva para el nivel superior.

Los operadores lógicos `and`, `or` y `not` todavía no forman parte de las expresiones de LUXION 0.4. La palabra `and` se utiliza en la sintaxis de `ask`.

## 10. Calculadora interactiva de ejemplo

```lux
say "LUXION CALCULATOR"

ask "First number: " and input: first_text
ask "Second number: " and input: second_text
ask "Operation (+, -, *, /): " and input: operation

first = to_number(first_text)
second = to_number(second_text)
result = 0

if operation == "+"
    result = first + second
else if operation == "-"
    result = first - second
else if operation == "*"
    result = first * second
else if operation == "/"
    if second == 0
        result = "Error: division by zero"
    else
        result = first / second
    end
else
    result = "Invalid operation"
end

say "Result: {result}"
end 0;
```

## 11. Bibliotecas y módulos

Los módulos se importan con una directiva en el nivel superior:

```lux
#include <maths.l>
```

`maths.l` expone constantes matemáticas y las funciones nativas de la biblioteca matemática. Las instrucciones `say`, `ask`, `end`, la función `to_number()` y los condicionales pertenecen al núcleo del lenguaje y no requieren importación.

La resolución de módulos busca primero junto al archivo que contiene el `#include` y después en el directorio estándar configurado. Se utiliza la extensión `.l` para bibliotecas.

## 12. Arquitectura de implementación

El intérprete en C17 se organiza en:

1. **Lexer:** transforma el texto en tokens.
2. **Parser:** valida la sintaxis y construye el AST.
3. **AST:** representa instrucciones, expresiones y ramas condicionales.
4. **Module loader:** resuelve y expande módulos.
5. **Interpreter/runtime:** evalúa expresiones, administra variables y ejecuta instrucciones.

El entorno de variables vive en la memoria del proceso y se destruye al terminar la ejecución.

## 13. Características pendientes

No forman parte de LUXION 0.4 Alpha:

- Operadores lógicos `and`, `or`, `not` en expresiones.
- Bucles `while` y `for`.
- Funciones definidas por el usuario.
- Parámetros y `return`.
- Arrays, listas y diccionarios.
- Concatenación general de cadenas.
- Manipulación de archivos desde el lenguaje.
- Interacción avanzada con procesos y sistema operativo.
- Compilación a código máquina.

## 14. Pruebas

Desde la raíz del repositorio:

```sh
make test
```

La suite incluye pruebas del parser, módulos, entrada interactiva, control de flujo, conversión numérica y biblioteca matemática.

Para probar únicamente el control de flujo y la conversión:

```sh
CC=clang tests/control/run_tests.sh
```

## 15. Estado de versión

**LUXION 0.4 Alpha** incorpora condicionales, comparaciones y conversión numérica explícita. Es una versión de desarrollo: la sintaxis y las APIs pueden evolucionar antes de una versión estable.

---

**LUXION**  
*A language designed for clarity.*


# 16. Bibliotecas nativas opcionales

Las bibliotecas nativas se habilitan mediante `#include` y no se cargan en programas que no las importan.

## 16.1. `maths.l`

Proporciona las constantes `pi`, `e` y `tau`, y habilita las funciones matemáticas nativas.

## 16.2. `windows.l`

Habilita `open_window(title, message, width, height)`, implementada mediante GTK4. Los dos primeros argumentos deben ser strings; el ancho y el alto deben ser enteros entre 1 y 16384 píxeles. La función abre una ventana con el título y el mensaje indicados, espera hasta que se cierre y devuelve el entero `0` si GTK finaliza correctamente.

```lux
#include <windows.l>

status = open_window("LUXION", "Hello from LUXION!", 720, 480)
end 0;
```

GTK4 es una dependencia opcional de compilación. Si no se detecta con `pkg-config`, LUXION se compila sin soporte gráfico y `open_window()` produce un error de ejecución descriptivo. `say`, `ask`, las expresiones y los programas de consola no dependen de GTK4. La ventana debe ejecutarse dentro de una sesión gráfica compatible con GTK4 (Wayland o X11).

La API gráfica 0.4 es deliberadamente mínima: no incluye todavía botones, cuadros de texto, callbacks ni composición de múltiples widgets.
