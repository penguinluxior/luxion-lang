#include <inttypes.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "expression.h"

static char *copy_string(const char *source)
{
    size_t length;
    char *copy;
    if (!source)
        return NULL;
    length = strlen(source);
    if (length == SIZE_MAX)
        return NULL;
    copy = malloc(length + 1);
    if (copy)
        memcpy(copy, source, length + 1);
    return copy;
}

static Expression *expression_alloc(ExpressionType type, int line, int col)
{
    Expression *expression = calloc(1, sizeof *expression);
    if (!expression)
        return NULL;
    expression->type = type;
    expression->line = line;
    expression->col = col;
    return expression;
}

Expression *expression_new_integer(int64_t value, int line, int col)
{
    Expression *e = expression_alloc(EXPR_INTEGER, line, col);
    if (e)
        e->as.integer = value;
    return e;
}

Expression *expression_new_float(double value, int line, int col)
{
    Expression *e = expression_alloc(EXPR_FLOAT, line, col);
    if (e)
        e->as.floating = value;
    return e;
}

Expression *expression_new_boolean(int value, int line, int col)
{
    Expression *e = expression_alloc(EXPR_BOOLEAN, line, col);
    if (e)
        e->as.boolean = value != 0;
    return e;
}

Expression *expression_new_string(const char *value, int line, int col)
{
    Expression *e = expression_alloc(EXPR_STRING, line, col);
    if (!e)
        return NULL;
    e->as.string = copy_string(value);
    if (!e->as.string) {
        free(e);
        return NULL;
    }
    return e;
}

Expression *expression_new_variable(const char *name, int line, int col)
{
    Expression *e = expression_alloc(EXPR_VARIABLE, line, col);
    if (!e)
        return NULL;
    e->as.variable = copy_string(name);
    if (!e->as.variable) {
        free(e);
        return NULL;
    }
    return e;
}

Expression *expression_new_unary(ExpressionUnaryOperator op,
                                 Expression *operand, int line, int col)
{
    Expression *e = expression_alloc(EXPR_UNARY, line, col);
    if (e) {
        e->as.unary.op = op;
        e->as.unary.operand = operand;
    }
    return e;
}

Expression *expression_new_binary(ExpressionBinaryOperator op,
                                  Expression *left, Expression *right,
                                  int line, int col)
{
    Expression *e = expression_alloc(EXPR_BINARY, line, col);
    if (e) {
        e->as.binary.op = op;
        e->as.binary.left = left;
        e->as.binary.right = right;
    }
    return e;
}

Expression *expression_new_call(const char *name, int line, int col)
{
    Expression *e = expression_alloc(EXPR_CALL, line, col);
    if (!e)
        return NULL;
    e->as.call.name = copy_string(name);
    if (!e->as.call.name) {
        free(e);
        return NULL;
    }
    return e;
}

int expression_call_add_argument(Expression *call, Expression *argument)
{
    Expression **new_arguments;
    size_t new_capacity;

    if (!call || call->type != EXPR_CALL || !argument)
        return -1;
    if (call->as.call.count == call->as.call.capacity) {
        new_capacity = call->as.call.capacity ? call->as.call.capacity * 2 : 4;
        if (new_capacity < call->as.call.capacity ||
            new_capacity > SIZE_MAX / sizeof *new_arguments)
            return -1;
        new_arguments = realloc(call->as.call.arguments,
                                new_capacity * sizeof *new_arguments);
        if (!new_arguments)
            return -1;
        call->as.call.arguments = new_arguments;
        call->as.call.capacity = new_capacity;
    }
    call->as.call.arguments[call->as.call.count++] = argument;
    return 0;
}

void expression_free(Expression *expression)
{
    size_t i;
    if (!expression)
        return;
    switch (expression->type) {
        case EXPR_STRING:
            free(expression->as.string);
            break;
        case EXPR_VARIABLE:
            free(expression->as.variable);
            break;
        case EXPR_UNARY:
            expression_free(expression->as.unary.operand);
            break;
        case EXPR_BINARY:
            expression_free(expression->as.binary.left);
            expression_free(expression->as.binary.right);
            break;
        case EXPR_CALL:
            free(expression->as.call.name);
            for (i = 0; i < expression->as.call.count; ++i)
                expression_free(expression->as.call.arguments[i]);
            free(expression->as.call.arguments);
            break;
        case EXPR_INTEGER:
        case EXPR_FLOAT:
        case EXPR_BOOLEAN:
            break;
    }
    free(expression);
}

static void dump_operator(FILE *out, ExpressionBinaryOperator op)
{
    switch (op) {
        case EXPR_ADD: fputc('+', out); break;
        case EXPR_SUBTRACT: fputc('-', out); break;
        case EXPR_MULTIPLY: fputc('*', out); break;
        case EXPR_DIVIDE: fputc('/', out); break;
        case EXPR_MODULO: fputc('%', out); break;
        case EXPR_EQUAL: fputs("==", out); break;
        case EXPR_NOT_EQUAL: fputs("!=", out); break;
        case EXPR_GREATER: fputc('>', out); break;
        case EXPR_LESS: fputc('<', out); break;
        case EXPR_GREATER_EQUAL: fputs(">=", out); break;
        case EXPR_LESS_EQUAL: fputs("<=", out); break;
    }
}

void expression_dump(const Expression *expression, FILE *out)
{
    size_t i;
    if (!expression || !out)
        return;
    switch (expression->type) {
        case EXPR_INTEGER:
            fprintf(out, "%" PRId64, expression->as.integer);
            break;
        case EXPR_FLOAT:
            fprintf(out, "%.15g", expression->as.floating);
            break;
        case EXPR_BOOLEAN:
            fputs(expression->as.boolean ? "true" : "false", out);
            break;
        case EXPR_STRING:
            fprintf(out, "\"%s\"", expression->as.string);
            break;
        case EXPR_VARIABLE:
            fputs(expression->as.variable, out);
            break;
        case EXPR_UNARY:
            fputc('(', out);
            fputc(expression->as.unary.op == EXPR_UNARY_MINUS ? '-' : '+', out);
            expression_dump(expression->as.unary.operand, out);
            fputc(')', out);
            break;
        case EXPR_BINARY:
            fputc('(', out);
            expression_dump(expression->as.binary.left, out);
            fputc(' ', out);
            dump_operator(out, expression->as.binary.op);
            fputc(' ', out);
            expression_dump(expression->as.binary.right, out);
            fputc(')', out);
            break;
        case EXPR_CALL:
            fprintf(out, "%s(", expression->as.call.name);
            for (i = 0; i < expression->as.call.count; ++i) {
                if (i)
                    fputs(", ", out);
                expression_dump(expression->as.call.arguments[i], out);
            }
            fputc(')', out);
            break;
    }
}
