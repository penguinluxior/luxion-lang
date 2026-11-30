# LUXION 0.3 Alpha — Especificación del lenguaje

**Estado:** Alpha  
**Implementación:** C17, intérprete  
**Programa fuente:** `.lux`  
**Módulos:** `.l`  
**Ejecutable:** `lux`

## 1. Propósito

LUXION es un lenguaje interpretado que prioriza una sintaxis directa y legible.
El lenguaje separa las instrucciones nativas de las bibliotecas opcionales:
operaciones como `say`, `ask` y `end` forman parte del núcleo, mientras que
funciones adicionales se incorporan mediante módulos.

Esta especificación describe el comportamiento implementado en esta versión.
Las ideas futuras se identifican expresamente como pendientes.

## 2. Archivos y ejecución

Los programas deben utilizar la extensión `.lux`. Las bibliotecas utilizan
`.l` y se importan con `#include`:

```lux
#include <maths.l>
```

Para compilar el intérprete desde el proyecto:

```bash
make
```

Para ejecutar un programa:

```bash
./lux main.lux
```

El directorio de bibliotecas estándar puede configurarse mediante la variable
de entorno `LUXION_STDLIB`. Si no se define, el cargador utiliza `stdlib`.

## 3. Instrucciones nativas

### 3.1. `say`

Imprime texto en la salida estándar y agrega un salto de línea.

```lux
say "Hello, world!"
```

Las cadenas pueden interpolar variables existentes mediante `{nombre}`:

```lux
username = "Ada"
say "Hello, {username}!"
```

También se puede imprimir directamente una variable usando una referencia
entre comillas simples:

```lux
score = 1500
say 'score'
```

Una referencia que no corresponda a una variable existente produce un error
de ejecución.

### 3.2. `ask`

Lee una línea desde la entrada estándar. La respuesta se almacena como un
valor `string` en la variable escrita después de `input:`.

**Sintaxis exacta:**

```lux
ask "prompt" and input: variable_name
```

Ejemplo:

```lux
ask "What is your name? " and input: username
say "Welcome, {username}!"
```

Reglas:

- `ask` es una instrucción nativa y no requiere `#include`.
- El prompt se imprime sin salto de línea automático. El programa controla los
  espacios y signos que aparecen dentro de la cadena.
- `and`, `input` y `:` son partes obligatorias de la sintaxis.
- El identificador después de `input:` es el destino de la respuesta.
- Si la variable todavía no existe, se crea.
- Si ya existe y es modificable, su valor anterior se reemplaza.
- La respuesta se almacena como texto, incluso si contiene dígitos o palabras
  como `true` o `false`. No hay conversión automática de tipos.
- La entrada se guarda en la memoria del entorno de ejecución. No se persiste
  en archivos.
- Se acepta una línea vacía.
- Se aceptan finales de línea LF y CRLF. También se acepta una última línea que
  termina directamente en EOF, siempre que contenga al menos un byte.
- Si se alcanza EOF antes de leer cualquier carácter de una respuesta, o si
  ocurre un error de lectura, la ejecución se detiene con un error de runtime.
- Las líneas se leen dinámicamente; no están limitadas por el máximo de bytes
  de un token del código fuente.
- Los bytes NUL dentro de la entrada se rechazan porque los strings actuales
  del runtime están representados como cadenas terminadas en NUL.

Ejemplo con varias entradas:

```lux
ask "First value: " and input: first
ask "Second value: " and input: second

say "Received: {first} and {second}"
```

### 3.3. `end`

Finaliza el programa explícitamente con un código de salida entero no negativo:

```lux
end 0;
```

El `;` es obligatorio. El código `0` se utiliza convencionalmente para indicar
finalización correcta. Si el intérprete alcanza el final del archivo sin una
instrucción `end`, el programa termina con código `0`.

No se permite código fuente después de `end`. Tampoco se permite `end` dentro
de un módulo importado.

## 4. Variables y valores

Las variables se crean mediante asignación y no necesitan una declaración
separada:

```lux
username = "Ada"
age = 36
ratio = 1.5
active = true
```

El runtime conserva los tipos inferidos del valor asignado. Los tipos de valor
actuales son:

| Tipo | Ejemplo |
|---|---|
| Integer | `42` |
| Float | `3.14` |
| Boolean | `true`, `false` |
| String | `"LUXION"` |

La asignación posterior a una variable existente reemplaza su valor, salvo que
la variable sea una constante de solo lectura proporcionada por un módulo.

## 5. Expresiones y operadores

LUXION admite expresiones aritméticas y agrupación con paréntesis.

| Operador | Operación | Precedencia |
|---|---|---:|
| `+` | Suma | 10 |
| `-` | Resta | 10 |
| `*` | Multiplicación | 20 |
| `/` | División | 20 |
| `%` | Residuo | 20 |

La multiplicación, división y residuo se evalúan antes que la suma y la resta.
Los operadores de igual precedencia se agrupan de izquierda a derecha.

```lux
first = 10
second = 5
result = first + second * 2
say "Result: {result}"
```

Los valores de los operadores aritméticos deben ser numéricos. La división y
el residuo por cero, así como el desbordamiento entero, producen errores de
runtime.

## 6. Módulos

`#include <nombre.l>` incorpora un módulo al programa. El cargador busca primero
junto al archivo que realiza la importación y después en el directorio de la
biblioteca estándar.

Las importaciones se expanden en orden. Los módulos ya cargados no se vuelven a
procesar; las dependencias circulares se rechazan.

### 6.1. `maths.l`

La biblioteca matemática habilita constantes y funciones matemáticas nativas
implementadas en C. Su importación explícita es necesaria antes de utilizar
esas funciones:

```lux
#include <maths.l>

radius = 5
area = pi * power(radius, 2)
root = square_root(81)

say "Area: {area}"
say "Root: {root}"
```

Las constantes `pi`, `e` y `tau` son de solo lectura.
La lista detallada de funciones se mantiene en
[`LUXION_MATHS_0.1.md`](LUXION_MATHS_0.1.md).

## 7. Arquitectura de implementación

El flujo general del intérprete es:

```text
Source (.lux/.l)
      |
      v
    Lexer ------> Tokens
      |
      v
    Parser
      |
      v
     AST
      |
      v
 Module loader (expands #include)
      |
      v
    Runtime / Interpreter
      |
      v
 Output and standard input
```

- **Lexer:** identifica palabras clave, identificadores, literales, operadores
y puntuación. `ask`, `and` e `input` ya son palabras clave del lexer.
- **Parser:** valida la secuencia `ask STRING and input : IDENTIFIER` y crea un
  nodo `ASK` del AST.
- **AST:** conserva el prompt, el nombre de la variable destino y la ubicación
  del nodo en el archivo fuente.
- **Runtime:** imprime el prompt, lee una línea de `stdin` y almacena la
  respuesta como `string` en el entorno de variables.

## 8. Funcionalidades pendientes

No deben considerarse implementadas en LUXION 0.3 Alpha:

- Conversión integrada de texto de `ask` a números o booleanos.
- Funciones definidas por el usuario.
- Condicionales y bucles.
- Manipulación avanzada de cadenas mediante `strings.l`.
- API propia para operaciones de sistema y procesos.
- Compilación a código máquina.

## 9. Principios de diseño

1. Claridad en la lectura del código.
2. Sintaxis consistente y explícita.
3. Instrucciones fundamentales disponibles sin importar módulos.
4. Extensibilidad mediante bibliotecas `.l`.
5. Errores de sintaxis y runtime con ubicación en el código fuente.

---

**LUXION 0.3 Alpha**  
*A language designed for clarity.*
