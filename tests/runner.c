#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>

#define MAX_OUTPUT  (64 * 1024)
#define MAX_TESTS   256
#define BS_BIN      "./bs"
#define TEST_DIR    "tests"

// ANSI colours
#define GREEN  "\033[32m"
#define RED    "\033[31m"
#define YELLOW "\033[33m"
#define RESET  "\033[0m"

// Run one test. Returns 1=pass, 0=fail, -1=skip.
static int run_test(const char *display, const char *bs_path, const char *exp_path) {
    // Read expected output
    FILE *ef = fopen(exp_path, "r");
    if (!ef) {
        printf("  " YELLOW "SKIP" RESET "  %s  (no .expected file)\n", display);
        return -1;
    }
    char *expected = calloc(MAX_OUTPUT, 1);
    size_t elen = fread(expected, 1, MAX_OUTPUT - 1, ef);
    fclose(ef);
    expected[elen] = '\0';

    // Run the interpreter and capture stdout; discard stderr
    char cmd[1024];
    snprintf(cmd, sizeof(cmd), "%s %s 2>/dev/null", BS_BIN, bs_path);
    FILE *pipe = popen(cmd, "r");
    if (!pipe) {
        printf("  " RED "ERROR" RESET " %s  (could not launch bs)\n", display);
        free(expected);
        return 0;
    }
    char *actual = calloc(MAX_OUTPUT, 1);
    size_t alen = fread(actual, 1, MAX_OUTPUT - 1, pipe);
    actual[alen] = '\0';
    pclose(pipe);

    int pass = strcmp(actual, expected) == 0;

    if (pass) {
        printf("  " GREEN "PASS" RESET "  %s\n", display);
    } else {
        printf("  " RED "FAIL" RESET "  %s\n", display);

        // Print a simple diff: show first diverging line
        const char *ep = expected, *ap = actual;
        int line = 1;
        while (*ep && *ap && *ep == *ap) {
            if (*ep == '\n') line++;
            ep++; ap++;
        }
        char exp_line[256] = "", act_line[256] = "";
        const char *el = ep; while (el > expected && *(el-1) != '\n') el--;
        const char *al = ap; while (al > actual   && *(al-1) != '\n') al--;
        int ei = 0, ai = 0;
        while (*el && *el != '\n' && ei < 255) exp_line[ei++] = *el++;
        while (*al && *al != '\n' && ai < 255) act_line[ai++] = *al++;
        exp_line[ei] = act_line[ai] = '\0';

        printf("        line %d — expected: \"%s\"\n", line, exp_line);
        printf("               actual:   \"%s\"\n", act_line);
    }

    free(expected);
    free(actual);
    return pass;
}

// Simple strcmp comparator for qsort
static int cmp_str(const void *a, const void *b) {
    return strcmp(*(const char **)a, *(const char **)b);
}

int main(void) {
    DIR *dir = opendir(TEST_DIR);
    if (!dir) {
        fprintf(stderr, "Cannot open %s/ directory\n", TEST_DIR);
        return 1;
    }

    // Collect test subdirectory names that contain a matching <name>.bs file
    char names[MAX_TESTS][256];
    const char *ptrs[MAX_TESTS];
    int count = 0;
    struct dirent *entry;
    while ((entry = readdir(dir)) && count < MAX_TESTS) {
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..")) continue;

        char subpath[512];
        snprintf(subpath, sizeof(subpath), "%s/%s", TEST_DIR, entry->d_name);

        struct stat st;
        if (stat(subpath, &st) != 0 || !S_ISDIR(st.st_mode)) continue;

        // Must have a <name>.bs entry file inside
        char bs_path[512];
        snprintf(bs_path, sizeof(bs_path), "%s/%s.bs", subpath, entry->d_name);
        if (stat(bs_path, &st) != 0) continue;

        strncpy(names[count], entry->d_name, 255);
        names[count][255] = '\0';
        ptrs[count] = names[count];
        count++;
    }
    closedir(dir);

    qsort(ptrs, count, sizeof(char *), cmp_str);

    printf("BetterScript Test Runner\n");
    printf("========================\n");

    int passed = 0, failed = 0, skipped = 0;

    for (int i = 0; i < count; i++) {
        char bs_path[512], exp_path[512];

        snprintf(bs_path,  sizeof(bs_path),  "%s/%s/%s.bs",       TEST_DIR, ptrs[i], ptrs[i]);
        snprintf(exp_path, sizeof(exp_path), "%s/%s/%s.expected",  TEST_DIR, ptrs[i], ptrs[i]);

        int result = run_test(ptrs[i], bs_path, exp_path);
        if      (result  > 0) passed++;
        else if (result == 0) failed++;
        else                  skipped++;
    }

    printf("========================\n");
    printf("  %s%d passed%s  |  %s%d failed%s  |  %s%d skipped%s\n",
           GREEN, passed,  RESET,
           failed  ? RED    : RESET, failed,  RESET,
           skipped ? YELLOW : RESET, skipped, RESET);

    return failed > 0 ? 1 : 0;
}
