#ifndef LUXION_AST_H
#define LUXION_AST_H

#include <stdio.h>
#include "expression.h"

typedef struct Program Program;

typedef struct {
    Expression *condition;
    Program *body;
} IfBranch;

typedef enum {
    NODE_SAY,
    NODE_SAY_VARIABLE,
    NODE_ASK,
    NODE_ASSIGN,
    NODE_IF,
    NODE_INCLUDE,
    NODE_END
} NodeType;

typedef struct {
    NodeType type;
    int line;
    int col;
    char *source_file;
    union {
        struct { char *text; } say;
        struct { char *name; } say_variable;
        struct { char *prompt; char *name; } ask;
        struct { char *name; Expression *value; } assign;
        struct {
            IfBranch *branches;
            size_t branch_count;
            size_t branch_capacity;
            Program *else_body;
        } if_statement;
        struct { char *path; } include;
        struct { int exit_code; } end;
    } as;
} Node;

#define LUXION_NATIVE_LIBRARY_MATH    0x01u
#define LUXION_NATIVE_LIBRARY_WINDOWS 0x02u

struct Program {
    Node **nodes;
    int count;
    int capacity;
    unsigned int native_libraries;
};

Node *node_new_say(const char *text, int line, int col);
Node *node_new_say_variable(const char *name, int line, int col);
Node *node_new_ask(const char *prompt, const char *name, int line, int col);
/* Takes ownership of value only when construction succeeds. */
Node *node_new_assign(const char *name, Expression *value, int line, int col);
Node *node_new_if(int line, int col);
/* Takes ownership of condition and body only when it returns 0. */
int node_if_add_branch(Node *node, Expression *condition, Program *body);
/* Takes ownership of body only when it returns 0. */
int node_if_set_else(Node *node, Program *body);
Node *node_new_include(const char *path, int line, int col);
Node *node_new_end(int exit_code, int line, int col);
int node_set_source(Node *node, const char *source_file);
void node_free(Node *node);

Program *program_new(void);
/* Toma posesion del nodo solo si devuelve 0. */
int program_add(Program *program, Node *node);
void program_free(Program *program);

const char *node_type_name(NodeType type);
void ast_dump(const Program *program, FILE *out);

#endif
