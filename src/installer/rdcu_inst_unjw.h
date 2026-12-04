/* Windows bindings for the uninstall journal (record 0002 section 9.13). */
#ifndef RDCU_INST_UNJW_H
#define RDCU_INST_UNJW_H

#include "rdcu_inst_jrnw.h"
#include "rdcu_inst_unj.h"

#define UNJW_STORE_KEY  "Software\\RdcUsb\\Uninstall"
#define UNJW_RESULT_KEY "Software\\RdcUsb\\UninstallResult"
#define UNJW_MARKER     "RDCUUNI.BOT"

typedef struct UNJW {
    JRNW Fin;
    UNJ_IO Io;
} UNJW;

int inst_unjw_init(UNJW *w, const char *source, void (*log)(const char *));
int inst_unjw_upgrade(void);
int inst_unjw_service_running(void);
int inst_unjw_retire(UNJW *w);
int inst_unjw_last_dir(char *dir, size_t cap);
int inst_unjw_command(char *command, size_t cap);
int inst_unjw_same_file(const char *a, const char *b);

/* The engine side of the finisher, called with inst_upg_lock held. */
int inst_unj_fin_supported(void);
void inst_unj_remove_fin_node(void);
int inst_unj_fin(UNJW *w, UNJ *j);

#endif
