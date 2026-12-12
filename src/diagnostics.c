#include "diagnostics.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void diagnostics_locate(const char *source, size_t start, size_t offset,
                        size_t *line, size_t *column)
{
    if (!start) *line = *column = 1;
    for (size_t i = start; i < offset; ++i) {
        if (source[i] == '\n' && i && source[i - 1] == '\r') continue;
        if (source[i] == '\r' || source[i] == '\n') {
            ++*line;
            *column = 1;
        } else {
            ++*column;
        }
    }
}

int diagnostics_add(DiagnosticList *list, const char *source, size_t length,
                    DiagnosticKind kind, size_t offset, const char *message)
{
    char *copy;
    Diagnostic *resized;
    size_t new_capacity;
    Diagnostic *entry;

    if (offset > length) offset = length;
    copy = malloc(strlen(message) + 1);
    if (!copy) return 0;
    strcpy(copy, message);

    /* Место закончилось — расширяем массив ошибок. */
    if (list->count == list->capacity) {
        if (list->capacity > SIZE_MAX / 2) { free(copy); return 0; }
        new_capacity = list->capacity ? list->capacity * 2 : 4;
        if (new_capacity > SIZE_MAX / sizeof(*list->items)) {
            free(copy);
            return 0;
        }
        resized = realloc(list->items, new_capacity * sizeof(*list->items));
        if (!resized) { free(copy); return 0; }
        list->items = resized;
        list->capacity = new_capacity;
    }

    entry = &list->items[list->count++];
    entry->kind = kind;
    entry->offset = offset;
    diagnostics_locate(source, 0, offset, &entry->line, &entry->column);
    entry->message = copy;
    return 1;
}

void diagnostics_free(DiagnosticList *list)
{
    size_t i;
    for (i = 0; i < list->count; ++i) free(list->items[i].message);
    free(list->items);
    *list = (DiagnosticList){0};
}

void diagnostics_print(FILE *out, const DiagnosticList *list, const char *filename)
{
    size_t i;
    const char *where = filename ? filename : "<input>";
    for (i = 0; i < list->count; ++i) {
        const Diagnostic *d = &list->items[i];
        const char *kind = d->kind == DIAG_LEXICAL ? "lexical error" :
                           d->kind == DIAG_SYNTAX ? "syntax error" : "resource error";
        fprintf(out, "%s:%zu:%zu: %s: %s\n", where, d->line, d->column,
                kind, d->message);
    }
}
