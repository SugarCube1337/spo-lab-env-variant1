#include "source_io.h"
#include "dot.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    ParseResult result = {0};
    if (argc != 3) {
        fprintf(stderr, "usage: %s INPUT.spo OUTPUT.dot\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (!parse_file(argv[1], &result)) return EXIT_FAILURE;
    FILE *out = fopen(argv[2], "wb");
    if (!out) {
        fprintf(stderr, "%s: %s\n", argv[2], strerror(errno));
        parse_result_free(&result);
        return EXIT_FAILURE;
    }
    int ok = ast_write_dot(out, result.root);
    if (fclose(out) != 0) ok = 0;
    parse_result_free(&result);
    if (!ok) {
        fprintf(stderr, "%s: cannot write DOT file\n", argv[2]);
        (void)remove(argv[2]);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
