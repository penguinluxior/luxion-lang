# LUXION Maths 0.1 — informe de verificación

## Alcance

Se trabajó sobre una copia extraída de `luxion-source.tar.gz`, aplicando los archivos de `luxion-maths-0.1-alpha`. No se modificó la carpeta local de CachyOS del usuario.

## Compilación y ejecución

- Clang C17 con `-Wall -Wextra -Wpedantic -Werror -O1`: PASS, sin avisos.
- `examples/math_calculator.lux`: PASS; salida coincide exactamente con la esperada.
- Parser: 29/29 PASS. Dos casos antiguos (`identifier_statement` y `say_ref`) se retiraron porque ahora son sintaxis válida tras implementar asignaciones y referencias; el instalador ya hace esa limpieza.
- Module loader: 9/9 PASS.
- Matemáticas/variables: 22/22 PASS.
- Pruebas adicionales de límites: 16/16 PASS.
- Prueba directa de API C: los argumentos NULL se rechazan con un error controlado.

## Casos matemáticos de borde añadidos

- `INT64_MIN` y `INT64_MAX`, incluidas `minimum()` y `maximum()`.
- `INT64_MIN % -1`, sin comportamiento indefinido.
- Empates positivos y negativos en `round()`.
- `round_down()`, `round_up()` y `truncate()` con negativos.
- `hypotenuse()` con valores finitos grandes.
- Overflow y dominio inválido de `power()`.
- `absolute(INT64_MIN)` y redondeo fuera del rango `int64`.
- Límites invertidos en `clamp()`.
- Tipo incorrecto y cantidad incorrecta de argumentos de funciones.
- División y módulo por `+0.0` y `-0.0`.
- Operaciones aritméticas con cadenas.
- `square_root(-0.0)` y extremos válidos de `arc_sine()`/`arc_cosine()`.
- Constantes matemáticas de solo lectura.

Se añadió una comprobación defensiva a `native_math_call()`: limpia el buffer de error al iniciar y rechaza un array de argumentos NULL cuando la cantidad declarada es distinta de cero.

## Sanitizadores y robustez

- Parser: 29/29 PASS con ASan/UBSan.
- Módulos: 9/9 PASS con ASan/UBSan.
- Matemáticas/variables: 22/22 PASS con ASan/UBSan.
- Casos matemáticos adicionales: 16/16 PASS con ASan/UBSan.
- Auditoría de parser: 300 000 iteraciones de fuzzing (100 000 por semilla, tres semillas), sin violaciones no catalogadas.
- Inyección de fallos: 144 puntos, 0 problemas.
- Hallazgos históricos del harness `parse_dump`: F-3, F-4, F-5, F-6, F-7, F-8 y F-9 reproducidos; todos están dentro del harness/lexer/parser de pruebas y no son nuevos fallos de las funciones matemáticas. El cargador principal tiene pruebas independientes que verifican lectura dinámica y rechazo de NUL.
- Valgrind: omitido porque no estaba instalado.
- Clang Static Analyzer y GCC `-fanalyzer`: sin avisos en los análisis ejecutados del paquete base.

## Conclusión

La versión de desarrollo `LUXION Maths 0.1 Alpha` pasa sus pruebas funcionales y las suites ejecutadas con ASan/UBSan en el entorno aislado. No se declara estable para producción ni se afirma que haya sido reproducida de nuevo en el portátil del usuario: debe ejecutar las mismas pruebas en CachyOS.
