#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "lexer.h"

static char peek(const Lexer *lx)
{
    return lx->src[lx->pos];
}

static char peek_next(const Lexer *lx)
{
    return lx->src[lx->pos] ? lx->src[lx->pos + 1] : '\0';
}

static char advance(Lexer *lx)
{
    char c = lx->src[lx->pos++];
    if (c == '\n') {
        lx->line++;
        lx->col = 1;
    } else {
        lx->col++;
    }
    return c;
}

static Token make_token(TokenType type, int line, int col)
{
    Token token;
    token.type = type;
    token.value[0] = '\0';
    token.line = line;
    token.col = col;
    return token;
}

static Token make_error(const char *message, int line, int col)
{
    Token token = make_token(TOKEN_ERROR, line, col);
    snprintf(token.value, sizeof token.value, "%s", message);
    return token;
}

static TokenType keyword_type(const char *word)
{
    if (strcmp(word, "say") == 0) return TOKEN_SAY;
    if (strcmp(word, "ask") == 0) return TOKEN_ASK;
    if (strcmp(word, "end") == 0) return TOKEN_END;
    if (strcmp(word, "and") == 0) return TOKEN_AND;
    if (strcmp(word, "input") == 0) return TOKEN_INPUT;
    if (strcmp(word, "calculate") == 0) return TOKEN_CALCULATE;
    if (strcmp(word, "true") == 0) return TOKEN_TRUE;
    if (strcmp(word, "false") == 0) return TOKEN_FALSE;
    if (strcmp(word, "if") == 0) return TOKEN_IF;
    if (strcmp(word, "else") == 0) return TOKEN_ELSE;
    return TOKEN_IDENTIFIER;
}

static Token lex_string(Lexer *lx, int line, int col)
{
    Token token = make_token(TOKEN_STRING, line, col);
    int used = 0;
    int too_long = 0;

    advance(lx);
    while (peek(lx) != '"') {
        char c = peek(lx);
        if (c == '\0' || c == '\n')
            return make_error("Unclosed string", line, col);
        if (used < TOKEN_VALUE_MAX - 1)
            token.value[used++] = c;
        else
            too_long = 1;
        advance(lx);
    }
    advance(lx);
    token.value[used] = '\0';
    if (too_long)
        return make_error("Token too long", line, col);
    return token;
}

static Token lex_ref(Lexer *lx, int line, int col)
{
    Token token = make_token(TOKEN_REF, line, col);
    int used = 0;
    int too_long = 0;

    advance(lx);
    while (peek(lx) != '\'') {
        char c = peek(lx);
        if (c == '\0' || c == '\n')
            return make_error("Unclosed reference", line, col);
        if (used < TOKEN_VALUE_MAX - 1)
            token.value[used++] = c;
        else
            too_long = 1;
        advance(lx);
    }
    advance(lx);
    token.value[used] = '\0';
    if (too_long)
        return make_error("Token too long", line, col);
    if (used == 0)
        return make_error("Empty reference", line, col);
    return token;
}

static Token lex_number(Lexer *lx, int line, int col)
{
    Token token = make_token(TOKEN_INT, line, col);
    int used = 0;
    int too_long = 0;

    while (isdigit((unsigned char)peek(lx))) {
        if (used < TOKEN_VALUE_MAX - 1)
            token.value[used++] = peek(lx);
        else
            too_long = 1;
        advance(lx);
    }
    if (peek(lx) == '.' && isdigit((unsigned char)peek_next(lx))) {
        token.type = TOKEN_FLOAT;
        if (used < TOKEN_VALUE_MAX - 1)
            token.value[used++] = peek(lx);
        else
            too_long = 1;
        advance(lx);
        while (isdigit((unsigned char)peek(lx))) {
            if (used < TOKEN_VALUE_MAX - 1)
                token.value[used++] = peek(lx);
            else
                too_long = 1;
            advance(lx);
        }
    }
    token.value[used] = '\0';
    if (too_long)
        return make_error("Token too long", line, col);
    return token;
}

static Token lex_word(Lexer *lx, int line, int col)
{
    Token token = make_token(TOKEN_IDENTIFIER, line, col);
    int used = 0;
    int too_long = 0;

    while (isalnum((unsigned char)peek(lx)) || peek(lx) == '_') {
        if (used < TOKEN_VALUE_MAX - 1)
            token.value[used++] = peek(lx);
        else
            too_long = 1;
        advance(lx);
    }
    token.value[used] = '\0';
    if (too_long)
        return make_error("Token too long", line, col);
    token.type = keyword_type(token.value);
    return token;
}

static Token lex_directive(Lexer *lx, int line, int col)
{
    char word[TOKEN_VALUE_MAX];
    int used = 0;
    int too_long = 0;

    advance(lx);
    while (isalpha((unsigned char)peek(lx))) {
        if (used < TOKEN_VALUE_MAX - 1)
            word[used++] = peek(lx);
        else
            too_long = 1;
        advance(lx);
    }
    word[used] = '\0';
    if (too_long)
        return make_error("Directive too long", line, col);
    if (strcmp(word, "include") != 0)
        return make_error("Unknown directive", line, col);
    lx->expect_lib = 1;
    return make_token(TOKEN_INCLUDE, line, col);
}

static Token lex_libpath(Lexer *lx, int line, int col)
{
    Token token = make_token(TOKEN_LIBPATH, line, col);
    int used = 0;
    int too_long = 0;

    advance(lx);
    while (peek(lx) != '>') {
        char c = peek(lx);
        if (c == '\0' || c == '\n')
            return make_error("Unclosed library path", line, col);
        if (used < TOKEN_VALUE_MAX - 1)
            token.value[used++] = c;
        else
            too_long = 1;
        advance(lx);
    }
    advance(lx);
    token.value[used] = '\0';
    if (too_long)
        return make_error("Token too long", line, col);
    if (used == 0)
        return make_error("Empty library path", line, col);
    return token;
}

void lexer_init(Lexer *lx, const char *source)
{
    lx->src = source;
    lx->pos = 0;
    lx->line = 1;
    lx->col = 1;
    lx->expect_lib = 0;
}

Token lexer_next(Lexer *lx)
{
    int line, col;
    char c;

    while (peek(lx) == ' ' || peek(lx) == '\t' || peek(lx) == '\r')
        advance(lx);

    line = lx->line;
    col = lx->col;
    c = peek(lx);

    if (c == '\0')
        return make_token(TOKEN_EOF, line, col);
    if (c == '\n') {
        advance(lx);
        lx->expect_lib = 0;
        return make_token(TOKEN_NEWLINE, line, col);
    }
    if (lx->expect_lib) {
        lx->expect_lib = 0;
        if (c == '<')
            return lex_libpath(lx, line, col);
    }
    if (c == '"') return lex_string(lx, line, col);
    if (c == '\'') return lex_ref(lx, line, col);
    if (c == '#') return lex_directive(lx, line, col);
    if (isalpha((unsigned char)c) || c == '_') return lex_word(lx, line, col);
    if (isdigit((unsigned char)c)) return lex_number(lx, line, col);

    advance(lx);
    switch (c) {
        case '=':
            if (peek(lx) == '=') {
                advance(lx);
                return make_token(TOKEN_EQUAL_EQUAL, line, col);
            }
            return make_token(TOKEN_EQUALS, line, col);
        case '!':
            if (peek(lx) == '=') {
                advance(lx);
                return make_token(TOKEN_BANG_EQUAL, line, col);
            }
            return make_error("Expected '=' after '!'", line, col);
        case '>':
            if (peek(lx) == '=') {
                advance(lx);
                return make_token(TOKEN_GREATER_EQUAL, line, col);
            }
            return make_token(TOKEN_GREATER, line, col);
        case '<':
            if (peek(lx) == '=') {
                advance(lx);
                return make_token(TOKEN_LESS_EQUAL, line, col);
            }
            return make_token(TOKEN_LESS, line, col);
        case '+': return make_token(TOKEN_PLUS, line, col);
        case '-': return make_token(TOKEN_MINUS, line, col);
        case '*': return make_token(TOKEN_STAR, line, col);
        case '/': return make_token(TOKEN_SLASH, line, col);
        case '%': return make_token(TOKEN_PERCENT, line, col);
        case '(': return make_token(TOKEN_LPAREN, line, col);
        case ')': return make_token(TOKEN_RPAREN, line, col);
        case ',': return make_token(TOKEN_COMMA, line, col);
        case ':': return make_token(TOKEN_COLON, line, col);
        case ';': return make_token(TOKEN_SEMICOLON, line, col);
        default: {
            char message[64];
            snprintf(message, sizeof message, "Unexpected character '%c'", c);
            return make_error(message, line, col);
        }
    }
}

const char *token_type_name(TokenType type)
{
    switch (type) {
        case TOKEN_SAY: return "SAY";
        case TOKEN_ASK: return "ASK";
        case TOKEN_END: return "END";
        case TOKEN_AND: return "AND";
        case TOKEN_INPUT: return "INPUT";
        case TOKEN_CALCULATE: return "CALCULATE";
        case TOKEN_INCLUDE: return "INCLUDE";
        case TOKEN_TRUE: return "TRUE";
        case TOKEN_FALSE: return "FALSE";
        case TOKEN_IF: return "IF";
        case TOKEN_ELSE: return "ELSE";
        case TOKEN_STRING: return "STRING";
        case TOKEN_REF: return "REF";
        case TOKEN_INT: return "INT";
        case TOKEN_FLOAT: return "FLOAT";
        case TOKEN_LIBPATH: return "LIBPATH";
        case TOKEN_IDENTIFIER: return "IDENTIFIER";
        case TOKEN_EQUALS: return "EQUALS";
        case TOKEN_EQUAL_EQUAL: return "EQUAL_EQUAL";
        case TOKEN_BANG_EQUAL: return "BANG_EQUAL";
        case TOKEN_GREATER: return "GREATER";
        case TOKEN_LESS: return "LESS";
        case TOKEN_GREATER_EQUAL: return "GREATER_EQUAL";
        case TOKEN_LESS_EQUAL: return "LESS_EQUAL";
        case TOKEN_PLUS: return "PLUS";
        case TOKEN_MINUS: return "MINUS";
        case TOKEN_STAR: return "STAR";
        case TOKEN_SLASH: return "SLASH";
        case TOKEN_PERCENT: return "PERCENT";
        case TOKEN_LPAREN: return "LPAREN";
        case TOKEN_RPAREN: return "RPAREN";
        case TOKEN_COMMA: return "COMMA";
        case TOKEN_COLON: return "COLON";
        case TOKEN_SEMICOLON: return "SEMICOLON";
        case TOKEN_NEWLINE: return "NEWLINE";
        case TOKEN_ERROR: return "ERROR";
        case TOKEN_EOF: return "EOF";
    }
    return "?";
}

int tokenize(const char *source)
{
    Lexer lexer;
    Token token;
    int errors = 0;
    lexer_init(&lexer, source);
    do {
        token = lexer_next(&lexer);
        if (token.type == TOKEN_ERROR)
            errors++;
        printf("%-10s %-14s (line %d, col %d)\n",
               token_type_name(token.type), token.value,
               token.line, token.col);
    } while (token.type != TOKEN_EOF);
    return errors;
}
