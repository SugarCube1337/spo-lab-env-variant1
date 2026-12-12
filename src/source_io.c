#include "source_io.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *read_source(FILE *file, size_t *length)
{
    char chunk[BUFSIZ];
    char *data = NULL;
    size_t size = 0;
    size_t capacity = 0;
    size_t count;

    while ((count = fread(chunk, 1, sizeof(chunk), file)) != 0) {
        size_t needed;
        char *next;
        if (size > SIZE_MAX - count - 1) { free(data); return NULL; }
        needed = size + count + 1;
        if (needed > capacity) {
            size_t new_capacity = capacity ? capacity : sizeof(chunk);
            while (new_capacity < needed) {
                if (new_capacity > SIZE_MAX / 2) { new_capacity = needed; break; }
                new_capacity *= 2;
            }
            next = realloc(data, new_capacity);
            if (!next) { free(data); return NULL; }
            data = next;
            capacity = new_capacity;
        }
        memcpy(data + size, chunk, count);
        size += count;
    }
    if (ferror(file)) { free(data); return NULL; }
    if (!data) {
        data = malloc(1);
        if (!data) return NULL;
    }
    data[size] = '\0';
    *length = size;
    return data;
}

int parse_file(const char *path, ParseResult *result)
{
    size_t length = 0;
    FILE *in = fopen(path, "rb");
    if (!in) {
        fprintf(stderr, "%s: %s\n", path, strerror(errno));
        return 0;
    }
    char *source = read_source(in, &length);
    if (fclose(in) != 0 || !source) {
        fprintf(stderr, "%s: cannot read file\n", path);
        free(source);
        return 0;
    }
    *result = parse_source_n(source, length);
    free(source);
    if (result->status == PARSE_OK) return 1;
    if (result->diagnostics.count)
        diagnostics_print(stderr, &result->diagnostics, path);
    else
        fprintf(stderr, "%s: parse failed without diagnostics\n", path);
    parse_result_free(result);
    return 0;
}
