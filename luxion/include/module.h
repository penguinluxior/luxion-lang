#ifndef LUXION_MODULE_H
#define LUXION_MODULE_H

#include "ast.h"

#define LUXION_MODULE_ERROR_FILE_MAX 1024
#define LUXION_MODULE_ERROR_MESSAGE_MAX 256

typedef struct {
    char file[LUXION_MODULE_ERROR_FILE_MAX];
    int line;
    int col;
    char message[LUXION_MODULE_ERROR_MESSAGE_MAX];
} ModuleError;

/*
 * Carga el archivo principal y expande sus #include en orden.
 * Primero busca junto al archivo que incluye; despues en stdlib_dir.
 * stdlib_dir puede ser NULL (se usa "stdlib").
 * El llamador libera el AST devuelto con program_free().
 */
Program *module_load_program(const char *entry_path,
                             const char *stdlib_dir,
                             ModuleError *err);

#endif
