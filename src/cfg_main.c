#include "cfg.h"
#include "cfg_text.h"
#include "dot.h"
#include "linear.h"
#include "source_io.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif

static const char *basename_of(const char *path)
{
    const char *name = path;
    for (; *path; ++path)
        if (*path == '/' || *path == '\\') name = path + 1;
    return name;
}

/* Без -o пишем рядом с исходником. */
static char *output_path(const char *dir, const char *source, const char *function)
{
    const char *base = basename_of(source);
    const char *ext = strrchr(base, '.');
    size_t prefix = dir ? strlen(dir) : (size_t)(base - source);
    size_t stem = ext && ext != base ? (size_t)(ext - base) : strlen(base);
    size_t tail = function ? stem + 1 + strlen(function) + sizeof(".dot") : sizeof("calls.dot");
    char *path = malloc(prefix + 1 + tail);
    if (!path) return NULL;
    memcpy(path, dir ? dir : source, prefix);
    if (dir && prefix && dir[prefix - 1] != '/' && dir[prefix - 1] != '\\')
        path[prefix++] = '/';
    if (function) {
        memcpy(path + prefix, base, stem);
        snprintf(path + prefix + stem, tail - stem, ".%s.dot", function);
    } else {
        memcpy(path + prefix, "calls.dot", tail);
    }
    return path;
}

static int write_graph(const char *path, const CfgProgram *program, const CfgFunction *f)
{
    FILE *out = fopen(path, "wb");
    if (!out) {
        fprintf(stderr, "%s: %s\n", path, strerror(errno));
        return 0;
    }
    int ok = f ? cfg_write_dot(out, f) : calls_write_dot(out, program);
    if (fclose(out) != 0) ok = 0;
    if (!ok) {
        fprintf(stderr, "%s: cannot write graph\n", path);
        (void)remove(path);
    }
    return ok;
}

static int write_program(const CfgProgram *p, const char *dir, const char *first)
{
    const char *main_file = first;
    size_t count = cfg_program_function_count(p);
    char **paths = calloc(count + 1, sizeof(*paths));
    int ok = 0;
    if (!paths) goto oom;
    for (size_t i = 0; i < count; ++i) {
        const CfgFunction *f = cfg_program_function(p, i);
        const char *file = cfg_function_filename(f);
        const char *name = cfg_function_name(f);
        if (strcmp(name, "main") == 0 && cfg_function_has_body(f)) main_file = file;
        paths[i] = output_path(dir, file, name);
        if (!paths[i]) goto oom;
        for (size_t j = 0; j < i; ++j) {
            if (!paths[j] || strcmp(paths[i], paths[j]) != 0) continue;
            const CfgFunction *prev = cfg_program_function(p, j);
            if (strcmp(file, cfg_function_filename(prev)) != 0 ||
                (cfg_function_has_body(prev) && cfg_function_has_body(f))) {
                fprintf(stderr, "%s: conflicting output paths\n", paths[i]);
                goto done;
            }
            /* Определение имеет приоритет над прототипом. */
            size_t skip = cfg_function_has_body(f) ? j : i;
            free(paths[skip]);
            paths[skip] = NULL;
            break;
        }
    }
    paths[count] = output_path(dir, main_file, NULL);
    if (!paths[count]) goto oom;
    if (dir) {
#ifdef _WIN32
        int rc = _mkdir(dir);
#else
        int rc = mkdir(dir, 0777);
#endif
        if (rc && errno != EEXIST) {
            fprintf(stderr, "%s: %s\n", dir, strerror(errno));
            goto done;
        }
    }
    for (size_t i = 0; i < count; ++i)
        if (paths[i] && !write_graph(paths[i], p, cfg_program_function(p, i))) goto done;
    ok = write_graph(paths[count], p, NULL);
    goto done;

oom:
    fprintf(stderr, "cannot allocate output paths\n");
done:
    if (paths) for (size_t i = 0; i <= count; ++i) free(paths[i]);
    free(paths);
    return ok;
}

static int write_listing(const CfgProgram *program, const char *path)
{
    LinearImage *image = linear_build(program);
    int ok = 0;
    if (linear_error(image)) {
        fprintf(stderr, "linear: %s\n", linear_error(image));
    } else if (!path) {
        ok = typed_operations_write_dot(stdout, program, image) && !fflush(stdout);
        if (!ok) fprintf(stderr, "cannot write typed graph\n");
    } else {
        FILE *out = fopen(path, "wb");
        if (!out) fprintf(stderr, "%s: %s\n", path, strerror(errno));
        else {
            ok = linear_write(out, image);
            if (fclose(out)) ok = 0;
            if (!ok) fprintf(stderr, "%s: cannot write listing\n", path);
        }
    }
    linear_free(image);
    return ok;
}

int main(int argc, char **argv)
{
    int first = 1;
    const char *dir = NULL, *listing = NULL;
    int dump = argc > 1 && strcmp(argv[1], "--dump") == 0;
    int operations = argc > 1 && strcmp(argv[1], "--operations") == 0;
    int typed = argc > 1 && strcmp(argv[1], "--typed") == 0;
    if (dump || operations || typed) {
        first = 2;
    } else {
        while (first + 1 < argc && argv[first][0] == '-') {
            if (!strcmp(argv[first], "-o") && !dir) dir = argv[first + 1];
            else if (!strcmp(argv[first], "--asm") && !listing) listing = argv[first + 1];
            else break;
            first += 2;
        }
    }
    if (argc <= first || (dir && !*dir) || (listing && !*listing) || argv[first][0] == '-') {
        fprintf(stderr, "usage: %s [--dump | --operations | --typed | [--asm FILE] [-o DIR]] INPUT.spo ...\n", argv[0]);
        return EXIT_FAILURE;
    }
    for (int i = first; listing && i < argc; ++i) {
        if (!strcmp(listing, argv[i])) {
            fprintf(stderr, "output matches input: %s\n", listing);
            return EXIT_FAILURE;
        }
    }
    size_t count = (size_t)(argc - first);
    ParseResult *trees = calloc(count, sizeof(*trees));
    CfgInputFile *files = calloc(count, sizeof(*files));
    if (!trees || !files) {
        free(trees);
        free(files);
        fprintf(stderr, "cannot allocate inputs\n");
        return EXIT_FAILURE;
    }
    int ok = 1;
    size_t parsed = 0;
    for (size_t i = 0; i < count; ++i) {
        const char *path = argv[(size_t)first + i];
        if (parse_file(path, &trees[i]))
            files[parsed++] = (CfgInputFile){path, trees[i].root};
        else
            ok = 0;
    }
    CfgResult result = cfg_build(files, parsed);
    /* Граф уже не зависит от AST. */
    for (size_t i = 0; i < count; ++i) parse_result_free(&trees[i]);
    free(trees);
    free(files);

    if (result.status == CFG_OUT_OF_MEMORY) fprintf(stderr, "cannot allocate CFG\n");
    for (size_t i = 0; i < result.diagnostic_count; ++i) {
        const CfgDiagnostic *d = &result.diagnostics[i];
        fprintf(stderr, "%s:%zu:%zu: CFG error: %s\n", d->filename, d->line, d->column, d->message);
    }
    ok = ok && result.status == CFG_OK;
    if (ok && typed) {
        ok = write_listing(result.program, NULL);
    } else if (ok && (dump || operations)) {
        ok = operations ? operations_write_dot(stdout, result.program)
                        : cfg_write_text(stdout, result.program);
        if (fflush(stdout) != 0) ok = 0;
        if (!ok) fprintf(stderr, "cannot write to stdout\n");
    } else if (ok) {
        if (listing) ok = write_listing(result.program, listing);
        if (ok && (!listing || dir)) ok = write_program(result.program, dir, argv[first]);
    }
    cfg_result_free(&result);
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
