# Migración de identidad: LUXION

Esta copia adopta la identidad y las convenciones elegidas para LUXION. La arquitectura y las capacidades implementadas se conservan; el cambio principal es de nombres, rutas y extensiones.

## Convenciones

| Elemento | Convención LUXION |
|---|---|
| Programa fuente | `.lux` |
| Biblioteca o módulo | `.l` |
| Importación | `#include <nombre.l>` |
| Ejecutable | `lux` |
| Variable de entorno de la biblioteca estándar | `LUXION_STDLIB` |
| Carpeta del proyecto | `luxion/` |

## Cambios realizados

- `main.neko`, ejemplos y fixtures `.neko` pasan a `.lux`.
- `stdlib/maths.y` pasa a `stdlib/maths.l`.
- Las rutas de imports, ejemplos y pruebas usan `.l`.
- El cargador rechaza imports que no terminen en `.l`.
- El ejecutable rechaza archivos de entrada que no terminen en `.lux`.
- `NEKO_STDLIB` pasa a `LUXION_STDLIB`.
- Los prefijos públicos `NEKO_` y `neko_value_*` pasan a `LUXION_` y `luxion_value_*`.
- El Makefile predeterminado compila `./lux` con `make`.
- Se actualizan mensajes de error, ayuda, documentación, pruebas y nombres de fixtures.

## Compatibilidad

Esta migración no traduce ni reescribe la sintaxis del lenguaje. Los programas conservan las mismas instrucciones y reglas. Sí cambia la convención de nombres: los programas principales deben usar `.lux` y las bibliotecas `.l`. Las extensiones antiguas se rechazan intencionalmente en los puntos de entrada y de importación.

## Instalación segura

Extrae esta carpeta como `~/Projects/luxion` y conserva el proyecto anterior sin borrarlo. Después:

```bash
cd ~/Projects/luxion
make
./lux main.lux
make test
```

La carpeta antigua se puede eliminar solo después de comprobar que todos los archivos personales y cambios que quieras conservar están presentes en esta versión.
