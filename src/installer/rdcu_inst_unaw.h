/* rdcu_inst_unaw.h - the half of rdcu_inst_una.h that drives the engine:
 * the run of the window's unattended mode and of the script installer
 * (design record 0002, section 9.3: adopted for the work, open to the
 * maintainers). This project's own, outside the arrival plan. Include
 * <windows.h> first. */

#ifndef RDCU_INST_UNAW_H
#define RDCU_INST_UNAW_H

/* The console's order with the options inst_una_opts set, after the front
 * end has called inst_eng_init (as a console: window 0) and
 * inst_eng_parse: the reading, then the uninstall's routing and the
 * uninstall, or the Thunderbolt question, the plan, the values, the folder
 * and the run. Returns the run's exit code, inst_eng_end's. */
int inst_una_run(int argc, char **argv);

/* The 32-bit program under WOW64: the x64 program named x64 from this
 * program's own folder started with this command line's arguments, waited
 * for, and its exit code returned. -1 when this is not WOW64 (or is the
 * x64 program); -2 when it is WOW64 and the x64 program is not there or
 * could not be started. */
int inst_una_wow64_start(const char *x64);

#endif
