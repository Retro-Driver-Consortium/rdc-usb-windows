#ifndef RDCU_INST_EXT_H
#define RDCU_INST_EXT_H

#include "rdcu_inst_core.h"

int inst_ext_inventory_subset(const char *after, const char *before);
int inst_ext_pending(const char *data, char *hash, char *before, size_t cap,
                     char *returned, size_t returnedCap);

#endif
