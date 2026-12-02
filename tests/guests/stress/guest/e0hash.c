#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void inst_sha256(const unsigned char *data, size_t len, char *hex);

int main(int argc, char **argv)
{
    char expected[66], actual[65];
    unsigned char *bytes;
    size_t size;
    long length;
    FILE *file;

    if (argc == 3 && !strcmp(argv[1], "sleep")) {
        Sleep(strtoul(argv[2], NULL, 10));
        return 0;
    }
    if (argc != 3)
        return 2;
    file = fopen(argv[2], "rt");
    if (file == NULL)
        return 2;
    size = fread(expected, 1, sizeof(expected), file);
    fclose(file);
    if (size != 65 || expected[64] != '\n')
        return 2;
    expected[64] = 0;

    file = fopen(argv[1], "rb");
    if (file == NULL)
        return 2;
    if (fseek(file, 0, SEEK_END) != 0 || (length = ftell(file)) <= 0 ||
        fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return 2;
    }
    bytes = (unsigned char *)malloc((size_t)length);
    if (bytes == NULL) {
        fclose(file);
        return 2;
    }
    size = fread(bytes, 1, (size_t)length, file);
    fclose(file);
    if (size != (size_t)length) {
        free(bytes);
        return 2;
    }
    inst_sha256(bytes, size, actual);
    free(bytes);
    printf("E0 HELPER SHA256 %s\n", _strlwr(actual));
    return _stricmp(expected, actual) != 0;
}
