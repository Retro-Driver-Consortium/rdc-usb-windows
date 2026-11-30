/* rdcu_inst_leftw.h - the system half of the removal of what an
 * uninstalled xHCI98 leaves behind (design record 0051; task 11.18): the
 * LEFT_IO of rdcu_inst_left.h on Windows, in rdcu_inst_leftw.c. The
 * engine fills one with inst_leftw_io and hands it to inst_left_plan and
 * inst_left_run. */

#ifndef RDCU_INST_LEFTW_H
#define RDCU_INST_LEFTW_H

#include "rdcu_inst_left.h"

/* Fills io for the system this program runs on; log takes each line the
 * plan and the run write (may be NULL). 1 filled; 0 the Windows folder
 * not read (nothing can then be planned). */
int inst_leftw_io(LEFT_IO *io, void (*log)(const char *line));

/* 1 when a change of the system was made through it since inst_leftw_io,
 * a whole removal or part of one (a .PNF deleted before its INF was not,
 * a read-only attribute cleared before a file was not deleted). */
int inst_leftw_changed(void);

#endif
