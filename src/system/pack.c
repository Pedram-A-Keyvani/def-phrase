/* Used by `make`: writes C that holds each file it is given, as NAME=PATH, so that the compiler
 * carries what it needs inside it (home.c) and works wherever it is put. */
#include <stdio.h>
#include <string.h>

int main(int count, char **files) {
    printf("#include \"../src/inside.h\"\n");
    for (int i = 1; i < count; i++) {
        FILE *file = fopen(strchr(files[i], '=') + 1, "rb");
        if (!file) return perror(files[i]), 1;
        printf("static const unsigned char file%d[] = {", i);
        for (int c, n = 0; (c = getc(file)) != EOF; n++) printf(n % 32 ? "%d," : "\n%d,", c);
        printf("0};\n");
        fclose(file);
    }
    printf("const Packed packed[] = {\n");
    for (int i = 1; i < count; i++) printf("    {\"%.*s\", file%d, sizeof file%d - 1},\n", (int)(strchr(files[i], '=') - files[i]), files[i], i, i);
    printf("    {0}};\n");
    return ferror(stdout);
}
