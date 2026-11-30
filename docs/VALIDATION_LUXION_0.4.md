# Validación de LUXION 0.4 Alpha

## Compilación y pruebas funcionales

Se ejecutó `make test` desde un árbol limpio con ambos compiladores:

- Clang: compilación con `-std=c17 -Wall -Wextra -Wpedantic -Werror`; todas las suites pasaron.
- GCC: compilación con `-std=c17 -Wall -Wextra -Wpedantic -Werror`; todas las suites pasaron.

Cada ejecución cubrió 125 casos distribuidos así:

| Suite | Casos |
|---|---:|
| Parser | 33 |
| Módulos | 11 |
| Entrada interactiva (`ask`) | 14 |
| Control de flujo y conversión | 28 |
| Matemáticas y variables | 22 |
| Casos límite matemáticos | 17 |
| **Total por compilador** | **125** |

## Sanitizadores y robustez

- Las 28 pruebas de control de flujo y conversión pasaron con Clang ASan/UBSan y detección de fugas activada.
- El harness de inyección comprobó 190 puntos de fallo de `malloc`, `calloc` y `realloc`, sin problemas reportados.
- Fuzzing del lexer/parser con AddressSanitizer y UndefinedBehaviorSanitizer: 300.000 iteraciones por semilla, tres semillas, 900.000 iteraciones en total; cero violaciones.
- La auditoría auxiliar reprodujo nueve casos históricos catalogados (familias F-3 a F-9) en el parser/herramientas de diagnóstico. No se encontraron fallos nuevos no catalogados ni hallazgos de sanitizadores.
- Valgrind no estaba instalado en el entorno de validación, por lo que esa comprobación no se ejecutó.

## Pruebas de ejemplo

La calculadora `examples/interactive_calculator.lux` se ejecutó con entrada simulada:

- `67`, `8`, `*` produjo `536`.
- `67`, `0`, `/` produjo un mensaje de error de división entre cero, sin terminar anormalmente.

`examples/conditionals.lux` también se ejecutó correctamente.

## Alcance

Estos resultados describen las pruebas ejecutadas sobre esta versión y este entorno. No constituyen una garantía de ausencia absoluta de defectos. La auditoría histórica del parser auxiliar se mantiene documentada y Valgrind queda pendiente de ejecutar en un equipo donde esté instalado.
