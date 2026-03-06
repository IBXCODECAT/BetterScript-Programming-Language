#include "parser.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

// ---------------------------------------------------------------------------
// Parser state
// ---------------------------------------------------------------------------

typedef struct {
    Lexer *lexer;
    Token  cur;
} Parser;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static Node *node_new(NodeType type, int line) {
    Node *n = calloc(1, sizeof(Node));
    n->type = type;
    n->line = line;
    return n;
}

static void block_push(Node *block, Node *stmt) {
    if (block->block.count == block->block.cap) {
        block->block.cap = block->block.cap ? block->block.cap * 2 : 8;
        block->block.stmts = realloc(block->block.stmts,
                                     block->block.cap * sizeof(Node *));
    }
    block->block.stmts[block->block.count++] = stmt;
}

static Token advance(Parser *p) {
    Token prev = p->cur;
    p->cur = lexer_next(p->lexer);
    return prev;
}

static int check(Parser *p, TokenType t) { return p->cur.type == t; }

static Token expect(Parser *p, TokenType t) {
    if (!check(p, t)) {
        fprintf(stderr, "[line %d] Parse error: expected '%s', got '%s'\n",
                p->cur.line, token_type_name(t), p->cur.text);
        exit(1);
    }
    return advance(p);
}

// Consume all pending newlines
static void skip_newlines(Parser *p) {
    while (check(p, TOK_NEWLINE)) advance(p);
}

// Expect a statement-ending newline (or EOF / closing brace)
static void expect_eol(Parser *p) {
    if (check(p, TOK_NEWLINE) || check(p, TOK_EOF) || check(p, TOK_RBRACE)) {
        skip_newlines(p);
        return;
    }
    fprintf(stderr, "[line %d] Parse error: expected end of line, got '%s'\n",
            p->cur.line, p->cur.text);
    exit(1);
}

static int is_type_start(Parser *p) {
    switch (p->cur.type) {
        case TOK_KW_BYTE:
        case TOK_KW_SHORT:
        case TOK_KW_INT:
        case TOK_KW_LONG:
        case TOK_KW_DECIMAL:
        case TOK_KW_EXACT:
        case TOK_KW_ABS:
            return 1;
        default:
            return 0;
    }
}

// ---------------------------------------------------------------------------
// Type spec parser
//
//   type_spec → ["abs"] base_type ["[]"]
//   base_type → "byte" | "short" | "int" | "long" | "decimal" | "exact" "decimal"
// ---------------------------------------------------------------------------

static TypeSpec parse_type(Parser *p) {
    TypeSpec ts = {TYPE_INFERRED, 0, 0};

    if (check(p, TOK_KW_ABS)) { advance(p); ts.is_unsigned = 1; }

    switch (p->cur.type) {
        case TOK_KW_BYTE:    ts.base = TYPE_BYTE;    advance(p); break;
        case TOK_KW_SHORT:   ts.base = TYPE_SHORT;   advance(p); break;
        case TOK_KW_INT:     ts.base = TYPE_INT;     advance(p); break;
        case TOK_KW_LONG:    ts.base = TYPE_LONG;    advance(p); break;
        case TOK_KW_DECIMAL: ts.base = TYPE_DECIMAL; advance(p); break;
        case TOK_KW_EXACT:
            advance(p); // "exact"
            expect(p, TOK_KW_DECIMAL);
            ts.base = TYPE_EXACT_DECIMAL;
            break;
        default:
            fprintf(stderr, "[line %d] Parse error: expected type keyword, got '%s'\n",
                    p->cur.line, p->cur.text);
            exit(1);
    }

    // Array suffix []
    if (check(p, TOK_LBRACKET) && lexer_peek(p->lexer).type == TOK_RBRACKET) {
        advance(p); advance(p); // consume [ ]
        ts.is_array = 1;
        if (ts.base == TYPE_BYTE) ts.base = TYPE_BYTE_ARRAY;
        else                      ts.base = TYPE_ARRAY;
    }

    return ts;
}

// ---------------------------------------------------------------------------
// Expression parser
//
//   expr        → comparison
//   comparison  → shift (("==" | ">=" | "<=" | "><") shift)*
//   shift       → additive ((">>" | "<<") additive)*
//   additive    → multiplicative (("+" | "-") multiplicative)*
//   multiplicative → postfix (("*" | "/" | "/?" | "%" | "^") postfix)*
//   postfix     → primary ("++" | "--" | "**" | "***" | "??")*
//   primary     → INT | DECIMAL | STRING | IDENT | "(" expr ")" | func_call
//                 | "-" primary
// ---------------------------------------------------------------------------

static Node *parse_expr(Parser *p);

static Node *parse_primary(Parser *p) {
    int line = p->cur.line;

    // Array literal: [expr, expr, ...]
    if (check(p, TOK_LBRACKET)) {
        advance(p);
        skip_newlines(p);
        Node *n = node_new(NODE_ARRAY_LIT, line);
        n->array_lit.items = NULL;
        n->array_lit.count = 0;
        n->array_lit.cap   = 0;

        while (!check(p, TOK_RBRACKET) && !check(p, TOK_EOF)) {
            skip_newlines(p);
            if (n->array_lit.count == n->array_lit.cap) {
                n->array_lit.cap = n->array_lit.cap ? n->array_lit.cap * 2 : 4;
                n->array_lit.items = realloc(n->array_lit.items,
                                             n->array_lit.cap * sizeof(Node *));
            }
            n->array_lit.items[n->array_lit.count++] = parse_expr(p);
            skip_newlines(p);
            if (check(p, TOK_COMMA)) advance(p);
        }
        expect(p, TOK_RBRACKET);
        return n;
    }

    // Unary minus
    if (check(p, TOK_MINUS)) {
        advance(p);
        Node *n = node_new(NODE_NEG, line);
        n->unary.operand = parse_primary(p);
        return n;
    }

    // Integer literal
    if (check(p, TOK_INT_LIT)) {
        Token t = advance(p);
        Node *n = node_new(NODE_INT_LIT, line);
        n->int_val = atoll(t.text);
        return n;
    }

    // Decimal literal
    if (check(p, TOK_DEC_LIT)) {
        Token t = advance(p);
        Node *n = node_new(NODE_DEC_LIT, line);
        n->dec_val = atof(t.text);
        return n;
    }

    // String literal
    if (check(p, TOK_STRING)) {
        Token t = advance(p);
        Node *n = node_new(NODE_STRING_LIT, line);
        snprintf(n->str_val, sizeof(n->str_val), "%s", t.text);
        return n;
    }

    // Identifier or function call
    if (check(p, TOK_IDENT)) {
        Token name = advance(p);
        // Function call: name(args)
        if (check(p, TOK_LPAREN)) {
            advance(p);
            Node *n = node_new(NODE_FUNC_CALL, line);
            snprintf(n->func_call.name, sizeof(n->func_call.name), "%s", name.text);
            n->func_call.args = NULL;
            n->func_call.arg_count = 0;

            if (!check(p, TOK_RPAREN)) {
                int cap = 4;
                n->func_call.args = malloc(cap * sizeof(Node *));
                do {
                    skip_newlines(p); // newlines inside () are fine
                    if (n->func_call.arg_count == cap) {
                        cap *= 2;
                        n->func_call.args = realloc(n->func_call.args, cap * sizeof(Node *));
                    }
                    n->func_call.args[n->func_call.arg_count++] = parse_expr(p);
                    skip_newlines(p);
                } while (check(p, TOK_COMMA) && advance(p).type != TOK_EOF);
            }
            expect(p, TOK_RPAREN);
            return n;
        }
        // Plain identifier
        Node *n = node_new(NODE_IDENT, line);
        snprintf(n->ident, sizeof(n->ident), "%s", name.text);
        return n;
    }

    // LF.out(expr) / LF.in(expr)
    if (check(p, TOK_KW_LF)) {
        advance(p);
        expect(p, TOK_DOT);
        Token method = p->cur;
        if (!check(p, TOK_IDENT)) {
            fprintf(stderr, "[line %d] Parse error: expected 'out' or 'in' after 'LF.'\n", line);
            exit(1);
        }
        advance(p);
        expect(p, TOK_LPAREN);
        skip_newlines(p);
        Node *arg = parse_expr(p);
        skip_newlines(p);
        expect(p, TOK_RPAREN);

        if (!strcmp(method.text, "out")) {
            Node *n = node_new(NODE_LF_OUT, line);
            n->lf.expr = arg;
            return n;
        } else if (!strcmp(method.text, "in")) {
            Node *n = node_new(NODE_LF_IN, line);
            n->lf.expr = arg;
            return n;
        } else if (!strcmp(method.text, "sleep")) {
            Node *n = node_new(NODE_LF_SLEEP, line);
            n->lf.expr = arg;
            return n;
        } else {
            fprintf(stderr, "[line %d] Parse error: unknown LF method '%s'\n", line, method.text);
            exit(1);
        }
    }

    // Parenthesised expression
    if (check(p, TOK_LPAREN)) {
        advance(p);
        Node *n = parse_expr(p);
        expect(p, TOK_RPAREN);
        return n;
    }

    fprintf(stderr, "[line %d] Parse error: unexpected token '%s'\n", line, p->cur.text);
    exit(1);
}

// Postfix operators: ++, --, **, ***, ??, and array indexing [expr]
static Node *parse_postfix(Parser *p) {
    Node *n = parse_primary(p);
    while (1) {
        int line = p->cur.line;

        // Array index: expr[idx]
        if (check(p, TOK_LBRACKET)) {
            advance(p);
            Node *idx = parse_expr(p);
            expect(p, TOK_RBRACKET);
            Node *node = node_new(NODE_INDEX, line);
            node->index_node.array = n;
            node->index_node.index = idx;
            n = node;
            continue;
        }

        char *op = NULL;
        if      (check(p, TOK_INC))      op = "++";
        else if (check(p, TOK_DEC_OP))   op = "--";
        else if (check(p, TOK_CUBE))     op = "***"; // check *** before **
        else if (check(p, TOK_SQ))       op = "**";
        else if (check(p, TOK_NOT_NULL)) op = "??";
        else break;

        advance(p);
        Node *post = node_new(NODE_POSTFIX, line);
        snprintf(post->postfix.op, sizeof(post->postfix.op), "%s", op);
        post->postfix.operand = n;
        n = post;
    }
    return n;
}

static Node *parse_multiplicative(Parser *p) {
    Node *left = parse_postfix(p);
    while (check(p, TOK_STAR) || check(p, TOK_SLASH) || check(p, TOK_MODREM) ||
           check(p, TOK_PERCENT) || check(p, TOK_CARET)) {
        int  line = p->cur.line;
        char op[4]; snprintf(op, sizeof(op), "%s", p->cur.text);
        advance(p);
        Node *n = node_new(NODE_BINOP, line);
        snprintf(n->binop.op, sizeof(n->binop.op), "%s", op);
        n->binop.left  = left;
        n->binop.right = parse_postfix(p);
        left = n;
    }
    return left;
}

static Node *parse_additive(Parser *p) {
    Node *left = parse_multiplicative(p);
    while (check(p, TOK_PLUS) || check(p, TOK_MINUS)) {
        int  line = p->cur.line;
        char op[4]; snprintf(op, sizeof(op), "%s", p->cur.text);
        advance(p);
        Node *n = node_new(NODE_BINOP, line);
        snprintf(n->binop.op, sizeof(n->binop.op), "%s", op);
        n->binop.left  = left;
        n->binop.right = parse_multiplicative(p);
        left = n;
    }
    return left;
}

static Node *parse_shift(Parser *p) {
    Node *left = parse_additive(p);
    while (check(p, TOK_RSHIFT) || check(p, TOK_LSHIFT)) {
        int  line = p->cur.line;
        char op[4]; snprintf(op, sizeof(op), "%s", p->cur.text);
        advance(p);
        Node *n = node_new(NODE_BINOP, line);
        snprintf(n->binop.op, sizeof(n->binop.op), "%s", op);
        n->binop.left  = left;
        n->binop.right = parse_additive(p);
        left = n;
    }
    return left;
}

static Node *parse_expr(Parser *p) {
    Node *left = parse_shift(p);
    while (check(p, TOK_EQ) || check(p, TOK_GTE) || check(p, TOK_LTE) || check(p, TOK_SEQ)) {
        int  line = p->cur.line;
        char op[4]; snprintf(op, sizeof(op), "%s", p->cur.text);
        advance(p);
        Node *n = node_new(NODE_BINOP, line);
        snprintf(n->binop.op, sizeof(n->binop.op), "%s", op);
        n->binop.left  = left;
        n->binop.right = parse_shift(p);
        left = n;
    }
    return left;
}

// ---------------------------------------------------------------------------
// Statement / block parser
// ---------------------------------------------------------------------------

static Node *parse_block(Parser *p);
static Node *parse_statement(Parser *p);

static Node *parse_block(Parser *p) {
    skip_newlines(p); // allow newline between header and {
    int line = p->cur.line;
    expect(p, TOK_LBRACE);
    skip_newlines(p);
    Node *block = node_new(NODE_BLOCK, line);
    while (!check(p, TOK_RBRACE) && !check(p, TOK_EOF)) {
        skip_newlines(p);
        if (check(p, TOK_RBRACE)) break;
        block_push(block, parse_statement(p));
    }
    expect(p, TOK_RBRACE);
    return block;
}

static Node *parse_statement(Parser *p) {
    int line = p->cur.line;

    // if / else
    if (check(p, TOK_KW_IF)) {
        advance(p);
        Node *n = node_new(NODE_IF, line);
        n->if_stmt.cond    = parse_expr(p);
        n->if_stmt.then_b  = parse_block(p);
        n->if_stmt.else_b  = NULL;
        skip_newlines(p);
        if (check(p, TOK_KW_ELSE)) { advance(p); n->if_stmt.else_b = parse_block(p); }
        return n;
    }

    // when expr { }  — runs while condition is true
    if (check(p, TOK_KW_WHEN)) {
        advance(p);
        Node *n = node_new(NODE_WHEN, line);
        n->loop.cond_or_count = parse_expr(p);
        n->loop.body          = parse_block(p);
        return n;
    }

    // repeat expr { }
    if (check(p, TOK_KW_REPEAT)) {
        advance(p);
        Node *n = node_new(NODE_REPEAT, line);
        n->loop.cond_or_count = parse_expr(p);
        n->loop.body          = parse_block(p);
        return n;
    }

    // Variable declaration: [abs] type[always] name [= expr] ;
    if (is_type_start(p)) {
        TypeSpec ts = parse_type(p);

        // Peek: could be "name always = ..." or "name = ..." or just "name ;"
        char name[64];
        Token name_tok = expect(p, TOK_IDENT);
        snprintf(name, sizeof(name), "%s", name_tok.text);

        int is_const = 0;
        if (check(p, TOK_KW_ALWAYS)) { advance(p); is_const = 1; }

        Node *val = NULL;
        if (check(p, TOK_ASSIGN)) {
            advance(p);
            val = parse_expr(p);
        }
        expect_eol(p);

        Node *n = node_new(NODE_VAR_DECL, line);
        n->var_decl.type     = ts;
        n->var_decl.is_const = is_const;
        n->var_decl.value    = val;
        snprintf(n->var_decl.name, sizeof(n->var_decl.name), "%s", name);
        return n;
    }

    // LF.out / LF.in as statements
    if (check(p, TOK_KW_LF)) {
        Node *n = parse_expr(p); // handled in parse_primary
        expect_eol(p);
        return n;
    }

    // Assignment or function call: starts with IDENT
    if (check(p, TOK_IDENT)) {
        Token name_tok = advance(p);

        // Function call statement: name(args)
        if (check(p, TOK_LPAREN)) {
            advance(p);
            Node *n = node_new(NODE_FUNC_CALL, line);
            snprintf(n->func_call.name, sizeof(n->func_call.name), "%s", name_tok.text);
            n->func_call.args = NULL; n->func_call.arg_count = 0;
            if (!check(p, TOK_RPAREN)) {
                int cap = 4;
                n->func_call.args = malloc(cap * sizeof(Node *));
                do {
                    skip_newlines(p);
                    if (n->func_call.arg_count == cap) {
                        cap *= 2;
                        n->func_call.args = realloc(n->func_call.args, cap * sizeof(Node *));
                    }
                    n->func_call.args[n->func_call.arg_count++] = parse_expr(p);
                    skip_newlines(p);
                } while (check(p, TOK_COMMA) && advance(p).type != TOK_EOF);
            }
            expect(p, TOK_RPAREN);
            expect_eol(p);
            return n;
        }

        // Index assignment: name[idx] = expr
        if (check(p, TOK_LBRACKET)) {
            advance(p);
            Node *idx = parse_expr(p);
            expect(p, TOK_RBRACKET);
            expect(p, TOK_ASSIGN);
            Node *n = node_new(NODE_INDEX_ASSIGN, line);
            snprintf(n->index_assign.name, sizeof(n->index_assign.name), "%s", name_tok.text);
            n->index_assign.index = idx;
            n->index_assign.value = parse_expr(p);
            expect_eol(p);
            return n;
        }

        // Assignment: name = expr
        if (check(p, TOK_ASSIGN)) {
            advance(p);
            Node *n = node_new(NODE_ASSIGN, line);
            snprintf(n->assign.name, sizeof(n->assign.name), "%s", name_tok.text);
            n->assign.value = parse_expr(p);
            expect_eol(p);
            return n;
        }

        fprintf(stderr, "[line %d] Parse error: expected '=', '[', or '(' after identifier '%s'\n",
                line, name_tok.text);
        exit(1);
    }

    fprintf(stderr, "[line %d] Parse error: unexpected token '%s'\n", line, p->cur.text);
    exit(1);
}

// ---------------------------------------------------------------------------
// Function declaration parser
//
//   func_decl → "func" IDENT "(" [param ("," param)*] ")" block
//   param     → ["ref"] type_spec IDENT ["=" expr]
// ---------------------------------------------------------------------------

static Node *parse_func_decl(Parser *p) {
    int line = p->cur.line;
    expect(p, TOK_KW_FUNC);
    Token name = expect(p, TOK_IDENT);
    expect(p, TOK_LPAREN);

    Param *params = NULL;
    int param_count = 0, cap = 4;
    params = malloc(cap * sizeof(Param));

    while (!check(p, TOK_RPAREN) && !check(p, TOK_EOF)) {
        if (param_count == cap) {
            cap *= 2;
            params = realloc(params, cap * sizeof(Param));
        }
        Param *pm = &params[param_count++];
        memset(pm, 0, sizeof(Param));
        pm->is_ref = 0;
        if (check(p, TOK_KW_REF)) { advance(p); pm->is_ref = 1; }
        pm->type = parse_type(p);
        Token pname = expect(p, TOK_IDENT);
        snprintf(pm->name, sizeof(pm->name), "%s", pname.text);
        if (check(p, TOK_ASSIGN)) {
            advance(p);
            pm->has_default  = 1;
            pm->default_val  = parse_expr(p);
        }
        if (check(p, TOK_COMMA)) advance(p);
    }
    expect(p, TOK_RPAREN);

    Node *n = node_new(NODE_FUNC_DECL, line);
    snprintf(n->func_decl.name, sizeof(n->func_decl.name), "%s", name.text);
    n->func_decl.params      = params;
    n->func_decl.param_count = param_count;
    n->func_decl.body        = parse_block(p);
    return n;
}

// ---------------------------------------------------------------------------
// Top-level parse
// ---------------------------------------------------------------------------

Node *parse(const char *src) {
    Lexer lexer;
    lexer_init(&lexer, src);
    Parser p = {&lexer, lexer_next(&lexer)};

    Node *prog = node_new(NODE_PROGRAM, 1);
    int   fcap = 8;
    prog->program.system_name[0] = '\0';
    prog->program.gets      = NULL;
    prog->program.get_count = 0;
    prog->program.get_cap   = 0;
    prog->program.funcs        = malloc(fcap * sizeof(Node *));
    prog->program.func_count   = 0;
    prog->program.instructions = NULL;

    while (!check(&p, TOK_EOF)) {
        skip_newlines(&p);
        if (check(&p, TOK_EOF)) break;

        // system declaration
        if (check(&p, TOK_KW_SYSTEM)) {
            advance(&p);
            Token name = expect(&p, TOK_IDENT);
            snprintf(prog->program.system_name, 64, "%s", name.text);
            expect_eol(&p);
            continue;
        }

        // get statement: get { name, name } [from sysName]
        if (check(&p, TOK_KW_GET)) {
            advance(&p);
            Node *g = node_new(NODE_GET, p.cur.line);
            g->get_stmt.names      = NULL;
            g->get_stmt.name_count = 0;
            char from_sys[64]      = "";

            expect(&p, TOK_LBRACKET);
            int cap = 4;
            g->get_stmt.names = malloc(cap * sizeof(*g->get_stmt.names));
            while (!check(&p, TOK_RBRACKET) && !check(&p, TOK_EOF)) {
                skip_newlines(&p);
                if (g->get_stmt.name_count == cap) {
                    cap *= 2;
                    g->get_stmt.names = realloc(g->get_stmt.names, cap * sizeof(*g->get_stmt.names));
                }
                Token nm = expect(&p, TOK_IDENT);
                strncpy(g->get_stmt.names[g->get_stmt.name_count++], nm.text, 63);
                skip_newlines(&p);
                if (check(&p, TOK_COMMA)) advance(&p);
            }
            expect(&p, TOK_RBRACKET);
            if (check(&p, TOK_KW_FROM)) {
                advance(&p);
                Token sys = expect(&p, TOK_IDENT);
                strncpy(from_sys, sys.text, 63);
            }
            strncpy(g->get_stmt.from_system, from_sys, 63);
            expect_eol(&p);

            if (prog->program.get_count == prog->program.get_cap) {
                prog->program.get_cap = prog->program.get_cap ? prog->program.get_cap * 2 : 4;
                prog->program.gets = realloc(prog->program.gets,
                                             prog->program.get_cap * sizeof(Node *));
            }
            prog->program.gets[prog->program.get_count++] = g;
            continue;
        }

        if (check(&p, TOK_KW_FUNC)) {
            if (prog->program.func_count == fcap) {
                fcap *= 2;
                prog->program.funcs = realloc(prog->program.funcs, fcap * sizeof(Node *));
            }
            prog->program.funcs[prog->program.func_count++] = parse_func_decl(&p);
        } else if (check(&p, TOK_KW_INSTRUCTIONS)) {
            if (prog->program.instructions) {
                fprintf(stderr, "[line %d] Error: only one INSTRUCTIONS block allowed\n",
                        p.cur.line);
                exit(1);
            }
            advance(&p);
            prog->program.instructions = parse_block(&p);
        } else {
            fprintf(stderr, "[line %d] Parse error: expected 'func', 'get', 'system', or 'INSTRUCTIONS', got '%s'\n",
                    p.cur.line, p.cur.text);
            exit(1);
        }
    }

    return prog;
}

// ---------------------------------------------------------------------------
// Memory cleanup
// ---------------------------------------------------------------------------

void node_free(Node *n) {
    if (!n) return;
    switch (n->type) {
        case NODE_NEG:
        case NODE_NOT_NULL:
            node_free(n->unary.operand);
            break;
        case NODE_BINOP:
            node_free(n->binop.left);
            node_free(n->binop.right);
            break;
        case NODE_POSTFIX:
            node_free(n->postfix.operand);
            break;
        case NODE_VAR_DECL:
            node_free(n->var_decl.value);
            break;
        case NODE_ASSIGN:
            node_free(n->assign.value);
            break;
        case NODE_ARRAY_LIT:
            for (int i = 0; i < n->array_lit.count; i++) node_free(n->array_lit.items[i]);
            free(n->array_lit.items);
            break;
        case NODE_INDEX:
            node_free(n->index_node.array);
            node_free(n->index_node.index);
            break;
        case NODE_INDEX_ASSIGN:
            node_free(n->index_assign.index);
            node_free(n->index_assign.value);
            break;
        case NODE_BLOCK:
            for (int i = 0; i < n->block.count; i++) node_free(n->block.stmts[i]);
            free(n->block.stmts);
            break;
        case NODE_IF:
            node_free(n->if_stmt.cond);
            node_free(n->if_stmt.then_b);
            node_free(n->if_stmt.else_b);
            break;
        case NODE_WHEN:
        case NODE_REPEAT:
            node_free(n->loop.cond_or_count);
            node_free(n->loop.body);
            break;
        case NODE_LF_OUT:
        case NODE_LF_IN:
        case NODE_LF_SLEEP:
            node_free(n->lf.expr);
            break;
        case NODE_FUNC_DECL:
            for (int i = 0; i < n->func_decl.param_count; i++)
                node_free(n->func_decl.params[i].default_val);
            free(n->func_decl.params);
            node_free(n->func_decl.body);
            break;
        case NODE_FUNC_CALL:
            for (int i = 0; i < n->func_call.arg_count; i++)
                node_free(n->func_call.args[i]);
            free(n->func_call.args);
            break;
        case NODE_GET:
            free(n->get_stmt.names);
            break;
        case NODE_PROGRAM:
            for (int i = 0; i < n->program.get_count; i++) node_free(n->program.gets[i]);
            free(n->program.gets);
            for (int i = 0; i < n->program.func_count; i++)
                node_free(n->program.funcs[i]);
            free(n->program.funcs);
            node_free(n->program.instructions);
            break;
        default:
            break;
    }
    free(n);
}
