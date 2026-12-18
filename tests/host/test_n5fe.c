/*
 * test_n5fe.c - host test of the Windows 98 First Edition selector.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include <stdio.h>

#include "../../src/wdm/net/ndis5/rdcu_n5_fe.h"

#define NDIS_ATTRIBUTE_DESERIALIZE 0x00000020UL

int main(void)
{
    static const struct {
        const char *name;
        unsigned long major;
        unsigned long minor;
        unsigned long build;
        unsigned long vmmVersion;
        int expected;
        int copy;
        unsigned long attributes;
    } cases[] = {
        { "Windows 95 RTM", 4, 0, 950, 0x0400, 0, 0, NDIS_ATTRIBUTE_DESERIALIZE },
        { "Windows 95 OSR2", 4, 0, 1111, 0x0400, 0, 0, NDIS_ATTRIBUTE_DESERIALIZE },
        { "Windows 98 FE", 4, 10, 1998, 0x040A, 1, 1, 0UL },
        { "4.10 just below the SE cutoff", 4, 10, 2221, 0x040A, 1, 1, 0UL },
        { "Windows 98 SE", 4, 10, 2222, 0x040A, 0, 0, NDIS_ATTRIBUTE_DESERIALIZE },
        { "4.10 above the SE cutoff", 4, 10, 2223, 0x040A, 0, 0, NDIS_ATTRIBUTE_DESERIALIZE },
        { "4.10 without a version read", 0, 0, 0, 0x040A, 0, 1, NDIS_ATTRIBUTE_DESERIALIZE },
        { "Windows Me without a version read", 0, 0, 0, 0x045A, 0, 0, NDIS_ATTRIBUTE_DESERIALIZE },
        { "Windows 95 without a version read", 0, 0, 0, 0x0400, 0, 0, NDIS_ATTRIBUTE_DESERIALIZE },
        { "NT without a version read", 0, 0, 0, 0, 0, 0, NDIS_ATTRIBUTE_DESERIALIZE },
        { "Windows Me", 4, 90, 3000, 0x045A, 0, 0, NDIS_ATTRIBUTE_DESERIALIZE },
        { "Windows NT 4.0", 4, 0, 1381, 0, 0, 0, NDIS_ATTRIBUTE_DESERIALIZE },
        { "FE string from Windows 95", 4, 10, 1998, 0x0400, 0, 0, NDIS_ATTRIBUTE_DESERIALIZE },
        { "FE string from Windows Me", 4, 10, 1998, 0x045A, 0, 0, NDIS_ATTRIBUTE_DESERIALIZE },
        { "FE string without a VMM version", 4, 10, 1998, 0, 0, 0, NDIS_ATTRIBUTE_DESERIALIZE },
        { "Windows 2000", 5, 0, 2195, 0, 0, 0, NDIS_ATTRIBUTE_DESERIALIZE },
        { "Windows XP", 5, 1, 2600, 0, 0, 0, NDIS_ATTRIBUTE_DESERIALIZE }
    };
    static const struct {
        const char *text;
        unsigned long major;
        unsigned long minor;
        unsigned long build;
    } versions[] = {
        { "4.10.1998", 4, 10, 1998 },
        { "4.10.2222", 4, 10, 2222 },
        { "4.90.3000", 4, 90, 3000 },
        { "4.10.0", 4, 10, 0 },
        { "4.00.950", 4, 0, 950 }
    };
    static const char *const invalid[] = {
        "", "4.10", "4.10.", "4..1998", "4.10.-1", "4.10.65536",
        "4.10.42949672960", "4.10.1998 A", "4.10.1998.0"
    };
    RDCU_N5_VERSION version;
    int serial;
    unsigned int checks = 0;
    unsigned int i;
    unsigned int failures = 0;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        serial = RdcuPlatIs98Fe(cases[i].major, cases[i].minor,
                               cases[i].build, cases[i].vmmVersion);
        checks += 3;
        if (serial != cases[i].expected) {
            fprintf(stderr, "FAIL: %s decision\n", cases[i].name);
            failures++;
        }
        if (RdcuN5CopyReceives(serial, cases[i].vmmVersion, cases[i].build) !=
            cases[i].copy) {
            fprintf(stderr, "FAIL: %s receive copy decision\n", cases[i].name);
            failures++;
        }
        if (RdcuN5Attributes(serial, NDIS_ATTRIBUTE_DESERIALIZE) !=
            cases[i].attributes) {
            fprintf(stderr, "FAIL: %s attributes\n", cases[i].name);
            failures++;
        }
    }
    for (i = 0; i < sizeof(versions) / sizeof(versions[0]); i++) {
        checks++;
        if (!RdcuN5ParseVersion(versions[i].text, &version) ||
            version.Major != versions[i].major ||
            version.Minor != versions[i].minor ||
            version.Build != versions[i].build) {
            fprintf(stderr, "FAIL: parse %s\n", versions[i].text);
            failures++;
        }
    }
    for (i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++) {
        version.Major = version.Minor = version.Build = 0;
        checks++;
        if (RdcuN5ParseVersion(invalid[i], &version) ||
            version.Major != 0 || version.Minor != 0 || version.Build != 0) {
            fprintf(stderr, "FAIL: reject %s\n", invalid[i]);
            failures++;
        }
    }
    printf("test_n5fe: %u checks, %u failures\n", checks, failures);
    return failures != 0;
}
