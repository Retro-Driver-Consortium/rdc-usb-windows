/* rdcu_version.h - the release version for resources, C and build scripts.
 * Keep the components decimal and within a byte: driver queries pack them
 * into a word, and the VxD DDB and NDIS carry only major and minor.
 */
#ifndef RDCU_VERSION_H
#define RDCU_VERSION_H

#define RDCU_VERSION_MAJOR 0
#define RDCU_VERSION_MINOR 1
#define RDCU_VERSION_PATCH 7
#define RDCU_VERSION_BUILD 0

#define XHCI_VER_CSV RDCU_VERSION_MAJOR,RDCU_VERSION_MINOR,RDCU_VERSION_PATCH,RDCU_VERSION_BUILD
#define RDCU_VERSION_STRINGIZE_I(value) #value
#define RDCU_VERSION_STRINGIZE(value) RDCU_VERSION_STRINGIZE_I(value)
#define XHCI_VER_STR RDCU_VERSION_STRINGIZE(RDCU_VERSION_MAJOR) "." RDCU_VERSION_STRINGIZE(RDCU_VERSION_MINOR) "." RDCU_VERSION_STRINGIZE(RDCU_VERSION_PATCH) "." RDCU_VERSION_STRINGIZE(RDCU_VERSION_BUILD)

#endif /* RDCU_VERSION_H */
