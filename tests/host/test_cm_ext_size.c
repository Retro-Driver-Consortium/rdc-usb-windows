/* Exercise the IoCreateDevice size limit using the driver's kit layouts. */
#include "rdcu_cm.h"
#include <stdio.h>

#define EXTENSION(type) { #type, sizeof(type) }

int main(void)
{
    static const struct {
        const char *Name;
        unsigned long Bytes;
    } extensions[] = {
        EXTENSION(CM_NHI),
        EXTENSION(CM_COMMON),
        EXTENSION(CM_FILTER),
        EXTENSION(CM_MEMBER),
        EXTENSION(CM_NETPDO),
        EXTENSION(CM_QUERY_DEV)
    };
    unsigned long i, total;
    unsigned long failures = 0;

    for (i = 0; i < sizeof(extensions) / sizeof(extensions[0]); ++i) {
        total = extensions[i].Bytes + sizeof(DEVICE_OBJECT);
        if (total > 0xFFFFUL) {
            printf("FAIL %s with DEVICE_OBJECT: %lu bytes exceed 65535\n",
                   extensions[i].Name, total);
            ++failures;
        }
    }
    printf("CM extension sizes: %lu checks, %lu failures\n", i, failures);
    return failures != 0;
}
