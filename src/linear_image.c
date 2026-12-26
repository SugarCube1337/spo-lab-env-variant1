#include "linear_internal.h"

#include <inttypes.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

/* Все объекты одного образа освобождаются вместе. */
struct Allocation {
    Allocation *next;
    max_align_t payload[];
};

void *image_alloc(LinearImage *image, size_t bytes)
{
    if (image->error) return NULL;
    Allocation *p = bytes <= SIZE_MAX - sizeof(*p) ? calloc(1, sizeof(*p) + bytes) : NULL;
    if (!p) {
        image->error = "out of memory";
        return NULL;
    }
    p->next = image->pool;
    image->pool = p;
    return p->payload;
}

void linear_free(LinearImage *image)
{
    if (!image) return;
    while (image->pool) {
        Allocation *p = image->pool;
        image->pool = p->next;
        free(p);
    }
    free(image);
}

const char *linear_error(const LinearImage *image)
{
    return image ? image->error : "out of memory";
}

const char *image_format(LinearImage *image, const char *fmt, ...)
{
    if (image->error) return NULL;
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(NULL, 0, fmt, args);
    va_end(args);
    if (n < 0) { image->error = "format error"; return NULL; }
    char *s = image_alloc(image, (size_t)n + 1);
    if (s) {
        va_start(args, fmt);
        vsnprintf(s, (size_t)n + 1, fmt, args);
        va_end(args);
    }
    return s;
}

void group(LinearImage *image, const char *label)
{
    Group *g = image_alloc(image, sizeof(*g));
    if (!g) return;
    g->label = label;
    if (image->last) image->last->next = g;
    else image->first = g;
    image->last = g;
}

Instruction *emit(LinearImage *image, const char *name, const char *a, const char *b, const char *c)
{
    if (image->error) return NULL;
    /* Один байт кода и регистра, два байта адреса, четыре байта константы. */
    if (!strcmp(name, "li")) image->size += 1 + 1 + VM_WORD;
    else if (!strcmp(name, "enter")) image->size += 1 + VM_ADDRESS;
    else {
        const char *args[] = {a, b, c};
        ++image->size;
        for (size_t i = 0; i < VM_OPERANDS && args[i]; ++i)
            image->size += args[i][0] == 'r' ? 1u : VM_ADDRESS;
    }
    if (image->size > VM_BANK_BYTES) { image->error = "code and data exceed RAM"; return NULL; }
    Instruction *ins = image_alloc(image, sizeof(*ins));
    if (!ins) return NULL;
    *ins = (Instruction){name, {a, b, c}, NULL};
    Group *g = image->last;
    if (g->last) g->last->next = ins;
    else g->first = ins;
    g->last = ins;
    return ins;
}

static Data *new_data(LinearImage *image, size_t size)
{
    if (image->error) return NULL;
    if (size > VM_BANK_BYTES - image->size) {
        image->error = "code and data exceed RAM";
        return NULL;
    }
    image->size += size;
    Data *d = image_alloc(image, sizeof(*d));
    if (!d) return NULL;
    d->label = image_format(image, "K%zu", image->data_count++);
    d->next = image->data;
    image->data = d;
    return d;
}

const char *constant(LinearImage *image, uint32_t value)
{
    for (Data *d = image->data; d; d = d->next)
        if (!d->bytes && d->value == value) return d->label;
    Data *d = new_data(image, VM_WORD);
    if (!d) return NULL;
    d->value = value;
    return d->label;
}

const char *string_data(LinearImage *image, const unsigned char *bytes, size_t length)
{
    Data *d = new_data(image, length);
    if (!d) return NULL;
    d->bytes = bytes;
    d->length = length;
    return d->label;
}

int linear_write(FILE *out, const LinearImage *image)
{
    if (!out || linear_error(image)) return 0;
    fputs("[section ram, code]\n", out);
    for (const Group *g = image->first; g; g = g->next) {
        fprintf(out, "%s:\n", g->label);
        for (const Instruction *ins = g->first; ins; ins = ins->next) {
            fprintf(out, "    %s", ins->mnemonic);
            for (size_t i = 0; i < VM_OPERANDS && ins->args[i]; ++i)
                fprintf(out, "%s%s", i ? ", " : " ", ins->args[i]);
            fputs("\n", out);
        }
    }
    if (image->data) fputs("\n; constants\n", out);
    for (const Data *d = image->data; d; d = d->next) {
        if (!d->bytes) fprintf(out, "%s: dd %" PRIu32 "\n", d->label, d->value);
        else {
            fprintf(out, "%s: db ", d->label);
            for (size_t i = 0; i < d->length; ++i)
                fprintf(out, "%s%u", i ? ", " : "", (unsigned)d->bytes[i]);
            fputs("\n", out);
        }
    }
    return !ferror(out);
}
