/* rdcu_inst_safew.h - the half of rdcu_inst_safe.h that asks Windows: the
 * system's libraries and programs by their full paths, and the uninstall's
 * private folder and copy (design record 0002, section 9.2: adopted for
 * the work, open to the maintainers). This project's own, outside the
 * arrival plan. Every routine Windows NT alone has is looked up at run
 * time, as the arrived engine does, so 98 SE's and ME's system libraries
 * are never asked for them. */

#ifndef RDCU_INST_SAFEW_H
#define RDCU_INST_SAFEW_H

#include <windows.h>

/* <system directory>\name, or <Windows directory>\name. 0 when it does
 * not fit or the directory cannot be read. */
int inst_sys_path(char *out, size_t cap, const char *name);
int inst_win_path(char *out, size_t cap, const char *name);

/* A library of the system's, by its full path in the system directory,
 * the libraries it needs looked for beside it before anywhere else
 * (LOAD_WITH_ALTERED_SEARCH_PATH), never in this program's own folder or
 * the current one. NULL as LoadLibrary gives it. */
HMODULE inst_sys_load(const char *name);

/* A program of the system's started by its full path, given as the
 * program to start and quoted as the command line's first word: the system
 * directory's copy, else the Windows directory's (98 SE and ME keep
 * CONTROL.EXE there). args may be NULL. 1 started, pi filled; 0 not, with
 * the last error set. */
int inst_sys_start(const char *exe, const char *args,
                   PROCESS_INFORMATION *pi);

/* The system directory a program to be started is to come from, as this
 * program reaches it (start) and as that program itself will see it
 * (seen): under WOW64, where %windir%\Sysnative is there (Vista and
 * later), the native one (start <windir>\Sysnative, seen
 * <windir>\System32); else the system directory for both. 1 filled. */
int inst_native_sys_dirs(char *start, size_t scap, char *seen, size_t vcap);

/* A new folder under parent, made for this run alone, its name of the
 * form inst_undir_leaf gives and never one already there. On NT (nt 1) its
 * access list gives Administrators and SYSTEM alone full access, none to
 * anyone else, the Administrators its owner and nothing inherited; it is
 * then opened, so that it cannot be renamed, moved or deleted while held,
 * and checked through that handle to be no reparse point and to have the
 * owner it was made with. *held is that handle (INVALID_HANDLE_VALUE on 98
 * SE and ME, which have neither access lists nor such handles). 0 made,
 * out its path; else a Win32 error, nothing left. */
DWORD inst_priv_dir(const char *parent, int nt, char *out, size_t cap,
                    HANDLE *held);

/* from copied into to, a new file (one already there is never written),
 * with the folder's security on NT. On NT (hold 1) the copy is then opened
 * for reading with others allowed only to read, compared byte for byte
 * with from through that handle, and *held keeps it so, unchangeable,
 * until it is closed: that is, until the copy has been started. 0 done;
 * else a Win32 error and what is at to deleted, also where what was read
 * back differs (ERROR_INVALID_DATA): to is in the caller's own folder,
 * made for this run (inst_priv_dir), which would otherwise keep a file
 * only Administrators and SYSTEM can reach (design record 0002, section
 * 9.2). A file already at to when the copy began is not touched. */
DWORD inst_priv_copy(const char *from, const char *to, int nt, int hold,
                     HANDLE *held);

#endif
