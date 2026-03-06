#pragma once
#include "parser.h"

// ---------------------------------------------------------------------------
// Runtime value
// ---------------------------------------------------------------------------

typedef enum {
    VAL_INT,    // long long  (byte, short, int, long)
    VAL_DOUBLE, // double     (decimal, exact decimal)
    VAL_STRING, // char*      (byte array / string literal)
    VAL_ARRAY,  // type[]     (heap array of Values)
    VAL_NULL,
} ValKind;

// Forward declaration needed so the struct can hold a pointer to itself
typedef struct Value Value;
struct Value {
    ValKind kind;
    int     is_const; // "always" modifier
    union {
        long long i;
        double    d;
        char     *s;  // heap-allocated
        struct { Value *items; int len; } arr; // heap-allocated items
    };
};

// ---------------------------------------------------------------------------
// Scope (linked list for nested scopes)
// ---------------------------------------------------------------------------

#define SCOPE_MAX 256

typedef struct Scope Scope;
struct Scope {
    char   names[SCOPE_MAX][64];
    Value  vals[SCOPE_MAX];
    int    count;
    Scope *parent;
};

// ---------------------------------------------------------------------------
// Function table entry
// ---------------------------------------------------------------------------

typedef struct {
    char  name[64];
    Node *decl; // NODE_FUNC_DECL
} FuncEntry;

// ---------------------------------------------------------------------------
// Interpreter context
// ---------------------------------------------------------------------------

#define FUNC_MAX     256
#define IMPORTED_MAX  64

typedef struct {
    FuncEntry funcs[FUNC_MAX];
    int       func_count;
    Node     *imported_asts[IMPORTED_MAX]; // keep alive; freed at end of interp_run
    int       imported_count;
} Interp;

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

// dir:       directory of the entry file (for scanning imports), trailing slash
// self_path: canonicalized path of entry file (to skip when scanning)
void interp_run(Node *program, const char *dir, const char *self_path);
