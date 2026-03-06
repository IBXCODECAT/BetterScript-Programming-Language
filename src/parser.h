#pragma once
#include "lexer.h"

// ---------------------------------------------------------------------------
// Type representation
// ---------------------------------------------------------------------------

typedef enum {
    TYPE_BYTE,          // 0–255
    TYPE_SHORT,         // -32768–32767
    TYPE_INT,           // 32-bit signed
    TYPE_LONG,          // 64-bit signed
    TYPE_DECIMAL,       // float
    TYPE_EXACT_DECIMAL, // double
    TYPE_BYTE_ARRAY,    // byte[] / string
    TYPE_ARRAY,         // type[]
    TYPE_INFERRED,      // not explicitly typed (runtime only)
} BSType;

typedef struct {
    BSType base;
    int    is_unsigned; // abs prefix
    int    is_array;    // [] suffix
} TypeSpec;

// ---------------------------------------------------------------------------
// AST node types
// ---------------------------------------------------------------------------

typedef enum {
    NODE_INT_LIT,       // 42
    NODE_DEC_LIT,       // 3.14
    NODE_STRING_LIT,    // "hello"
    NODE_IDENT,         // x
    NODE_BINOP,         // left OP right
    NODE_POSTFIX,       // expr ++ / -- / ** / ***
    NODE_NEG,           // -expr
    NODE_NOT_NULL,      // expr ??
    NODE_VAR_DECL,      // [abs] type[always] name = expr
    NODE_ASSIGN,        // name = expr
    NODE_BLOCK,         // { stmts... }
    NODE_IF,            // if expr block [else block]
    NODE_WHEN,          // when expr block  (loop while true)
    NODE_REPEAT,        // repeat expr block
    NODE_LF_OUT,        // LF.out(expr)
    NODE_LF_IN,         // LF.in(expr)   → returns string
    NODE_LF_SLEEP,      // LF.sleep(ms)  → sleeps for ms milliseconds
    NODE_FUNC_DECL,     // func name(params) block
    NODE_FUNC_CALL,     // name(args)
    NODE_ARRAY_LIT,     // [expr, expr, ...]
    NODE_INDEX,         // expr[expr]
    NODE_INDEX_ASSIGN,  // name[expr] = expr
    NODE_PROGRAM,       // root: func_decls + INSTRUCTIONS block
    NODE_GET,           // get { names } [from system]
} NodeType;

typedef struct Node Node;

// Function parameter descriptor
typedef struct {
    TypeSpec type;
    char     name[64];
    int      is_ref;
    int      has_default;
    Node    *default_val;
} Param;

struct Node {
    NodeType type;
    int      line;

    union {
        // NODE_INT_LIT
        long long int_val;

        // NODE_DEC_LIT
        double dec_val;

        // NODE_STRING_LIT
        char str_val[256];

        // NODE_IDENT
        char ident[64];

        // NODE_BINOP
        struct { char op[4]; Node *left; Node *right; } binop;

        // NODE_POSTFIX
        struct { char op[4]; Node *operand; } postfix;

        // NODE_NEG / NODE_NOT_NULL
        struct { Node *operand; } unary;

        // NODE_VAR_DECL
        struct {
            TypeSpec type;
            char     name[64];
            int      is_const; // "always"
            Node    *value;    // initializer (may be NULL)
        } var_decl;

        // NODE_ASSIGN
        struct { char name[64]; Node *value; } assign;

        // NODE_BLOCK / program body
        struct { Node **stmts; int count; int cap; } block;

        // NODE_IF
        struct { Node *cond; Node *then_b; Node *else_b; } if_stmt;

        // NODE_WHEN / NODE_REPEAT share the same shape
        struct { Node *cond_or_count; Node *body; } loop;

        // NODE_LF_OUT / NODE_LF_IN
        struct { Node *expr; } lf;

        // NODE_FUNC_DECL
        struct {
            char   name[64];
            Param *params;
            int    param_count;
            Node  *body;
        } func_decl;

        // NODE_FUNC_CALL
        struct {
            char  name[64];
            Node **args;
            int   arg_count;
        } func_call;

        // NODE_ARRAY_LIT
        struct { Node **items; int count; int cap; } array_lit;

        // NODE_INDEX
        struct { Node *array; Node *index; } index_node;

        // NODE_INDEX_ASSIGN
        struct { char name[64]; Node *index; Node *value; } index_assign;

        // NODE_GET
        struct {
            char (*names)[64]; // heap array of name strings
            int   name_count;
            char  from_system[64]; // empty string = same-system import
        } get_stmt;

        // NODE_PROGRAM
        struct {
            char   system_name[64]; // from "system" declaration (empty if none)
            Node **gets;            // get statements (top-level)
            int    get_count;
            int    get_cap;
            Node **funcs;
            int    func_count;
            Node  *instructions;    // NULL allowed (library files have no INSTRUCTIONS)
        } program;
    };
};

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

Node *parse(const char *src);
void  node_free(Node *n);
