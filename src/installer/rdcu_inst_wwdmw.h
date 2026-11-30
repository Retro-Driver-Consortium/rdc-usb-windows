/* rdcu_inst_wwdmw.h - whether rdc-winwdm is installed, read from the
 * system (rdcu_inst_wwdmw.c; design record 0054). No Windows type: the
 * engine includes it beside its own headers. */

#ifndef RDCU_INST_WWDMW_H
#define RDCU_INST_WWDMW_H

#include <stddef.h>

/* Reads the system for kind (rdcu_inst_wwdm.h's WWDM_SYS_*) and returns
 * the verdict (WWDM_FOUND and the others), with the user's message in msg
 * (mcap bytes) and the log's line in log (lcap bytes). Nothing is
 * written. WWDM_SYS_NONE: WWDM_FOUND, msg and log left as they are. */
int inst_wwdm_check(int kind, char *msg, size_t mcap, char *log, size_t lcap);

#endif
