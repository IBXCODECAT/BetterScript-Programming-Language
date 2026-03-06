#include "lexer.h"
#include <ctype.h>
#include <string.h>
#include <stdio.h>

void lexer_init(Lexer *l, const char *src) {
    l->src  = src;
    l->pos  = 0;
    l->line = 1;
}

static char cur(Lexer *l)   { return l->src[l->pos]; }
static char peek1(Lexer *l) { return l->src[l->pos + 1]; }
static char peek2(Lexer *l) { return l->src[l->pos + 2]; }

// Skip horizontal whitespace, semicolons (ignored), comments, and doc/TODO markers.
// Does NOT consume newlines — those are emitted as TOK_NEWLINE statement terminators.
static void skip(Lexer *l) {
    while (cur(l)) {
        // Semicolons are always ignored (per language spec)
        if (cur(l) == ';')  { l->pos++; continue; }
        // \r for Windows line endings — discard silently
        if (cur(l) == '\r') { l->pos++; continue; }
        // Skip spaces and tabs but NOT newlines
        if (cur(l) == ' ' || cur(l) == '\t') { l->pos++; continue; }

        // /// multiline comment — must check before //
        if (cur(l) == '/' && peek1(l) == '/' && peek2(l) == '/') {
            l->pos += 3;
            while (cur(l)) {
                if (cur(l) == '/' && peek1(l) == '/' && peek2(l) == '/') { l->pos += 3; break; }
                if (cur(l) == '\n') l->line++;
                l->pos++;
            }
            continue;
        }
        // // single-line comment — skip to end of line, leave newline for lexer_next
        if (cur(l) == '/' && peek1(l) == '/') {
            while (cur(l) && cur(l) != '\n') l->pos++;
            continue;
        }
        // ??? multiline doc — must check before single ?
        if (cur(l) == '?' && peek1(l) == '?' && peek2(l) == '?') {
            l->pos += 3;
            while (cur(l)) {
                if (cur(l) == '?' && peek1(l) == '?' && peek2(l) == '?') { l->pos += 3; break; }
                if (cur(l) == '\n') l->line++;
                l->pos++;
            }
            continue;
        }
        // ? single-line doc (but NOT ?? operator) — skip to end of line
        if (cur(l) == '?' && peek1(l) != '?') {
            while (cur(l) && cur(l) != '\n') l->pos++;
            continue;
        }
        // | TODO line — skip to end of line
        if (cur(l) == '|') {
            while (cur(l) && cur(l) != '\n') l->pos++;
            continue;
        }
        break;
    }
}

static Token make_tok(TokenType type, const char *text, int line) {
    Token t;
    t.type = type;
    t.line = line;
    snprintf(t.text, sizeof(t.text), "%s", text);
    return t;
}

Token lexer_next(Lexer *l) {
    skip(l);
    int line = l->line;
    if (!cur(l)) return make_tok(TOK_EOF, "", line);

    // Newline → statement terminator; collapse consecutive newlines into one
    if (cur(l) == '\n') {
        while (cur(l) == '\n') { l->line++; l->pos++; }
        return make_tok(TOK_NEWLINE, "\\n", line);
    }

    // String literal
    if (cur(l) == '"') {
        l->pos++;
        char buf[256]; int i = 0;
        while (cur(l) && cur(l) != '"' && i < 254) {
            if (cur(l) == '\\') {
                l->pos++;
                switch (cur(l)) {
                    case 'n': buf[i++] = '\n'; break;
                    case 't': buf[i++] = '\t'; break;
                    case '"': buf[i++] = '"';  break;
                    default:  buf[i++] = cur(l); break;
                }
            } else { buf[i++] = cur(l); }
            l->pos++;
        }
        buf[i] = '\0';
        if (cur(l) == '"') l->pos++;
        return make_tok(TOK_STRING, buf, line);
    }

    // Number (integer or decimal)
    if (isdigit(cur(l))) {
        char buf[64]; int i = 0; int is_dec = 0;
        while ((isdigit(cur(l)) || cur(l) == '.') && i < 62) {
            if (cur(l) == '.') is_dec = 1;
            buf[i++] = cur(l); l->pos++;
        }
        buf[i] = '\0';
        return make_tok(is_dec ? TOK_DEC_LIT : TOK_INT_LIT, buf, line);
    }

    // Identifier / keyword
    if (isalpha(cur(l)) || cur(l) == '_') {
        char buf[64]; int i = 0;
        while ((isalnum(cur(l)) || cur(l) == '_') && i < 62)
            buf[i++] = cur(l), l->pos++;
        buf[i] = '\0';

        if (!strcmp(buf, "INSTRUCTIONS")) return make_tok(TOK_KW_INSTRUCTIONS, buf, line);
        if (!strcmp(buf, "if"))           return make_tok(TOK_KW_IF,    buf, line);
        if (!strcmp(buf, "else"))         return make_tok(TOK_KW_ELSE,  buf, line);
        if (!strcmp(buf, "when"))         return make_tok(TOK_KW_WHEN,  buf, line);
        if (!strcmp(buf, "repeat"))       return make_tok(TOK_KW_REPEAT,buf, line);
        if (!strcmp(buf, "func"))         return make_tok(TOK_KW_FUNC,  buf, line);
        if (!strcmp(buf, "ref"))          return make_tok(TOK_KW_REF,   buf, line);
        if (!strcmp(buf, "byte"))         return make_tok(TOK_KW_BYTE,  buf, line);
        if (!strcmp(buf, "short"))        return make_tok(TOK_KW_SHORT, buf, line);
        if (!strcmp(buf, "int"))          return make_tok(TOK_KW_INT,   buf, line);
        if (!strcmp(buf, "long"))         return make_tok(TOK_KW_LONG,  buf, line);
        if (!strcmp(buf, "decimal"))      return make_tok(TOK_KW_DECIMAL,buf,line);
        if (!strcmp(buf, "exact"))        return make_tok(TOK_KW_EXACT, buf, line);
        if (!strcmp(buf, "abs"))          return make_tok(TOK_KW_ABS,   buf, line);
        if (!strcmp(buf, "always"))       return make_tok(TOK_KW_ALWAYS,buf, line);
        if (!strcmp(buf, "LF"))           return make_tok(TOK_KW_LF,    buf, line);
        if (!strcmp(buf, "system"))       return make_tok(TOK_KW_SYSTEM, buf, line);
        if (!strcmp(buf, "get"))          return make_tok(TOK_KW_GET,    buf, line);
        if (!strcmp(buf, "from"))         return make_tok(TOK_KW_FROM,   buf, line);
        return make_tok(TOK_IDENT, buf, line);
    }

    // Multi-char operators — order matters (longer matches first)
    char c = cur(l);

    // *** ** *
    if (c == '*') {
        if (peek1(l) == '*' && peek2(l) == '*') { l->pos += 3; return make_tok(TOK_CUBE,  "***", line); }
        if (peek1(l) == '*')                     { l->pos += 2; return make_tok(TOK_SQ,   "**",  line); }
        l->pos++; return make_tok(TOK_STAR, "*", line);
    }
    // /? /
    if (c == '/') {
        if (peek1(l) == '?') { l->pos += 2; return make_tok(TOK_MODREM, "/?", line); }
        l->pos++; return make_tok(TOK_SLASH, "/", line);
    }
    // ++ +
    if (c == '+') {
        if (peek1(l) == '+') { l->pos += 2; return make_tok(TOK_INC, "++", line); }
        l->pos++; return make_tok(TOK_PLUS, "+", line);
    }
    // -- -
    if (c == '-') {
        if (peek1(l) == '-') { l->pos += 2; return make_tok(TOK_DEC_OP, "--", line); }
        l->pos++; return make_tok(TOK_MINUS, "-", line);
    }
    // == =
    if (c == '=') {
        if (peek1(l) == '=') { l->pos += 2; return make_tok(TOK_EQ, "==", line); }
        l->pos++; return make_tok(TOK_ASSIGN, "=", line);
    }
    // >= >< >> >
    if (c == '>') {
        if (peek1(l) == '=') { l->pos += 2; return make_tok(TOK_GTE,    ">=", line); }
        if (peek1(l) == '>') { l->pos += 2; return make_tok(TOK_RSHIFT, ">>", line); }
        if (peek1(l) == '<') { l->pos += 2; return make_tok(TOK_SEQ,    "><", line); }
        l->pos++; return make_tok(TOK_UNKNOWN, ">", line);
    }
    // <= << <
    if (c == '<') {
        if (peek1(l) == '=') { l->pos += 2; return make_tok(TOK_LTE,    "<=", line); }
        if (peek1(l) == '<') { l->pos += 2; return make_tok(TOK_LSHIFT, "<<", line); }
        l->pos++; return make_tok(TOK_UNKNOWN, "<", line);
    }
    // ?? (not-null operator — ??? was already consumed by skip)
    if (c == '?') {
        if (peek1(l) == '?') { l->pos += 2; return make_tok(TOK_NOT_NULL, "??", line); }
        l->pos++; return make_tok(TOK_UNKNOWN, "?", line);
    }

    // Single-char tokens
    l->pos++;
    switch (c) {
        case '(': return make_tok(TOK_LPAREN,    "(", line);
        case ')': return make_tok(TOK_RPAREN,    ")", line);
        case '{': return make_tok(TOK_LBRACE,    "{", line);
        case '}': return make_tok(TOK_RBRACE,    "}", line);
        case '[': return make_tok(TOK_LBRACKET,  "[", line);
        case ']': return make_tok(TOK_RBRACKET,  "]", line);
        case ',': return make_tok(TOK_COMMA,     ",", line);
        case '.': return make_tok(TOK_DOT,       ".", line);
        case '^': return make_tok(TOK_CARET,     "^", line);
        case '%': return make_tok(TOK_PERCENT,   "%", line);
        default: {
            char buf[2] = {c, '\0'};
            return make_tok(TOK_UNKNOWN, buf, line);
        }
    }
}

Token lexer_peek(Lexer *l) {
    int saved_pos = l->pos, saved_line = l->line;
    Token t = lexer_next(l);
    l->pos = saved_pos; l->line = saved_line;
    return t;
}

const char *token_type_name(TokenType t) {
    switch (t) {
        case TOK_INT_LIT:          return "INT_LIT";
        case TOK_DEC_LIT:          return "DEC_LIT";
        case TOK_STRING:           return "STRING";
        case TOK_IDENT:            return "IDENT";
        case TOK_PLUS:             return "+";
        case TOK_MINUS:            return "-";
        case TOK_STAR:             return "*";
        case TOK_SLASH:            return "/";
        case TOK_MODREM:           return "/?";
        case TOK_PERCENT:          return "%";
        case TOK_INC:              return "++";
        case TOK_DEC_OP:           return "--";
        case TOK_SQ:               return "**";
        case TOK_CUBE:             return "***";
        case TOK_CARET:            return "^";
        case TOK_RSHIFT:           return ">>";
        case TOK_LSHIFT:           return "<<";
        case TOK_EQ:               return "==";
        case TOK_GTE:              return ">=";
        case TOK_LTE:              return "<=";
        case TOK_NOT_NULL:         return "??";
        case TOK_SEQ:              return "><";
        case TOK_ASSIGN:           return "=";
        case TOK_LPAREN:           return "(";
        case TOK_RPAREN:           return ")";
        case TOK_LBRACE:           return "{";
        case TOK_RBRACE:           return "}";
        case TOK_LBRACKET:         return "[";
        case TOK_RBRACKET:         return "]";
        case TOK_NEWLINE:          return "NEWLINE";
        case TOK_COMMA:            return ",";
        case TOK_DOT:              return ".";
        case TOK_KW_BYTE:          return "byte";
        case TOK_KW_SHORT:         return "short";
        case TOK_KW_INT:           return "int";
        case TOK_KW_LONG:          return "long";
        case TOK_KW_DECIMAL:       return "decimal";
        case TOK_KW_EXACT:         return "exact";
        case TOK_KW_ABS:           return "abs";
        case TOK_KW_ALWAYS:        return "always";
        case TOK_KW_IF:            return "if";
        case TOK_KW_ELSE:          return "else";
        case TOK_KW_WHEN:          return "when";
        case TOK_KW_REPEAT:        return "repeat";
        case TOK_KW_FUNC:          return "func";
        case TOK_KW_REF:           return "ref";
        case TOK_KW_INSTRUCTIONS:  return "INSTRUCTIONS";
        case TOK_KW_LF:            return "LF";
        case TOK_KW_SYSTEM:        return "system";
        case TOK_KW_GET:           return "get";
        case TOK_KW_FROM:          return "from";
        case TOK_EOF:              return "EOF";
        default:                   return "UNKNOWN";
    }
}
