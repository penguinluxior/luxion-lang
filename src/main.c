#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "interpreter.h"
#include "module.h"

static int has_luxion_source_extension(const char *path)
{
    size_t length;
    if (!path)
        return 0;
    length = strlen(path);
    return length >= 4 && strcmp(path + length - 4, ".lux") == 0;
}

int main(int argc, char **argv)
{
    const char *stdlib_dir;
    ModuleError error;
    Program *program;
    int exit_code;

    if (argc != 2) {
        fprintf(stderr, "LUXION 0.4 Alpha + windows.l\nUsage: lux <file.lux>\n");
        return 2;
    }

    if (!has_luxion_source_extension(argv[1])) {
        fprintf(stderr, "LUXION error: source programs must use the .lux extension\n");
        return 2;
    }

    stdlib_dir = getenv("LUXION_STDLIB");
    program = module_load_program(argv[1], stdlib_dir, &error);
    if (!program) {
        if (error.file[0]) {
            if (error.line > 0)
                fprintf(stderr, "%s:%d:%d: error: %s\n",
                        error.file, error.line, error.col, error.message);
            else
                fprintf(stderr, "%s: error: %s\n",
                        error.file, error.message);
        } else {
            fprintf(stderr, "LUXION error: %s\n", error.message);
        }
        return 1;
    }

    exit_code = interpreter_run(program);
    program_free(program);
    return exit_code;
}
