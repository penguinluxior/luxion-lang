#ifndef LUXION_LEXER_H
#define LUXION_LEXER_H

#define TOKEN_VALUE_MAX 256

typedef enum {
    TOKEN_SAY,
    TOKEN_ASK,
    TOKEN_END,
    TOKEN_AND,
    TOKEN_INPUT,
    TOKEN_CALCULATE,
    TOKEN_INCLUDE,
    TOKEN_TRUE,
    TOKEN_FALSE,
    TOKEN_IF,
    TOKEN_ELSE,

    TOKEN_STRING,
    TOKEN_REF,
    TOKEN_INT,
    TOKEN_FLOAT,
    TOKEN_LIBPATH,
    TOKEN_IDENTIFIER,

    TOKEN_EQUALS,
    TOKEN_EQUAL_EQUAL,
    TOKEN_BANG_EQUAL,
    TOKEN_GREATER,
    TOKEN_LESS,
    TOKEN_GREATER_EQUAL,
    TOKEN_LESS_EQUAL,
    TOKEN_PLUS,
    TOKEN_MINUS,
    TOKEN_STAR,
    TOKEN_SLASH,
    TOKEN_PERCENT,
    TOKEN_LPAREN,
    TOKEN_RPAREN,
    TOKEN_COMMA,
    TOKEN_COLON,
    TOKEN_SEMICOLON,

    TOKEN_NEWLINE,
    TOKEN_ERROR,
    TOKEN_EOF
} TokenType;

typedef struct {
    TokenType type;
    char value[TOKEN_VALUE_MAX];
    int line;
    int col;
} Token;

typedef struct {
    const char *src;
    int pos;
    int line;
    int col;
    int expect_lib;
} Lexer;

void lexer_init(Lexer *lx, const char *source);
Token lexer_next(Lexer *lx);
const char *token_type_name(TokenType type);
int tokenize(const char *source);

#endif
