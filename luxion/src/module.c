#define _XOPEN_SOURCE 700
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "module.h"
#include "parser.h"

#define MODULE_MAX_DEPTH 256
#define READ_CHUNK_SIZE 8192

typedef enum {
    MODULE_LOADING,
    MODULE_LOADED
} ModuleState;

typedef struct {
    char *canonical_path;
    ModuleState state;
} ModuleRecord;

typedef struct {
    ModuleRecord *records;
    size_t count;
    size_t capacity;
    size_t depth;
    Program *output;
    const char *stdlib_dir;
    ModuleError *error;
} LoadContext;

static void set_error(ModuleError *err, const char *file,
                      int line, int col, const char *fmt, ...)
{
    va_list ap;
    if (!err)
        return;
    if (file)
        snprintf(err->file, sizeof err->file, "%s", file);
    else
        err->file[0] = '\0';
    err->line = line;
    err->col = col;
    va_start(ap, fmt);
    vsnprintf(err->message, sizeof err->message, fmt, ap);
    va_end(ap);
}

static char *string_copy(const char *s)
{
    size_t n;
    char *copy;
    if (!s)
        return NULL;
    n = strlen(s);
    if (n == SIZE_MAX)
        return NULL;
    copy = malloc(n + 1);
    if (copy)
        memcpy(copy, s, n + 1);
    return copy;
}

static char *path_join(const char *left, const char *right)
{
    size_t a, b, need;
    int separator;
    char *result;

    if (!left || !right)
        return NULL;
    a = strlen(left);
    b = strlen(right);
    separator = (a > 0 && left[a - 1] != '/');
    if (a > SIZE_MAX - b - (size_t)separator - 1)
        return NULL;
    need = a + (size_t)separator + b + 1;
    result = malloc(need);
    if (!result)
        return NULL;
    memcpy(result, left, a);
    if (separator)
        result[a++] = '/';
    memcpy(result + a, right, b + 1);
    return result;
}

static char *path_directory(const char *path)
{
    const char *slash;
    size_t length;
    char *directory;

    if (!path || !(slash = strrchr(path, '/')))
        return string_copy(".");
    if (slash == path)
        return string_copy("/");
    length = (size_t)(slash - path);
    directory = malloc(length + 1);
    if (!directory)
        return NULL;
    memcpy(directory, path, length);
    directory[length] = '\0';
    return directory;
}

static int is_absolute_path(const char *path)
{
    return path && path[0] == '/';
}

static int has_library_extension(const char *path)
{
    size_t length;
    if (!path)
        return 0;
    length = strlen(path);
    return length >= 2 && strcmp(path + length - 2, ".l") == 0;
}

static char *canonical_existing_path(const char *path)
{
    if (!path)
        return NULL;
    return realpath(path, NULL);
}

static char *resolve_include_path(LoadContext *ctx,
                                  const char *parent_file,
                                  const char *include_path,
                                  int line, int col)
{
    char *directory = NULL;
    char *candidate = NULL;
    char *canonical = NULL;
    int first_errno = 0;

    if (!has_library_extension(include_path)) {
        set_error(ctx->error, parent_file, line, col,
                  "Library imports must use the .l extension: '%s'", include_path);
        return NULL;
    }

    if (is_absolute_path(include_path)) {
        canonical = canonical_existing_path(include_path);
        if (!canonical) {
            set_error(ctx->error, parent_file, line, col,
                      "Cannot resolve included file '%s': %s",
                      include_path, strerror(errno));
        }
        return canonical;
    }

    directory = path_directory(parent_file);
    if (!directory) {
        set_error(ctx->error, parent_file, line, col, "Out of memory");
        return NULL;
    }
    candidate = path_join(directory, include_path);
    free(directory);
    if (!candidate) {
        set_error(ctx->error, parent_file, line, col, "Out of memory");
        return NULL;
    }

    canonical = canonical_existing_path(candidate);
    if (canonical) {
        free(candidate);
        return canonical;
    }
    first_errno = errno;
    free(candidate);

    if (first_errno != ENOENT && first_errno != ENOTDIR) {
        set_error(ctx->error, parent_file, line, col,
                  "Cannot resolve included file '%s': %s",
                  include_path, strerror(first_errno));
        return NULL;
    }

    candidate = path_join(ctx->stdlib_dir, include_path);
    if (!candidate) {
        set_error(ctx->error, parent_file, line, col, "Out of memory");
        return NULL;
    }
    canonical = canonical_existing_path(candidate);
    if (!canonical) {
        int second_errno = errno;
        set_error(ctx->error, parent_file, line, col,
                  "Cannot find include '%s' (searched beside the source and in '%s'): %s",
                  include_path, ctx->stdlib_dir, strerror(second_errno));
    }
    free(candidate);
    return canonical;
}

static char *read_source_file(const char *path, ModuleError *err)
{
    FILE *file;
    char *buffer = NULL;
    size_t length = 0;
    size_t capacity = 0;

    file = fopen(path, "rb");
    if (!file) {
        set_error(err, path, 0, 0, "Cannot open source file: %s", strerror(errno));
        return NULL;
    }

    for (;;) {
        unsigned char chunk[READ_CHUNK_SIZE];
        size_t amount = fread(chunk, 1, sizeof chunk, file);

        if (amount > 0) {
            size_t required;
            if (memchr(chunk, '\0', amount) != NULL) {
                set_error(err, path, 0, 0,
                          "Source file contains a NUL byte");
                free(buffer);
                fclose(file);
                return NULL;
            }
            if (length > SIZE_MAX - amount - 1 ||
                length + amount > (size_t)INT_MAX) {
                set_error(err, path, 0, 0,
                          "Source file exceeds the parser's INT_MAX byte limit");
                free(buffer);
                fclose(file);
                return NULL;
            }
            required = length + amount + 1;
            /* Keep the null-pointer invariant explicit for analyzers and reviewers:
             * capacity == 0 always implies buffer == NULL. */
            if (!buffer || required > capacity) {
                size_t new_capacity = capacity ? capacity : READ_CHUNK_SIZE;
                char *new_buffer;
                while (new_capacity < required) {
                    if (new_capacity > SIZE_MAX / 2) {
                        new_capacity = required;
                        break;
                    }
                    new_capacity *= 2;
                }
                new_buffer = realloc(buffer, new_capacity);
                if (!new_buffer) {
                    set_error(err, path, 0, 0, "Out of memory while reading source");
                    free(buffer);
                    fclose(file);
                    return NULL;
                }
                buffer = new_buffer;
                capacity = new_capacity;
            }
            memcpy(buffer + length, chunk, amount);
            length += amount;
        }

        if (ferror(file)) {
            int saved_errno = errno;
            set_error(err, path, 0, 0, "I/O error while reading source: %s",
                      saved_errno ? strerror(saved_errno) : "unknown read error");
            free(buffer);
            fclose(file);
            return NULL;
        }
        if (feof(file))
            break;
        if (amount == 0) {
            set_error(err, path, 0, 0, "Read made no progress");
            free(buffer);
            fclose(file);
            return NULL;
        }
    }

    if (!buffer) {
        buffer = malloc(1);
        if (!buffer) {
            set_error(err, path, 0, 0, "Out of memory while reading source");
            fclose(file);
            return NULL;
        }
    }
    buffer[length] = '\0';
    if (fclose(file) != 0) {
        set_error(err, path, 0, 0, "Error closing source file: %s", strerror(errno));
        free(buffer);
        return NULL;
    }
    return buffer;
}

static size_t find_record(const LoadContext *ctx, const char *path)
{
    size_t i;
    for (i = 0; i < ctx->count; ++i) {
        if (strcmp(ctx->records[i].canonical_path, path) == 0)
            return i;
    }
    return SIZE_MAX;
}

static int add_record(LoadContext *ctx, const char *path, size_t *index_out)
{
    ModuleRecord *new_records;
    size_t new_capacity;
    char *copy;

    if (ctx->count == ctx->capacity) {
        new_capacity = ctx->capacity ? ctx->capacity * 2 : 8;
        if (new_capacity < ctx->capacity ||
            new_capacity > SIZE_MAX / sizeof *new_records)
            return -1;
        new_records = realloc(ctx->records,
                              new_capacity * sizeof *new_records);
        if (!new_records)
            return -1;
        ctx->records = new_records;
        ctx->capacity = new_capacity;
    }
    copy = string_copy(path);
    if (!copy)
        return -1;
    ctx->records[ctx->count].canonical_path = copy;
    ctx->records[ctx->count].state = MODULE_LOADING;
    *index_out = ctx->count++;
    return 0;
}

static int path_has_basename(const char *path, const char *basename)
{
    const char *name = strrchr(path, '/');
    name = name ? name + 1 : path;
    return strcmp(name, basename) == 0;
}

static int process_module(LoadContext *ctx, const char *canonical_path,
                          int is_entry, const char *requested_by,
                          int request_line, int request_col)
{
    size_t existing;
    size_t record_index;
    char *source;
    Program *parsed;
    ParseError parse_error;
    int i;

    existing = find_record(ctx, canonical_path);
    if (existing != SIZE_MAX) {
        if (ctx->records[existing].state == MODULE_LOADING) {
            set_error(ctx->error, requested_by, request_line, request_col,
                      "Circular include detected for '%s'", canonical_path);
            return -1;
        }
        return 0; /* ya se cargo: include duplicado */
    }

    if (ctx->depth >= MODULE_MAX_DEPTH) {
        set_error(ctx->error, requested_by ? requested_by : canonical_path,
                  request_line, request_col,
                  "Maximum include depth (%d) exceeded", MODULE_MAX_DEPTH);
        return -1;
    }
    if (add_record(ctx, canonical_path, &record_index) < 0) {
        set_error(ctx->error, canonical_path, 0, 0, "Out of memory");
        return -1;
    }
    ctx->depth++;

    source = read_source_file(canonical_path, ctx->error);
    if (!source)
        goto fail;

    parsed = parse_program_named(source, canonical_path, &parse_error);
    free(source);
    source = NULL;
    if (!parsed) {
        set_error(ctx->error, canonical_path,
                  parse_error.line, parse_error.col, "%s",
                  parse_error.message[0] ? parse_error.message : "Parse error");
        goto fail;
    }

    /* Native libraries are enabled only when their .l module is imported. */
    if (!is_entry && path_has_basename(canonical_path, "maths.l"))
        ctx->output->native_libraries |= LUXION_NATIVE_LIBRARY_MATH;
    if (!is_entry && path_has_basename(canonical_path, "windows.l"))
        ctx->output->native_libraries |= LUXION_NATIVE_LIBRARY_WINDOWS;

    for (i = 0; i < parsed->count; ++i) {
        Node *node = parsed->nodes[i];

        if (node->type == NODE_INCLUDE) {
            char *resolved = resolve_include_path(ctx, canonical_path,
                                                  node->as.include.path,
                                                  node->line, node->col);
            if (!resolved) {
                program_free(parsed);
                goto fail;
            }
            if (process_module(ctx, resolved, 0, node->source_file,
                               node->line, node->col) < 0) {
                free(resolved);
                program_free(parsed);
                goto fail;
            }
            free(resolved);
            continue;
        }

        if (!is_entry && node->type == NODE_END) {
            set_error(ctx->error, node->source_file,
                      node->line, node->col,
                      "The 'end' instruction is not allowed inside a library");
            program_free(parsed);
            goto fail;
        }

        /* Transferimos la propiedad del nodo al AST expandido. */
        if (program_add(ctx->output, node) < 0) {
            set_error(ctx->error, node->source_file,
                      node->line, node->col, "Out of memory while expanding modules");
            program_free(parsed);
            goto fail;
        }
        parsed->nodes[i] = NULL;
    }

    program_free(parsed);
    ctx->records[record_index].state = MODULE_LOADED;
    ctx->depth--;
    return 0;

fail:
    ctx->depth--;
    return -1;
}

Program *module_load_program(const char *entry_path,
                             const char *stdlib_dir,
                             ModuleError *err)
{
    LoadContext ctx;
    Program *result;
    char *canonical_entry;
    size_t i;

    if (err) {
        err->file[0] = '\0';
        err->line = 0;
        err->col = 0;
        err->message[0] = '\0';
    }
    if (!entry_path || entry_path[0] == '\0') {
        set_error(err, NULL, 0, 0, "Missing entry source path");
        return NULL;
    }

    canonical_entry = canonical_existing_path(entry_path);
    if (!canonical_entry) {
        set_error(err, entry_path, 0, 0,
                  "Cannot resolve entry source: %s", strerror(errno));
        return NULL;
    }

    memset(&ctx, 0, sizeof ctx);
    ctx.stdlib_dir = (stdlib_dir && stdlib_dir[0]) ? stdlib_dir : "stdlib";
    ctx.error = err;
    ctx.output = program_new();
    if (!ctx.output) {
        free(canonical_entry);
        set_error(err, entry_path, 0, 0, "Out of memory");
        return NULL;
    }

    if (process_module(&ctx, canonical_entry, 1, NULL, 0, 0) < 0) {
        program_free(ctx.output);
        result = NULL;
    } else {
        result = ctx.output;
    }

    free(canonical_entry);
    for (i = 0; i < ctx.count; ++i)
        free(ctx.records[i].canonical_path);
    free(ctx.records);
    return result;
}
