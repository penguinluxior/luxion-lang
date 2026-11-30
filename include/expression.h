#ifndef LUXION_EXPRESSION_H
#define LUXION_EXPRESSION_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "value.h"

typedef enum {
    EXPR_INTEGER,
    EXPR_FLOAT,
    EXPR_BOOLEAN,
    EXPR_STRING,
    EXPR_VARIABLE,
    EXPR_UNARY,
    EXPR_BINARY,
    EXPR_CALL
} ExpressionType;

typedef enum {
    EXPR_UNARY_PLUS,
    EXPR_UNARY_MINUS
} ExpressionUnaryOperator;

typedef enum {
    EXPR_ADD,
    EXPR_SUBTRACT,
    EXPR_MULTIPLY,
    EXPR_DIVIDE,
    EXPR_MODULO,
    EXPR_EQUAL,
    EXPR_NOT_EQUAL,
    EXPR_GREATER,
    EXPR_LESS,
    EXPR_GREATER_EQUAL,
    EXPR_LESS_EQUAL
} ExpressionBinaryOperator;

typedef struct Expression Expression;

struct Expression {
    ExpressionType type;
    int line;
    int col;
    union {
        int64_t integer;
        double floating;
        int boolean;
        char *string;
        char *variable;
        struct {
            ExpressionUnaryOperator op;
            Expression *operand;
        } unary;
        struct {
            ExpressionBinaryOperator op;
            Expression *left;
            Expression *right;
        } binary;
        struct {
            char *name;
            Expression **arguments;
            size_t count;
            size_t capacity;
        } call;
    } as;
};

Expression *expression_new_integer(int64_t value, int line, int col);
Expression *expression_new_float(double value, int line, int col);
Expression *expression_new_boolean(int value, int line, int col);
Expression *expression_new_string(const char *value, int line, int col);
Expression *expression_new_variable(const char *name, int line, int col);
Expression *expression_new_unary(ExpressionUnaryOperator op,
                                 Expression *operand, int line, int col);
Expression *expression_new_binary(ExpressionBinaryOperator op,
                                  Expression *left, Expression *right,
                                  int line, int col);
Expression *expression_new_call(const char *name, int line, int col);
int expression_call_add_argument(Expression *call, Expression *argument);
void expression_free(Expression *expression);
void expression_dump(const Expression *expression, FILE *out);

#endif
