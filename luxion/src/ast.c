#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ast.h"

static char *copy_string(const char *s)
{
    size_t n;
    char *copy;
    if (!s)
        return NULL;
    n = strlen(s);
    if (n == SIZE_MAX)
        return NULL;
    copy = malloc(n + 1);
    if (copy)
        memcpy(copy, s, n + 1);
    return copy;
}

static Node *node_alloc(NodeType type, int line, int col)
{
    Node *node = calloc(1, sizeof *node);
    if (!node)
        return NULL;
    node->type = type;
    node->line = line;
    node->col = col;
    return node;
}

Node *node_new_say(const char *text, int line, int col)
{
    Node *node = node_alloc(NODE_SAY, line, col);
    if (!node)
        return NULL;
    node->as.say.text = copy_string(text);
    if (!node->as.say.text) {
        free(node);
        return NULL;
    }
    return node;
}

Node *node_new_say_variable(const char *name, int line, int col)
{
    Node *node = node_alloc(NODE_SAY_VARIABLE, line, col);
    if (!node)
        return NULL;
    node->as.say_variable.name = copy_string(name);
    if (!node->as.say_variable.name) {
        free(node);
        return NULL;
    }
    return node;
}

Node *node_new_ask(const char *prompt, const char *name, int line, int col)
{
    Node *node;
    if (!prompt || !name)
        return NULL;
    node = node_alloc(NODE_ASK, line, col);
    if (!node)
        return NULL;
    node->as.ask.prompt = copy_string(prompt);
    node->as.ask.name = copy_string(name);
    if (!node->as.ask.prompt || !node->as.ask.name) {
        free(node->as.ask.prompt);
        free(node->as.ask.name);
        free(node);
        return NULL;
    }
    return node;
}

Node *node_new_assign(const char *name, Expression *value, int line, int col)
{
    Node *node;
    if (!name || !value)
        return NULL;
    node = node_alloc(NODE_ASSIGN, line, col);
    if (!node)
        return NULL;
    node->as.assign.name = copy_string(name);
    if (!node->as.assign.name) {
        free(node);
        return NULL;
    }
    node->as.assign.value = value;
    return node;
}


Node *node_new_if(int line, int col)
{
    return node_alloc(NODE_IF, line, col);
}

int node_if_add_branch(Node *node, Expression *condition, Program *body)
{
    IfBranch *new_branches;
    size_t new_capacity;

    if (!node || node->type != NODE_IF || !condition || !body ||
        node->as.if_statement.else_body)
        return -1;
    if (node->as.if_statement.branch_count ==
        node->as.if_statement.branch_capacity) {
        new_capacity = node->as.if_statement.branch_capacity
                           ? node->as.if_statement.branch_capacity * 2 : 2;
        if (new_capacity < node->as.if_statement.branch_capacity ||
            new_capacity > SIZE_MAX / sizeof *new_branches)
            return -1;
        new_branches = realloc(node->as.if_statement.branches,
                               new_capacity * sizeof *new_branches);
        if (!new_branches)
            return -1;
        node->as.if_statement.branches = new_branches;
        node->as.if_statement.branch_capacity = new_capacity;
    }
    node->as.if_statement.branches[node->as.if_statement.branch_count].condition =
        condition;
    node->as.if_statement.branches[node->as.if_statement.branch_count].body =
        body;
    node->as.if_statement.branch_count++;
    return 0;
}

int node_if_set_else(Node *node, Program *body)
{
    if (!node || node->type != NODE_IF || !body ||
        node->as.if_statement.else_body)
        return -1;
    node->as.if_statement.else_body = body;
    return 0;
}

Node *node_new_include(const char *path, int line, int col)
{
    Node *node = node_alloc(NODE_INCLUDE, line, col);
    if (!node)
        return NULL;
    node->as.include.path = copy_string(path);
    if (!node->as.include.path) {
        free(node);
        return NULL;
    }
    return node;
}

Node *node_new_end(int exit_code, int line, int col)
{
    Node *node = node_alloc(NODE_END, line, col);
    if (node)
        node->as.end.exit_code = exit_code;
    return node;
}

int node_set_source(Node *node, const char *source_file)
{
    char *copy;
    if (!node)
        return -1;
    if (!source_file) {
        free(node->source_file);
        node->source_file = NULL;
        return 0;
    }
    copy = copy_string(source_file);
    if (!copy)
        return -1;
    free(node->source_file);
    node->source_file = copy;
    return 0;
}

void node_free(Node *node)
{
    if (!node)
        return;
    switch (node->type) {
        case NODE_SAY:
            free(node->as.say.text);
            break;
        case NODE_SAY_VARIABLE:
            free(node->as.say_variable.name);
            break;
        case NODE_ASK:
            free(node->as.ask.prompt);
            free(node->as.ask.name);
            break;
        case NODE_ASSIGN:
            free(node->as.assign.name);
            expression_free(node->as.assign.value);
            break;
        case NODE_IF: {
            size_t i;
            for (i = 0; i < node->as.if_statement.branch_count; ++i) {
                expression_free(node->as.if_statement.branches[i].condition);
                program_free(node->as.if_statement.branches[i].body);
            }
            free(node->as.if_statement.branches);
            program_free(node->as.if_statement.else_body);
            break;
        }
        case NODE_INCLUDE:
            free(node->as.include.path);
            break;
        case NODE_END:
            break;
    }
    free(node->source_file);
    free(node);
}

Program *program_new(void)
{
    return calloc(1, sizeof(Program));
}

int program_add(Program *program, Node *node)
{
    int new_capacity;
    Node **new_nodes;
    if (!program || !node)
        return -1;
    if (program->count == program->capacity) {
        if (program->capacity > INT_MAX / 2)
            return -1;
        new_capacity = program->capacity ? program->capacity * 2 : 8;
        if ((size_t)new_capacity > SIZE_MAX / sizeof *new_nodes)
            return -1;
        new_nodes = realloc(program->nodes,
                            (size_t)new_capacity * sizeof *new_nodes);
        if (!new_nodes)
            return -1;
        program->nodes = new_nodes;
        program->capacity = new_capacity;
    }
    program->nodes[program->count++] = node;
    return 0;
}

void program_free(Program *program)
{
    int i;
    if (!program)
        return;
    for (i = 0; i < program->count; ++i)
        node_free(program->nodes[i]);
    free(program->nodes);
    free(program);
}

const char *node_type_name(NodeType type)
{
    switch (type) {
        case NODE_SAY: return "SAY";
        case NODE_SAY_VARIABLE: return "SAY_VARIABLE";
        case NODE_ASK: return "ASK";
        case NODE_ASSIGN: return "ASSIGN";
        case NODE_IF: return "IF";
        case NODE_INCLUDE: return "INCLUDE";
        case NODE_END: return "END";
    }
    return "?";
}

void ast_dump(const Program *program, FILE *out)
{
    int i;
    if (!program || !out)
        return;
    fprintf(out, "Program: %d statement(s)\n", program->count);
    for (i = 0; i < program->count; ++i) {
        const Node *node = program->nodes[i];
        fprintf(out, "  [%d:%d] %s", node->line, node->col,
                node_type_name(node->type));
        switch (node->type) {
            case NODE_SAY:
                fprintf(out, " \"%s\"", node->as.say.text);
                break;
            case NODE_SAY_VARIABLE:
                fprintf(out, " '%s'", node->as.say_variable.name);
                break;
            case NODE_ASK:
                fprintf(out, " \"%s\" -> %s", node->as.ask.prompt,
                        node->as.ask.name);
                break;
            case NODE_ASSIGN:
                fprintf(out, " %s = ", node->as.assign.name);
                expression_dump(node->as.assign.value, out);
                break;
            case NODE_IF: {
                size_t branch;
                for (branch = 0; branch < node->as.if_statement.branch_count; ++branch) {
                    fprintf(out, " branch[%zu] ", branch);
                    expression_dump(node->as.if_statement.branches[branch].condition, out);
                    fputc('\n', out);
                    ast_dump(node->as.if_statement.branches[branch].body, out);
                }
                if (node->as.if_statement.else_body) {
                    fputs(" else\n", out);
                    ast_dump(node->as.if_statement.else_body, out);
                }
                break;
            }
            case NODE_INCLUDE:
                fprintf(out, " <%s>", node->as.include.path);
                break;
            case NODE_END:
                fprintf(out, " %d", node->as.end.exit_code);
                break;
        }
        fputc('\n', out);
    }
}
