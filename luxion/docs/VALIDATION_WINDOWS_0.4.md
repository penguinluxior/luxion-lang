# Validación del módulo `windows.l` de LUXION 0.4 Alpha

## Alcance

Se integró `windows.l` como módulo nativo opcional. La API inicial contiene una función:

```lux
#include <windows.l>
status = open_window("LUXION", "Hello from LUXION!", 720, 480)
```

La función requiere dos strings y dos enteros entre 1 y 16384. En una compilación con GTK4 crea una `GtkApplicationWindow`, muestra el mensaje en una etiqueta centrada y mantiene la llamada bloqueada hasta que se cierre la ventana. Devuelve `0` al completar correctamente.

## Pruebas ejecutadas

- `make` con Clang: correcto en modo sin GTK4.
- `make test` con Clang: todas las suites existentes y la nueva suite de ventanas pasaron.
- Compilación con GCC, `-Wall -Wextra -Wpedantic -Werror`: correcta en modo sin GTK4.
- `make test CC=gcc`: todas las suites pasaron.
- Las cinco pruebas nuevas comprueban importación obligatoria, aridad, tipos, límites de dimensiones y diagnóstico de compilación sin GTK4.

## Limitación de esta validación

El entorno de construcción no tenía GTK4 y la instalación de `libgtk-4-dev` agotó el tiempo disponible. Por tanto, la rama compilada con `LUXION_HAVE_GTK4` y la ventana real todavía no se pudieron compilar ni ejecutar aquí. La implementación usa la API documentada de GTK4 (`GtkApplication`, `gtk_application_window_new`, `gtk_window_set_child` y `gtk_window_present`); esto no sustituye una prueba real en una sesión gráfica.

Para completar esa prueba en CachyOS/Arch Linux:

```bash
sudo pacman -S gtk4 pkgconf
make clean
make
./lux examples/window.lux
```

La prueba final debe hacerse dentro de una sesión Wayland o X11 con un servidor gráfico disponible.
