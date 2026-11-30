#ifndef LUXION_PARSER_H
#define LUXION_PARSER_H

#include "ast.h"

typedef struct {
    int line;
    int col;
    char message[160];
} ParseError;

/* API compatible con los tests existentes. */
Program *parse_program(const char *source, ParseError *err);

/* Variante que conserva el nombre del archivo en cada nodo del AST. */
Program *parse_program_named(const char *source,
                             const char *source_name,
                             ParseError *err);

#endif
