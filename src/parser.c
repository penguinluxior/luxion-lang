#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lexer.h"
#include "parser.h"

#define PARSER_MAX_EXPRESSION_DEPTH 256
#define PARSER_MAX_BLOCK_DEPTH 128

typedef struct {
    Lexer lx;
    Token cur;
    ParseError *err;
    const char *source_name;
    unsigned int expression_depth;
    unsigned int block_depth;
} Parser;

static void advance(Parser *p)
{
    p->cur = lexer_next(&p->lx);
}

static int fail_at(Parser *p, int line, int col, const char *fmt, ...)
{
    va_list ap;
    p->err->line = line;
    p->err->col = col;
    va_start(ap, fmt);
    vsnprintf(p->err->message, sizeof p->err->message, fmt, ap);
    va_end(ap);
    return -1;
}

static int fail_oom(Parser *p)
{
    return fail_at(p, p->cur.line, p->cur.col, "Out of memory");
}

static int unexpected(Parser *p, const char *message)
{
    if (p->cur.type == TOKEN_ERROR)
        return fail_at(p, p->cur.line, p->cur.col, "%s", p->cur.value);
    return fail_at(p, p->cur.line, p->cur.col, "%s", message);
}

static int unexpected_token(Parser *p)
{
    const char *name = token_type_name(p->cur.type);
    if (p->cur.value[0] != '\0')
        return fail_at(p, p->cur.line, p->cur.col,
                       "Unexpected token %s '%.40s'", name, p->cur.value);
    return fail_at(p, p->cur.line, p->cur.col, "Unexpected token %s", name);
}

static int expect_eol(Parser *p, const char *message)
{
    if (p->cur.type == TOKEN_NEWLINE) {
        advance(p);
        return 0;
    }
    if (p->cur.type == TOKEN_EOF)
        return 0;
    return unexpected(p, message);
}

static int set_node_source(Parser *p, Node *node)
{
    if (node_set_source(node, p->source_name) < 0)
        return fail_oom(p);
    return 0;
}

static int binary_precedence(TokenType type)
{
    switch (type) {
        case TOKEN_EQUAL_EQUAL:
        case TOKEN_BANG_EQUAL:
        case TOKEN_GREATER:
        case TOKEN_LESS:
        case TOKEN_GREATER_EQUAL:
        case TOKEN_LESS_EQUAL:
            return 5;
        case TOKEN_PLUS:
        case TOKEN_MINUS:
            return 10;
        case TOKEN_STAR:
        case TOKEN_SLASH:
        case TOKEN_PERCENT:
            return 20;
        default:
            return 0;
    }
}

static ExpressionBinaryOperator binary_operator(TokenType type)
{
    switch (type) {
        case TOKEN_PLUS: return EXPR_ADD;
        case TOKEN_MINUS: return EXPR_SUBTRACT;
        case TOKEN_STAR: return EXPR_MULTIPLY;
        case TOKEN_SLASH: return EXPR_DIVIDE;
        case TOKEN_PERCENT: return EXPR_MODULO;
        case TOKEN_EQUAL_EQUAL: return EXPR_EQUAL;
        case TOKEN_BANG_EQUAL: return EXPR_NOT_EQUAL;
        case TOKEN_GREATER: return EXPR_GREATER;
        case TOKEN_LESS: return EXPR_LESS;
        case TOKEN_GREATER_EQUAL: return EXPR_GREATER_EQUAL;
        case TOKEN_LESS_EQUAL: return EXPR_LESS_EQUAL;
        default: return EXPR_ADD;
    }
}

static Expression *parse_expression(Parser *p, int minimum_precedence);

static Expression *parse_call(Parser *p, const char *name,
                              int line, int col)
{
    Expression *call = expression_new_call(name, line, col);
    if (!call) {
        fail_oom(p);
        return NULL;
    }

    advance(p); /* '(' */
    if (p->cur.type != TOKEN_RPAREN) {
        for (;;) {
            Expression *argument = parse_expression(p, 1);
            if (!argument) {
                expression_free(call);
                return NULL;
            }
            if (expression_call_add_argument(call, argument) < 0) {
                expression_free(argument);
                expression_free(call);
                fail_oom(p);
                return NULL;
            }
            if (p->cur.type != TOKEN_COMMA)
                break;
            advance(p);
            if (p->cur.type == TOKEN_RPAREN) {
                fail_at(p, p->cur.line, p->cur.col,
                        "Expected an argument after ','");
                expression_free(call);
                return NULL;
            }
        }
    }
    if (p->cur.type != TOKEN_RPAREN) {
        unexpected(p, "Expected ')' after function arguments");
        expression_free(call);
        return NULL;
    }
    advance(p);
    return call;
}

static Expression *parse_primary(Parser *p)
{
    Expression *expression = NULL;
    int line = p->cur.line;
    int col = p->cur.col;

    switch (p->cur.type) {
        case TOKEN_INT: {
            long long number;
            char *end = NULL;
            errno = 0;
            number = strtoll(p->cur.value, &end, 10);
            if (errno == ERANGE || !end || *end != '\0') {
                fail_at(p, line, col, "Integer literal out of range");
                return NULL;
            }
            expression = expression_new_integer((int64_t)number, line, col);
            advance(p);
            break;
        }
        case TOKEN_FLOAT: {
            double number;
            char *end = NULL;
            errno = 0;
            number = strtod(p->cur.value, &end);
            if (errno == ERANGE || !end || *end != '\0' || !isfinite(number)) {
                fail_at(p, line, col, "Floating-point literal out of range");
                return NULL;
            }
            expression = expression_new_float(number, line, col);
            advance(p);
            break;
        }
        case TOKEN_TRUE:
            expression = expression_new_boolean(1, line, col);
            advance(p);
            break;
        case TOKEN_FALSE:
            expression = expression_new_boolean(0, line, col);
            advance(p);
            break;
        case TOKEN_STRING:
            expression = expression_new_string(p->cur.value, line, col);
            advance(p);
            break;
        case TOKEN_IDENTIFIER: {
            char name[TOKEN_VALUE_MAX];
            snprintf(name, sizeof name, "%s", p->cur.value);
            advance(p);
            if (p->cur.type == TOKEN_LPAREN)
                return parse_call(p, name, line, col);
            expression = expression_new_variable(name, line, col);
            break;
        }
        case TOKEN_LPAREN:
            advance(p);
            expression = parse_expression(p, 1);
            if (!expression)
                return NULL;
            if (p->cur.type != TOKEN_RPAREN) {
                unexpected(p, "Expected ')' to close expression");
                expression_free(expression);
                return NULL;
            }
            advance(p);
            return expression;
        case TOKEN_ERROR:
            unexpected(p, "Invalid token");
            return NULL;
        default:
            unexpected(p, "Expected a value or expression");
            return NULL;
    }

    if (!expression)
        fail_oom(p);
    return expression;
}

static Expression *parse_unary(Parser *p)
{
    TokenType operator_type;
    int line, col;
    Expression *operand;
    Expression *expression;

    if (p->cur.type != TOKEN_PLUS && p->cur.type != TOKEN_MINUS)
        return parse_primary(p);

    if (++p->expression_depth > PARSER_MAX_EXPRESSION_DEPTH) {
        p->expression_depth--;
        fail_at(p, p->cur.line, p->cur.col,
                "Maximum expression nesting depth exceeded");
        return NULL;
    }
    operator_type = p->cur.type;
    line = p->cur.line;
    col = p->cur.col;
    advance(p);

    /* Allow the one extra magnitude needed to spell INT64_MIN. */
    if (operator_type == TOKEN_MINUS && p->cur.type == TOKEN_INT) {
        unsigned long long magnitude;
        char *end = NULL;
        errno = 0;
        magnitude = strtoull(p->cur.value, &end, 10);
        if (errno == 0 && end && *end == '\0' &&
            magnitude == (unsigned long long)INT64_MAX + 1ULL) {
            Expression *minimum = expression_new_integer(INT64_MIN, line, col);
            if (!minimum)
                fail_oom(p);
            else
                advance(p);
            p->expression_depth--;
            return minimum;
        }
    }

    operand = parse_unary(p);
    if (!operand) {
        p->expression_depth--;
        return NULL;
    }
    expression = expression_new_unary(
        operator_type == TOKEN_MINUS ? EXPR_UNARY_MINUS : EXPR_UNARY_PLUS,
        operand, line, col);
    if (!expression) {
        expression_free(operand);
        fail_oom(p);
    }
    p->expression_depth--;
    return expression;
}

static Expression *parse_expression(Parser *p, int minimum_precedence)
{
    Expression *left;
    int comparison_seen = 0;

    if (++p->expression_depth > PARSER_MAX_EXPRESSION_DEPTH) {
        p->expression_depth--;
        fail_at(p, p->cur.line, p->cur.col,
                "Maximum expression nesting depth exceeded");
        return NULL;
    }

    left = parse_unary(p);
    if (!left) {
        p->expression_depth--;
        return NULL;
    }

    for (;;) {
        int precedence = binary_precedence(p->cur.type);
        TokenType token_type;
        int line, col;
        Expression *right;
        Expression *combined;

        if (precedence < minimum_precedence || precedence == 0)
            break;
        if (precedence == 5) {
            if (comparison_seen) {
                expression_free(left);
                p->expression_depth--;
                fail_at(p, p->cur.line, p->cur.col,
                        "Chained comparisons are not supported");
                return NULL;
            }
            comparison_seen = 1;
        }

        token_type = p->cur.type;
        line = p->cur.line;
        col = p->cur.col;
        advance(p);
        right = parse_expression(p, precedence + 1);
        if (!right) {
            expression_free(left);
            p->expression_depth--;
            return NULL;
        }
        combined = expression_new_binary(binary_operator(token_type),
                                         left, right, line, col);
        if (!combined) {
            expression_free(left);
            expression_free(right);
            fail_oom(p);
            p->expression_depth--;
            return NULL;
        }
        left = combined;
    }

    p->expression_depth--;
    return left;
}

static int parse_say(Parser *p, Program *program)
{
    int line = p->cur.line;
    int col = p->cur.col;
    Node *node;

    advance(p);
    if (p->cur.type == TOKEN_STRING) {
        node = node_new_say(p->cur.value, line, col);
    } else if (p->cur.type == TOKEN_REF) {
        node = node_new_say_variable(p->cur.value, line, col);
    } else {
        return unexpected(p, "Expected string or 'variable' after say");
    }
    if (!node)
        return fail_oom(p);
    if (set_node_source(p, node) < 0) {
        node_free(node);
        return -1;
    }
    advance(p);
    if (expect_eol(p, "Expected end of line after say") < 0) {
        node_free(node);
        return -1;
    }
    if (program_add(program, node) < 0) {
        node_free(node);
        return fail_oom(p);
    }
    return 0;
}

static int parse_ask(Parser *p, Program *program)
{
    int line = p->cur.line;
    int col = p->cur.col;
    char prompt[TOKEN_VALUE_MAX];
    char name[TOKEN_VALUE_MAX];
    Node *node;

    advance(p);
    if (p->cur.type != TOKEN_STRING)
        return unexpected(p, "Expected a prompt string after ask");
    snprintf(prompt, sizeof prompt, "%s", p->cur.value);
    advance(p);

    if (p->cur.type != TOKEN_AND)
        return unexpected(p, "Expected 'and' after ask prompt");
    advance(p);

    if (p->cur.type != TOKEN_INPUT)
        return unexpected(p, "Expected 'input' after 'and'");
    advance(p);

    if (p->cur.type != TOKEN_COLON)
        return unexpected(p, "Expected ':' after input");
    advance(p);

    if (p->cur.type != TOKEN_IDENTIFIER)
        return unexpected(p, "Expected a variable name after 'input:'");
    snprintf(name, sizeof name, "%s", p->cur.value);
    advance(p);

    if (expect_eol(p, "Expected end of line after ask") < 0)
        return -1;

    node = node_new_ask(prompt, name, line, col);
    if (!node)
        return fail_oom(p);
    if (set_node_source(p, node) < 0) {
        node_free(node);
        return -1;
    }
    if (program_add(program, node) < 0) {
        node_free(node);
        return fail_oom(p);
    }
    return 0;
}

static int parse_include(Parser *p, Program *program)
{
    int line = p->cur.line;
    int col = p->cur.col;
    Node *node;

    advance(p);
    if (p->cur.type != TOKEN_LIBPATH)
        return unexpected(p, "Expected <library.l> after #include");
    node = node_new_include(p->cur.value, line, col);
    if (!node)
        return fail_oom(p);
    if (set_node_source(p, node) < 0) {
        node_free(node);
        return -1;
    }
    advance(p);
    if (expect_eol(p, "Expected end of line after include path") < 0) {
        node_free(node);
        return -1;
    }
    if (program_add(program, node) < 0) {
        node_free(node);
        return fail_oom(p);
    }
    return 0;
}

static int parse_assignment(Parser *p, Program *program)
{
    char name[TOKEN_VALUE_MAX];
    int line = p->cur.line;
    int col = p->cur.col;
    Expression *value;
    Node *node;

    snprintf(name, sizeof name, "%s", p->cur.value);
    advance(p);
    if (p->cur.type != TOKEN_EQUALS)
        return fail_at(p, line, col, "Expected '=' after variable name");
    advance(p);

    /* Keep the previously proposed explicit form: result = calculate 1 + 2. */
    if (p->cur.type == TOKEN_CALCULATE)
        advance(p);

    value = parse_expression(p, 1);
    if (!value)
        return -1;
    if (expect_eol(p, "Expected end of line after assignment") < 0) {
        expression_free(value);
        return -1;
    }
    node = node_new_assign(name, value, line, col);
    if (!node) {
        expression_free(value);
        return fail_oom(p);
    }
    if (set_node_source(p, node) < 0) {
        node_free(node);
        return -1;
    }
    if (program_add(program, node) < 0) {
        node_free(node);
        return fail_oom(p);
    }
    return 0;
}

static int parse_end(Parser *p, Program *program)
{
    int line = p->cur.line;
    int col = p->cur.col;
    int code_line, code_col;
    long code;
    Node *node;

    advance(p);
    if (p->cur.type != TOKEN_INT)
        return unexpected(p, "Expected integer exit code after end");
    code_line = p->cur.line;
    code_col = p->cur.col;
    errno = 0;
    code = strtol(p->cur.value, NULL, 10);
    if (errno == ERANGE || code < 0 || code > INT_MAX)
        return fail_at(p, code_line, code_col, "Exit code out of range");
    advance(p);
    if (p->cur.type != TOKEN_SEMICOLON)
        return unexpected(p, "Expected ';' after exit code");
    advance(p);
    if (expect_eol(p, "Expected end of line after ';'") < 0)
        return -1;
    node = node_new_end((int)code, line, col);
    if (!node)
        return fail_oom(p);
    if (set_node_source(p, node) < 0) {
        node_free(node);
        return -1;
    }
    if (program_add(program, node) < 0) {
        node_free(node);
        return fail_oom(p);
    }
    return 0;
}

static int parse_statement(Parser *p, Program *program, int in_block);
static int parse_block(Parser *p, Program *program, int allow_else);

static int current_end_closes_block(Parser *p)
{
    Lexer lookahead;
    Token next;
    if (p->cur.type != TOKEN_END)
        return 0;
    lookahead = p->lx;
    next = lexer_next(&lookahead);
    return next.type == TOKEN_NEWLINE || next.type == TOKEN_EOF;
}

/* Parses an if/else-if/else chain closed by one bare `end`. */
static int parse_if_impl(Parser *p, Program *program)
{
    int line = p->cur.line;
    int col = p->cur.col;
    Node *node = node_new_if(line, col);
    int finished = 0;

    if (!node)
        return fail_oom(p);
    if (set_node_source(p, node) < 0) {
        node_free(node);
        return -1;
    }

    advance(p); /* if */
    for (;;) {
        Expression *condition;
        Program *body;
        int block_status;

        condition = parse_expression(p, 1);
        if (!condition) {
            node_free(node);
            return -1;
        }
        if (p->cur.type != TOKEN_NEWLINE) {
            expression_free(condition);
            unexpected(p, "Expected end of line after if condition");
            node_free(node);
            return -1;
        }
        advance(p);

        body = program_new();
        if (!body) {
            expression_free(condition);
            node_free(node);
            return fail_oom(p);
        }
        block_status = parse_block(p, body, 1);
        if (block_status < 0) {
            expression_free(condition);
            program_free(body);
            node_free(node);
            return -1;
        }
        if (node_if_add_branch(node, condition, body) < 0) {
            expression_free(condition);
            program_free(body);
            node_free(node);
            return fail_oom(p);
        }

        if (block_status == 0) {
            /* A bare `end` closed the complete if chain. */
            advance(p);
            if (expect_eol(p, "Expected end of line after if block") < 0) {
                node_free(node);
                return -1;
            }
            finished = 1;
            break;
        }

        /* `else` was reached. It either starts another condition or the
         * final fallback branch. */
        advance(p);
        if (p->cur.type == TOKEN_IF) {
            advance(p);
            continue;
        }

        if (p->cur.type != TOKEN_NEWLINE) {
            unexpected(p, "Expected 'if' or end of line after 'else'");
            node_free(node);
            return -1;
        }
        advance(p);
        body = program_new();
        if (!body) {
            node_free(node);
            return fail_oom(p);
        }
        block_status = parse_block(p, body, 0);
        if (block_status < 0) {
            program_free(body);
            node_free(node);
            return -1;
        }
        if (block_status > 0) {
            program_free(body);
            fail_at(p, p->cur.line, p->cur.col,
                    "Only one else clause is allowed");
            node_free(node);
            return -1;
        }
        if (node_if_set_else(node, body) < 0) {
            program_free(body);
            node_free(node);
            return fail_oom(p);
        }
        advance(p); /* closing bare end */
        if (expect_eol(p, "Expected end of line after if block") < 0) {
            node_free(node);
            return -1;
        }
        finished = 1;
        break;
    }

    if (!finished) {
        node_free(node);
        return fail_at(p, line, col, "Incomplete if statement");
    }
    if (program_add(program, node) < 0) {
        node_free(node);
        return fail_oom(p);
    }
    return 0;
}

static int parse_if(Parser *p, Program *program)
{
    int status;
    if (p->block_depth >= PARSER_MAX_BLOCK_DEPTH)
        return fail_at(p, p->cur.line, p->cur.col,
                       "Maximum conditional nesting depth exceeded");
    p->block_depth++;
    status = parse_if_impl(p, program);
    p->block_depth--;
    return status;
}

/* Returns 1 when an allowed `else` marker is reached, 0 at bare `end`. */
static int parse_block(Parser *p, Program *program, int allow_else)
{
    while (p->cur.type != TOKEN_EOF) {
        int rc;
        if (p->cur.type == TOKEN_NEWLINE) {
            advance(p);
            continue;
        }
        if (p->cur.type == TOKEN_ELSE) {
            if (allow_else)
                return 1;
            return fail_at(p, p->cur.line, p->cur.col,
                           "Unexpected 'else' after an else clause");
        }
        if (p->cur.type == TOKEN_END && current_end_closes_block(p))
            return 0;
        if (p->cur.type == TOKEN_END) {
            return fail_at(p, p->cur.line, p->cur.col,
                           "Use a bare 'end' to close an if block; program exit codes are only allowed at top level");
        }
        rc = parse_statement(p, program, 1);
        if (rc < 0)
            return -1;
    }
    return fail_at(p, p->cur.line, p->cur.col,
                   "Expected 'end' to close if block");
}

static int parse_statement(Parser *p, Program *program, int in_block)
{
    switch (p->cur.type) {
        case TOKEN_SAY:
            return parse_say(p, program);
        case TOKEN_ASK:
            return parse_ask(p, program);
        case TOKEN_INCLUDE:
            if (in_block)
                return fail_at(p, p->cur.line, p->cur.col,
                               "#include directives must be at top level");
            return parse_include(p, program);
        case TOKEN_END:
            if (in_block)
                return fail_at(p, p->cur.line, p->cur.col,
                               "Unexpected 'end' inside if block");
            return parse_end(p, program);
        case TOKEN_IF:
            return parse_if(p, program);
        case TOKEN_IDENTIFIER:
            return parse_assignment(p, program);
        default:
            return unexpected_token(p);
    }
}

Program *parse_program_named(const char *source,
                             const char *source_name,
                             ParseError *err)
{
    ParseError local;
    Parser p;
    Program *program;
    int seen_end = 0;

    memset(&p, 0, sizeof p);
    p.err = err ? err : &local;
    p.err->line = 0;
    p.err->col = 0;
    p.err->message[0] = '\0';
    p.source_name = source_name;
    if (!source) {
        fail_at(&p, 0, 0, "Invalid null source");
        return NULL;
    }
    program = program_new();
    if (!program) {
        fail_at(&p, 0, 0, "Out of memory");
        return NULL;
    }
    lexer_init(&p.lx, source);
    advance(&p);

    while (p.cur.type != TOKEN_EOF) {
        int rc;
        if (p.cur.type == TOKEN_NEWLINE) {
            advance(&p);
            continue;
        }
        if (p.cur.type == TOKEN_ERROR) {
            unexpected(&p, "Invalid token");
            goto fail;
        }
        if (seen_end) {
            fail_at(&p, p.cur.line, p.cur.col,
                    "Unexpected code after end");
            goto fail;
        }
        if (p.cur.type == TOKEN_END)
            seen_end = 1;
        rc = parse_statement(&p, program, 0);
        if (rc < 0)
            goto fail;
    }
    return program;

fail:
    program_free(program);
    return NULL;
}

Program *parse_program(const char *source, ParseError *err)
{
    return parse_program_named(source, NULL, err);
}
