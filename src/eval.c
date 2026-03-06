#include "eval.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <dirent.h>
#include <limits.h>
#include <sys/stat.h>

// ---------------------------------------------------------------------------
// Value helpers
// ---------------------------------------------------------------------------

static Value val_int(long long i)    { Value v = {VAL_INT,    0, {.i = i}}; return v; }
static Value val_double(double d)    { Value v = {VAL_DOUBLE, 0, {.d = d}}; return v; }
static Value val_null(void)          { Value v = {VAL_NULL,   0, {.i = 0}}; return v; }

static Value val_string(const char *s) {
    Value v;
    v.kind = VAL_STRING;
    v.is_const = 0;
    v.s = malloc(strlen(s) + 1);
    strcpy(v.s, s);
    return v;
}

static void val_free(Value *v) {
    if (v->kind == VAL_STRING && v->s) { free(v->s); v->s = NULL; }
    if (v->kind == VAL_ARRAY && v->arr.items) {
        for (int i = 0; i < v->arr.len; i++) val_free(&v->arr.items[i]);
        free(v->arr.items);
        v->arr.items = NULL;
    }
}

// Deep copy a value (arrays and strings are heap-allocated)
static Value val_copy(Value v) {
    if (v.kind == VAL_STRING) {
        Value c = val_string(v.s);
        c.is_const = v.is_const;
        return c;
    }
    if (v.kind == VAL_ARRAY) {
        Value c;
        c.kind = VAL_ARRAY;
        c.is_const = v.is_const;
        c.arr.len   = v.arr.len;
        c.arr.items = malloc(v.arr.len * sizeof(Value));
        for (int i = 0; i < v.arr.len; i++)
            c.arr.items[i] = val_copy(v.arr.items[i]);
        return c;
    }
    return v; // int/double/null are value types
}

static long long val_as_int(Value v, int line) {
    if (v.kind == VAL_INT)    return v.i;
    if (v.kind == VAL_DOUBLE) return (long long)v.d;
    fprintf(stderr, "[line %d] Runtime error: expected numeric value\n", line);
    exit(1);
}

static double val_as_double(Value v, int line) {
    if (v.kind == VAL_INT)    return (double)v.i;
    if (v.kind == VAL_DOUBLE) return v.d;
    fprintf(stderr, "[line %d] Runtime error: expected numeric value\n", line);
    exit(1);
}

static int val_is_numeric(Value v) { return v.kind == VAL_INT || v.kind == VAL_DOUBLE; }

static int val_truthy(Value v) {
    if (v.kind == VAL_INT)    return v.i != 0;
    if (v.kind == VAL_DOUBLE) return v.d != 0.0;
    if (v.kind == VAL_STRING) return v.s && v.s[0] != '\0';
    if (v.kind == VAL_ARRAY)  return v.arr.len > 0;
    return 0; // null is falsy
}

static void val_print(Value v) {
    switch (v.kind) {
        case VAL_INT:    printf("%lld", v.i); break;
        case VAL_DOUBLE: printf("%g",   v.d); break;
        case VAL_STRING: printf("%s",   v.s); break;
        case VAL_NULL:   printf("null");      break;
        case VAL_ARRAY:
            printf("[");
            for (int i = 0; i < v.arr.len; i++) {
                if (i > 0) printf(", ");
                val_print(v.arr.items[i]);
            }
            printf("]");
            break;
    }
}

// ---------------------------------------------------------------------------
// Scope
// ---------------------------------------------------------------------------

static Scope *scope_new(Scope *parent) {
    Scope *s = calloc(1, sizeof(Scope));
    s->parent = parent;
    return s;
}

static void scope_free(Scope *s) {
    for (int i = 0; i < s->count; i++) val_free(&s->vals[i]);
    free(s);
}

static Value *scope_lookup(Scope *s, const char *name) {
    for (Scope *cur = s; cur; cur = cur->parent)
        for (int i = 0; i < cur->count; i++)
            if (!strcmp(cur->names[i], name)) return &cur->vals[i];
    return NULL;
}

static void scope_set(Scope *s, const char *name, Value v) {
    // Update existing variable in any parent scope
    for (Scope *cur = s; cur; cur = cur->parent)
        for (int i = 0; i < cur->count; i++)
            if (!strcmp(cur->names[i], name)) {
                if (cur->vals[i].is_const) {
                    fprintf(stderr, "Runtime error: cannot reassign constant '%s'\n", name);
                    exit(1);
                }
                val_free(&cur->vals[i]);
                v.is_const = cur->vals[i].is_const;
                cur->vals[i] = v;
                return;
            }
    // New variable in current scope
    if (s->count >= SCOPE_MAX) {
        fprintf(stderr, "Runtime error: too many variables in scope\n");
        exit(1);
    }
    snprintf(s->names[s->count], 64, "%s", name);
    s->vals[s->count] = v;
    s->count++;
}

static void scope_declare(Scope *s, const char *name, Value v, int is_const) {
    if (s->count >= SCOPE_MAX) {
        fprintf(stderr, "Runtime error: too many variables in scope\n");
        exit(1);
    }
    v.is_const = is_const;
    snprintf(s->names[s->count], 64, "%s", name);
    s->vals[s->count] = v;
    s->count++;
}

// ---------------------------------------------------------------------------
// Interpreter forward declarations
// ---------------------------------------------------------------------------

static Value eval_expr(Node *n, Scope *scope, Interp *interp);
static void  eval_block(Node *block, Scope *scope, Interp *interp);

// ---------------------------------------------------------------------------
// Expression evaluator
// ---------------------------------------------------------------------------

static Value eval_expr(Node *n, Scope *scope, Interp *interp) {
    switch (n->type) {

        case NODE_INT_LIT:    return val_int(n->int_val);
        case NODE_DEC_LIT:    return val_double(n->dec_val);
        case NODE_STRING_LIT: return val_string(n->str_val);

        case NODE_IDENT: {
            Value *v = scope_lookup(scope, n->ident);
            if (!v) {
                fprintf(stderr, "[line %d] Runtime error: undefined variable '%s'\n",
                        n->line, n->ident);
                exit(1);
            }
            return val_copy(*v); // deep copy (handles strings, arrays, primitives)
        }

        case NODE_ARRAY_LIT: {
            Value result;
            result.kind = VAL_ARRAY;
            result.is_const = 0;
            result.arr.len   = n->array_lit.count;
            result.arr.items = malloc(n->array_lit.count * sizeof(Value));
            for (int i = 0; i < n->array_lit.count; i++)
                result.arr.items[i] = eval_expr(n->array_lit.items[i], scope, interp);
            return result;
        }

        case NODE_INDEX: {
            Value arr = eval_expr(n->index_node.array, scope, interp);
            Value idx = eval_expr(n->index_node.index, scope, interp);
            if (arr.kind != VAL_ARRAY) {
                fprintf(stderr, "[line %d] Runtime error: cannot index non-array\n", n->line);
                exit(1);
            }
            long long i = val_as_int(idx, n->line);
            if (i < 0) i += arr.arr.len; // negative indexing: -1 = last
            if (i < 0 || i >= arr.arr.len) {
                fprintf(stderr, "[line %d] Runtime error: index %lld out of bounds (len %d)\n",
                        n->line, val_as_int(idx, n->line), arr.arr.len);
                exit(1);
            }
            Value item = val_copy(arr.arr.items[i]);
            val_free(&arr);
            return item;
        }

        case NODE_NEG: {
            Value v = eval_expr(n->unary.operand, scope, interp);
            if (v.kind == VAL_INT)    return val_int(-v.i);
            if (v.kind == VAL_DOUBLE) return val_double(-v.d);
            fprintf(stderr, "[line %d] Runtime error: cannot negate non-numeric\n", n->line);
            exit(1);
        }

        case NODE_NOT_NULL: {
            Value v = eval_expr(n->unary.operand, scope, interp);
            int not_null = (v.kind != VAL_NULL) &&
                           !(v.kind == VAL_STRING && (!v.s || !v.s[0]));
            val_free(&v);
            return val_int(not_null);
        }

        case NODE_POSTFIX: {
            const char *op  = n->postfix.op;
            Node       *operand = n->postfix.operand;
            Value        v  = eval_expr(operand, scope, interp);

            Value result;
            if (!strcmp(op, "++")) {
                result = (v.kind == VAL_DOUBLE) ? val_double(v.d + 1) : val_int(v.i + 1);
            } else if (!strcmp(op, "--")) {
                result = (v.kind == VAL_DOUBLE) ? val_double(v.d - 1) : val_int(v.i - 1);
            } else if (!strcmp(op, "**")) {
                double x = val_as_double(v, n->line);
                result = (v.kind == VAL_DOUBLE) ? val_double(x * x) : val_int((long long)(x * x));
            } else if (!strcmp(op, "***")) {
                double x = val_as_double(v, n->line);
                result = (v.kind == VAL_DOUBLE) ? val_double(x * x * x) : val_int((long long)(x * x * x));
            } else {
                fprintf(stderr, "[line %d] Runtime error: unknown postfix op '%s'\n", n->line, op);
                exit(1);
            }

            // If operand is an identifier, mutate it in place
            if (operand->type == NODE_IDENT) {
                Value *slot = scope_lookup(scope, operand->ident);
                if (slot) {
                    val_free(slot);
                    *slot = result;
                    if (result.kind == VAL_STRING) return val_string(result.s);
                    return result;
                }
            }
            val_free(&v);
            return result;
        }

        case NODE_BINOP: {
            const char *op = n->binop.op;

            Value left  = eval_expr(n->binop.left,  scope, interp);
            Value right = eval_expr(n->binop.right, scope, interp);

            // String concatenation with +
            if (!strcmp(op, "+") && (left.kind == VAL_STRING || right.kind == VAL_STRING)) {
                char buf[512];
                char ls[256] = "", rs[256] = "";
                if (left.kind  == VAL_STRING) snprintf(ls, sizeof(ls), "%s", left.s);
                else if (left.kind  == VAL_INT)    snprintf(ls, sizeof(ls), "%lld", left.i);
                else if (left.kind  == VAL_DOUBLE) snprintf(ls, sizeof(ls), "%g",   left.d);
                if (right.kind == VAL_STRING) snprintf(rs, sizeof(rs), "%s", right.s);
                else if (right.kind == VAL_INT)    snprintf(rs, sizeof(rs), "%lld", right.i);
                else if (right.kind == VAL_DOUBLE) snprintf(rs, sizeof(rs), "%g",   right.d);
                snprintf(buf, sizeof(buf), "%s%s", ls, rs);
                val_free(&left); val_free(&right);
                return val_string(buf);
            }

            // Comparison: == supports strings
            if (!strcmp(op, "==")) {
                int eq = 0;
                if (left.kind == VAL_STRING && right.kind == VAL_STRING)
                    eq = !strcmp(left.s, right.s);
                else if (val_is_numeric(left) && val_is_numeric(right)) {
                    if (left.kind == VAL_DOUBLE || right.kind == VAL_DOUBLE)
                        eq = val_as_double(left, n->line) == val_as_double(right, n->line);
                    else
                        eq = left.i == right.i;
                }
                val_free(&left); val_free(&right);
                return val_int(eq);
            }

            // Numeric-only operators
            if (!val_is_numeric(left) || !val_is_numeric(right)) {
                fprintf(stderr, "[line %d] Runtime error: operator '%s' requires numeric operands\n",
                        n->line, op);
                exit(1);
            }

            int use_double = (left.kind == VAL_DOUBLE || right.kind == VAL_DOUBLE);
            double l = val_as_double(left, n->line);
            double r = val_as_double(right, n->line);

            val_free(&left); val_free(&right);

            if (!strcmp(op, "+"))  return use_double ? val_double(l + r) : val_int((long long)(l + r));
            if (!strcmp(op, "-"))  return use_double ? val_double(l - r) : val_int((long long)(l - r));
            if (!strcmp(op, "*"))  return use_double ? val_double(l * r) : val_int((long long)(l * r));
            if (!strcmp(op, "^"))  return use_double ? val_double(pow(l, r)) : val_int((long long)pow(l, r));
            if (!strcmp(op, ">=")) return val_int(l >= r);
            if (!strcmp(op, "<=")) return val_int(l <= r);
            if (!strcmp(op, "><")) return val_int(llabs((long long)(l - r)) == 1); // sequential
            if (!strcmp(op, "%"))  return val_double(l / 100.0 * r); // percent of

            if (!strcmp(op, "/")) {
                if (r == 0) { fprintf(stderr, "[line %d] Runtime error: division by zero\n", n->line); exit(1); }
                return use_double ? val_double(l / r) : val_int((long long)(l / r));
            }
            if (!strcmp(op, "/?")) { // remainder
                if (r == 0) { fprintf(stderr, "[line %d] Runtime error: division by zero\n", n->line); exit(1); }
                return val_int((long long)l % (long long)r);
            }
            if (!strcmp(op, ">>")) return val_int((long long)l >> (long long)r);
            if (!strcmp(op, "<<")) return val_int((long long)l << (long long)r);

            fprintf(stderr, "[line %d] Runtime error: unknown binary operator '%s'\n", n->line, op);
            exit(1);
        }

        case NODE_LF_IN: {
            // Print prompt, then read a line
            Value prompt = eval_expr(n->lf.expr, scope, interp);
            if (prompt.kind == VAL_STRING) printf("%s", prompt.s);
            val_free(&prompt);
            fflush(stdout);
            char buf[512];
            if (fgets(buf, sizeof(buf), stdin)) {
                // Strip trailing newline
                int len = (int)strlen(buf);
                if (len > 0 && buf[len - 1] == '\n') buf[len - 1] = '\0';
                return val_string(buf);
            }
            return val_null();
        }

        case NODE_LF_SLEEP: {
            Value ms_val = eval_expr(n->lf.expr, scope, interp);
            long long ms = val_as_int(ms_val, n->line);
            val_free(&ms_val);
            struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
            nanosleep(&ts, NULL);
            return val_null();
        }

        case NODE_FUNC_CALL: {
            // Find function
            FuncEntry *fe = NULL;
            for (int i = 0; i < interp->func_count; i++)
                if (!strcmp(interp->funcs[i].name, n->func_call.name)) { fe = &interp->funcs[i]; break; }
            if (!fe) {
                fprintf(stderr, "[line %d] Runtime error: undefined function '%s'\n",
                        n->line, n->func_call.name);
                exit(1);
            }
            Node *decl = fe->decl;

            // Evaluate arguments
            Scope *fn_scope = scope_new(NULL); // functions get fresh scope
            for (int i = 0; i < decl->func_decl.param_count; i++) {
                Value arg_val;
                if (i < n->func_call.arg_count) {
                    arg_val = eval_expr(n->func_call.args[i], scope, interp);
                } else if (decl->func_decl.params[i].has_default) {
                    arg_val = eval_expr(decl->func_decl.params[i].default_val, fn_scope, interp);
                } else {
                    fprintf(stderr, "[line %d] Runtime error: missing argument %d for '%s'\n",
                            n->line, i + 1, n->func_call.name);
                    exit(1);
                }
                scope_declare(fn_scope, decl->func_decl.params[i].name, arg_val, 0);
            }

            eval_block(decl->func_decl.body, fn_scope, interp);
            scope_free(fn_scope);
            return val_null(); // functions don't return values yet
        }

        default:
            fprintf(stderr, "[line %d] Runtime error: cannot evaluate node type %d as expression\n",
                    n->line, n->type);
            exit(1);
    }
}

// ---------------------------------------------------------------------------
// Statement evaluator
// ---------------------------------------------------------------------------

static void eval_stmt(Node *n, Scope *scope, Interp *interp) {
    switch (n->type) {

        case NODE_VAR_DECL: {
            Value v = n->var_decl.value ? eval_expr(n->var_decl.value, scope, interp)
                                        : val_null();
            scope_declare(scope, n->var_decl.name, v, n->var_decl.is_const);
            break;
        }

        case NODE_ASSIGN: {
            Value *existing = scope_lookup(scope, n->assign.name);
            if (!existing) {
                fprintf(stderr, "[line %d] Runtime error: '%s' is not declared\n",
                        n->line, n->assign.name);
                exit(1);
            }
            Value v = eval_expr(n->assign.value, scope, interp);
            scope_set(scope, n->assign.name, v);
            break;
        }

        case NODE_INDEX_ASSIGN: {
            Value *arr = scope_lookup(scope, n->index_assign.name);
            if (!arr) {
                fprintf(stderr, "[line %d] Runtime error: '%s' is not declared\n",
                        n->line, n->index_assign.name);
                exit(1);
            }
            if (arr->is_const) {
                fprintf(stderr, "[line %d] Runtime error: cannot modify constant array '%s'\n",
                        n->line, n->index_assign.name);
                exit(1);
            }
            if (arr->kind != VAL_ARRAY) {
                fprintf(stderr, "[line %d] Runtime error: '%s' is not an array\n",
                        n->line, n->index_assign.name);
                exit(1);
            }
            Value idx_val = eval_expr(n->index_assign.index, scope, interp);
            long long idx = val_as_int(idx_val, n->line);
            long long raw = idx;
            if (idx < 0) idx += arr->arr.len; // negative indexing: -1 = last
            if (idx < 0 || idx >= arr->arr.len) {
                fprintf(stderr, "[line %d] Runtime error: index %lld out of bounds (len %d)\n",
                        n->line, raw, arr->arr.len);
                exit(1);
            }
            Value new_val = eval_expr(n->index_assign.value, scope, interp);
            val_free(&arr->arr.items[idx]);
            arr->arr.items[idx] = new_val;
            break;
        }

        case NODE_LF_OUT: {
            Value v = eval_expr(n->lf.expr, scope, interp);
            val_print(v);
            printf("\n");
            val_free(&v);
            break;
        }

        case NODE_LF_IN:
        case NODE_LF_SLEEP: {
            Value v = eval_expr(n, scope, interp);
            val_free(&v);
            break;
        }

        case NODE_IF: {
            Value cond = eval_expr(n->if_stmt.cond, scope, interp);
            int   t    = val_truthy(cond);
            val_free(&cond);
            if (t) {
                Scope *s = scope_new(scope);
                eval_block(n->if_stmt.then_b, s, interp);
                scope_free(s);
            } else if (n->if_stmt.else_b) {
                Scope *s = scope_new(scope);
                eval_block(n->if_stmt.else_b, s, interp);
                scope_free(s);
            }
            break;
        }

        case NODE_WHEN: {
            // "when condition" — loop while condition is true
            while (1) {
                Value cond = eval_expr(n->loop.cond_or_count, scope, interp);
                int   t    = val_truthy(cond);
                val_free(&cond);
                if (!t) break;
                Scope *s = scope_new(scope);
                eval_block(n->loop.body, s, interp);
                scope_free(s);
            }
            break;
        }

        case NODE_REPEAT: {
            Value count_val = eval_expr(n->loop.cond_or_count, scope, interp);
            long long count = val_as_int(count_val, n->line);
            val_free(&count_val);
            for (long long i = 0; i < count; i++) {
                Scope *s = scope_new(scope);
                eval_block(n->loop.body, s, interp);
                scope_free(s);
            }
            break;
        }

        case NODE_FUNC_CALL: {
            Value v = eval_expr(n, scope, interp);
            val_free(&v);
            break;
        }

        default:
            fprintf(stderr, "[line %d] Runtime error: unexpected statement node type %d\n",
                    n->line, n->type);
            exit(1);
    }
}

static void eval_block(Node *block, Scope *scope, Interp *interp) {
    for (int i = 0; i < block->block.count; i++)
        eval_stmt(block->block.stmts[i], scope, interp);
}

// ---------------------------------------------------------------------------
// Import processing
// ---------------------------------------------------------------------------

static char *slurp_file(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    rewind(f);
    char *buf = malloc(size + 1);
    fread(buf, 1, size, f);
    buf[size] = '\0';
    fclose(f);
    return buf;
}

static int ends_with(const char *s, const char *suffix) {
    size_t slen = strlen(s), suflen = strlen(suffix);
    return slen >= suflen && strcmp(s + slen - suflen, suffix) == 0;
}

// Dynamic list of file paths
typedef struct { char **paths; int count; int cap; } FileList;

static void filelist_push(FileList *fl, const char *path) {
    if (fl->count == fl->cap) {
        fl->cap = fl->cap ? fl->cap * 2 : 16;
        fl->paths = realloc(fl->paths, fl->cap * sizeof(char *));
    }
    fl->paths[fl->count++] = strdup(path);
}

// Recursively collect all *.bs files under dir, excluding self_path.
static void collect_bs_files(const char *dir, const char *self_path, FileList *fl) {
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char path[PATH_MAX];
        snprintf(path, sizeof(path), "%s%s", dir, e->d_name);

        struct stat st;
        if (stat(path, &st) != 0) continue;

        if (S_ISDIR(st.st_mode)) {
            char subdir[PATH_MAX];
            snprintf(subdir, sizeof(subdir), "%s%s/", dir, e->d_name);
            collect_bs_files(subdir, self_path, fl);
        } else if (S_ISREG(st.st_mode) && ends_with(e->d_name, ".bs")) {
            if (!self_path || strcmp(path, self_path) != 0)
                filelist_push(fl, path);
        }
    }
    closedir(d);
}

static void process_imports(Node *program, const char *dir,
                            const char *self_path, Interp *interp) {
    if (program->program.get_count == 0) return;

    // The entry file's directory is the project root — search it recursively
    FileList fl = {NULL, 0, 0};
    collect_bs_files(dir, self_path, &fl);

    for (int g = 0; g < program->program.get_count; g++) {
        Node *get = program->program.gets[g];

        char target[64];
        if (get->get_stmt.from_system[0]) {
            strncpy(target, get->get_stmt.from_system, 63);
        } else {
            if (!program->program.system_name[0]) {
                fprintf(stderr, "Error: 'get' without 'from' requires a 'system' declaration\n");
                exit(1);
            }
            strncpy(target, program->program.system_name, 63);
        }
        target[63] = '\0';

        int found[32] = {0};

        for (int fi_idx = 0; fi_idx < fl.count; fi_idx++) {
            char *src = slurp_file(fl.paths[fi_idx]);
            if (!src) continue;
            Node *imported = parse(src);
            free(src);

            if (strcmp(imported->program.system_name, target) != 0) {
                node_free(imported);
                continue;
            }

            int any_used = 0;
            for (int fi = 0; fi < imported->program.func_count; fi++) {
                Node *fd = imported->program.funcs[fi];
                for (int ni = 0; ni < get->get_stmt.name_count; ni++) {
                    if (!found[ni] && strcmp(fd->func_decl.name, get->get_stmt.names[ni]) == 0) {
                        if (interp->func_count >= FUNC_MAX) {
                            fprintf(stderr, "Runtime error: too many functions\n"); exit(1);
                        }
                        snprintf(interp->funcs[interp->func_count].name, 64, "%s", fd->func_decl.name);
                        interp->funcs[interp->func_count].decl = fd;
                        interp->func_count++;
                        found[ni] = 1;
                        any_used  = 1;
                    }
                }
            }

            if (any_used) {
                if (interp->imported_count < IMPORTED_MAX)
                    interp->imported_asts[interp->imported_count++] = imported;
            } else {
                node_free(imported);
            }
        }

        for (int ni = 0; ni < get->get_stmt.name_count; ni++) {
            if (!found[ni]) {
                fprintf(stderr, "Error: '%s' not found in system '%s'\n",
                        get->get_stmt.names[ni], target);
                exit(1);
            }
        }
    }

    for (int i = 0; i < fl.count; i++) free(fl.paths[i]);
    free(fl.paths);
}

// ---------------------------------------------------------------------------
// Entry point
// ---------------------------------------------------------------------------

void interp_run(Node *program, const char *dir, const char *self_path) {
    Interp interp = {.func_count = 0, .imported_count = 0};

    // Process imports first (populates interp.funcs from other files)
    process_imports(program, dir, self_path, &interp);

    // Register this file's own functions
    for (int i = 0; i < program->program.func_count; i++) {
        Node *fd = program->program.funcs[i];
        if (interp.func_count >= FUNC_MAX) {
            fprintf(stderr, "Runtime error: too many functions\n");
            exit(1);
        }
        snprintf(interp.funcs[interp.func_count].name, 64, "%s", fd->func_decl.name);
        interp.funcs[interp.func_count].decl = fd;
        interp.func_count++;
    }

    // Require INSTRUCTIONS in the entry file
    if (!program->program.instructions) {
        fprintf(stderr, "Error: no INSTRUCTIONS block found\n");
        exit(1);
    }

    // Run INSTRUCTIONS block
    Scope *global = scope_new(NULL);
    eval_block(program->program.instructions, global, &interp);
    scope_free(global);

    // Free imported ASTs now that execution is complete
    for (int i = 0; i < interp.imported_count; i++)
        node_free(interp.imported_asts[i]);
}
