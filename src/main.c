#include <stdio.h>
#include <stdlib.h>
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
    char *src     = read_file(argv[1]);
    Node *program = parse(src);
    interp_run(program);
    node_free(program);
    free(src);
    return 0;
}
