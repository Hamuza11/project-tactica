#include <stdio.h>
#include <string.h>

#include "tactica/version.h"

int main(void)
{
    const char *version = tactica_version_string();

    if (version == NULL || strcmp(version, TACTICA_VERSION_STRING) != 0) {
        fprintf(stderr, "version test failed: unexpected version string\n");
        return 1;
    }

    printf("version test ok: %s\n", version);
    return 0;
}
