#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include "parser.h"
#include "eval.h"

static char *read_file(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) { fprintf(stderr, "Error: cannot open '%s'\n", path); exit(1); }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    rewind(f);
    char *buf = malloc(size + 1);
    fread(buf, 1, size, f);
    buf[size] = '\0';
    fclose(f);
    return buf;
}

int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "Usage: bs <file.bs>\n"); return 1; }

    // Resolve canonical path and directory of the input file
    char self_path[PATH_MAX];
    if (!realpath(argv[1], self_path)) {
        fprintf(stderr, "Error: cannot resolve path '%s'\n", argv[1]);
        return 1;
    }
    char dir[PATH_MAX];
    strncpy(dir, self_path, PATH_MAX - 1);
    dir[PATH_MAX - 1] = '\0';
    char *slash = strrchr(dir, '/');
    if (slash) slash[1] = '\0'; else strcpy(dir, "./");

    char *src     = read_file(argv[1]);
    Node *program = parse(src);
    free(src);
    interp_run(program, dir, self_path);
    node_free(program);
    return 0;
}
