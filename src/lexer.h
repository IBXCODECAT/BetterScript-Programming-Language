#pragma once

typedef enum {
    // Literals
    TOK_INT_LIT,    // 42
    TOK_DEC_LIT,    // 3.14
    TOK_STRING,     // "hello"
    TOK_IDENT,      // foo

    // Arithmetic operators
    TOK_PLUS,       // +
    TOK_MINUS,      // -
    TOK_STAR,       // *
    TOK_SLASH,      // /
    TOK_MODREM,     // /?   remainder
    TOK_PERCENT,    // %    percent of
    TOK_INC,        // ++
    TOK_DEC_OP,     // --
    TOK_SQ,         // **   square
    TOK_CUBE,       // ***  cube
    TOK_CARET,      // ^    exponent
    TOK_RSHIFT,     // >>
    TOK_LSHIFT,     // <<

    // Comparison operators
    TOK_EQ,         // ==
    TOK_GTE,        // >=
    TOK_LTE,        // <=
    TOK_NOT_NULL,   // ??   not null
    TOK_SEQ,        // ><   sequential (consecutive integers)

    // Assignment
    TOK_ASSIGN,     // =

    // Delimiters
    TOK_LPAREN,     // (
    TOK_RPAREN,     // )
    TOK_LBRACE,     // {
    TOK_RBRACE,     // }
    TOK_LBRACKET,   // [
    TOK_RBRACKET,   // ]
    TOK_NEWLINE,    // statement terminator (newline)
    TOK_COMMA,      // ,
    TOK_DOT,        // .

    // Type keywords
    TOK_KW_BYTE,
    TOK_KW_SHORT,
    TOK_KW_INT,
    TOK_KW_LONG,
    TOK_KW_DECIMAL,
    TOK_KW_EXACT,   // used with "decimal" → exact decimal
    TOK_KW_ABS,     // abs prefix (unsigned)
    TOK_KW_ALWAYS,  // always suffix (constant)

    // Control flow keywords
    TOK_KW_IF,
    TOK_KW_ELSE,
    TOK_KW_WHEN,
    TOK_KW_REPEAT,
    TOK_KW_FUNC,
    TOK_KW_REF,

    // Special keywords
    TOK_KW_INSTRUCTIONS,
    TOK_KW_LF,
    TOK_KW_SYSTEM,   // system
    TOK_KW_GET,      // get
    TOK_KW_FROM,     // from

    TOK_EOF,
    TOK_UNKNOWN,
} TokenType;

typedef struct {
    TokenType type;
    char      text[256];
    int       line;
} Token;

typedef struct {
    const char *src;
    int         pos;
    int         line;
} Lexer;

void        lexer_init(Lexer *l, const char *src);
Token       lexer_next(Lexer *l);
Token       lexer_peek(Lexer *l);
const char *token_type_name(TokenType t);
