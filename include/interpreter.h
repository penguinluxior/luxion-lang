#ifndef LUXION_INTERPRETER_H
#define LUXION_INTERPRETER_H

#include "ast.h"

/* Ejecuta un AST expandido y devuelve el codigo de salida del programa. */
int interpreter_run(const Program *program);

#endif
