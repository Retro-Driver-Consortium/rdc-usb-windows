/*
 * di_sys.c - the setup engine's calls of XHCIDI.EXE (roadmap-usb4.md task
 * 42-A.1, design record 27 sections 5 and 9), and nothing else. Read, not
 * unit-tested: its proof is the 42-V.1 legs (record 27 section 12).
 *
 * Every routine, structure, field and flag used here is one setupx.h (the
 * Windows 98 SE DDK's inc16\setupx.h) declares, each flag and field cited
 * by its documentation block (record 27 section 2). The way a devnode is
 * taken out of the engine's list and rebuilt with DiCreateDeviceInfo is the
 * DDK's network sample's (src\net\ipnew\ipmodem.cpp); the registry read is
 * that of src\net\ipnew\ipoption.cpp (SURegOpenKey and SURegQueryValueEx
 * on HKEY_LOCAL_MACHINE, no SURegInit). Every action goes through
 * DiCallClassInstaller, with DI_NODI_DEFAULTACTION left clear so the
 * engine's default (DiSelectBestCompatDrv, DiInstallDevice,
 * DiRemoveDevice) runs when the class installer answers ERR_DI_DO_DEFAULT
 * or there is none. Never DI_FORCECOPY; DI_DONOTCALLCONFIGMG only for a
 * Windows 95 install job whose FLAGS line says nocm (record 0057), and
 * DI_NOFILECOPY only for a job whose FLAGS line says nocopy (record 27
 * decision H4, task 45.38); never a registry write. The one call outside
 * SETUPX is pciread's read of a PCI class through the configuration
 * manager (design record 0057, question 1333; di_cm_call6).
 *
 * Runs once per start, on the one thread a Win16 task has. The engine's
 * dialogs are its own, owned by the hwnd the installer passed.
 */

#include <windows.h>
#include <setupx.h>
#include "rdcu_di_sys.h"
#include "../rdcu_inst_regstr.h"

#define DI_ENUM_MAX 32

/*
 * The SUReg routines return the kernel's registry codes ("use just like
 * those in kernel", setupx.h), 0 for success: ERROR_SUCCESS, which the
 * 98 windows.h defines only below WINVER 0x0400 and winerror.h otherwise.
 */
#define DI_REG_OK 0L

/*
 * One line to the result file, as soon as it is formatted (record 27
 * section 4.2: written in order, the END line last). _lwrite goes straight
 * to MS-DOS's write, which the installer's own handle to the same file sees
 * at once on these systems; a short write marks the run bad, and the exit
 * code says so.
 */
void di_emit(DI_RUN *run, const char *line)
{
    UINT len = (UINT)lstrlen(line);
    if (run->file == HFILE_ERROR) {
        run->bad = 1;
        return;
    }
    if (_lwrite(run->file, line, len) != len) {
        run->bad = 1;
    }
}

static void di_call(DI_RUN *run, const char *routine, const char *arg,
                    RETERR err)
{
    di_emit(run, di_out_call(&run->out, routine, arg, (unsigned)err));
}

/*
 * The end of a job at a call that did not return OK: ERR_DI_USER_CANCEL,
 * from whichever call a Windows dialog was closed in, is cancelled
 * (section 5.4); anything else failed, with an ERROR line first.
 */
static void di_fail(DI_RUN *run, RETERR err)
{
    if (err == ERR_DI_USER_CANCEL) {
        di_emit(run, di_out_result(&run->out, DI_V_CANCELLED, (unsigned)err));
        return;
    }
    di_emit(run, di_out_error(&run->out, di_err_name((unsigned)err),
                              (unsigned)err));
    di_emit(run, di_out_result(&run->out, DI_V_FAILED, (unsigned)err));
}

static void di_fail_self(DI_RUN *run, const char *name)
{
    di_emit(run, di_out_error(&run->out, name, 0));
    di_emit(run, di_out_result_text(&run->out, DI_V_FAILED, name));
}

/*
 * The devnode's entry in the engine's list of an enumerator's devices
 * (record 27 section 5.1, DIGCF_PRESENT | DIGCF_ALLCLASSES for an install;
 * section 9, DIGCF_ALLCLASSES alone for a removal, so an entry that is not
 * present is found by its registry entry): the one whose szRegSubkey is
 * Enum\<device id>, compared without case.
 */
static LPDEVICE_INFO di_find(LPDEVICE_INFO list, const char *devid)
{
    LPDEVICE_INFO e;
    for (e = list; e != NULL; e = e->lpNextDi) {
        if (di_subkey_matches(e->szRegSubkey, devid)) {
            return e;
        }
    }
    return NULL;
}

static RETERR di_list(DI_RUN *run, const DI_CMD *cmd, HWND hwnd,
                      int present, LPLPDEVICE_INFO list)
{
    char enumerator[DI_ENUM_MAX];
    RETERR err;
    *list = NULL;
    if (!di_enumerator(cmd->devid, enumerator, sizeof enumerator)) {
        return ERR_DI_INVALID_DEVICE_ID;
    }
    err = DiGetClassDevsEx(list, NULL, enumerator, hwnd,
                           present ? (DIGCF_PRESENT | DIGCF_ALLCLASSES)
                                   : DIGCF_ALLCLASSES);
    di_call(run, "DiGetClassDevsEx",
            present ? "DIGCF_PRESENT|DIGCF_ALLCLASSES" : "DIGCF_ALLCLASSES",
            err);
    return err;
}

/*
 * The ids the devnode's Enum key carries, for a no-match (record 27 section
 * 5.2: the disagreement with the installer's own match is reported, with
 * the ids the helper read). Read, never written.
 */
static void di_ids(DI_RUN *run, LPDEVICE_INFO lpdi)
{
    static const char *const names[2] = { "HardwareID", "CompatibleIDs" };
    HKEY hk;
    int i;
    if (SURegOpenKey(lpdi->hRegKey, lpdi->szRegSubkey, &hk) != DI_REG_OK) {
        di_emit(run, di_out_ids(&run->out, "unreadable", ""));
        return;
    }
    for (i = 0; i < 2; i++) {
        static char value[512];
        DWORD size = sizeof value;
        value[0] = '\0';
        if (SURegQueryValueEx(hk, names[i], NULL, NULL, value, &size) !=
            DI_REG_OK || !inst_reg_terminate(value, size, sizeof value)) {
            value[0] = '\0';
        }
        di_emit(run, di_out_ids(&run->out, names[i], value));
    }
    SURegCloseKey(hk);
}

/*
 * Record 27 section 5: the devnode found among the present devices, its
 * DEVICE_INFO rebuilt with the INF's class, the compatible list built from
 * this INF alone, the choice left to the class installer, the copy source
 * pointed at the INF's directory for the install and put back after.
 */
void di_sys_install(DI_RUN *run, const DI_CMD *cmd, HWND hwnd)
{
    static char cls[MAX_CLASS_NAME_LEN];
    static char infname[DI_PATH_MAX + 1];
    static char dir[MAX_PATH_LEN];
    static char oldpath[MAX_PATH_LEN];
    LPDEVICE_INFO list = NULL;
    LPDEVICE_INFO lpdi = NULL;
    LPDEVICE_INFO e;
    LPDRIVER_NODE dn;
    ATOM atom = 0;
    int ldd_saved = 0;
    int classRoute = 0;
    unsigned long flags;
    RETERR err;

    err = di_list(run, cmd, hwnd, 1, &list);
    if (err != OK) {
        di_fail(run, err);
        goto cleanup;
    }
    e = di_find(list, cmd->devid);
    di_emit(run, di_out_found(&run->out, e != NULL));
    if (e == NULL) {
        di_emit(run, di_out_result(&run->out, DI_V_NOT_PRESENT, 0));
        goto cleanup;
    }

    /*
     * The INF's class, not the devnode's (section 5.1): a devnode with no
     * driver yet has its enumerator's class, often none or Unknown, and the
     * network sample passes the class of what it installs (ipndi.cpp).
     */
    cls[0] = '\0';
    err = DiGetINFClass((LPSTR)cmd->inf, INFTYPE_TEXT, cls, sizeof cls);
    di_call(run, "DiGetINFClass", cls[0] != '\0' ? cls : "-", err);
    if (err != OK) {
        di_fail(run, err);
        goto cleanup;
    }
    err = DiCreateDeviceInfo(&lpdi, e->szDescription, e->dnDevnode,
                             e->hRegKey, e->szRegSubkey, cls, hwnd);
    di_call(run, "DiCreateDeviceInfo", NULL, err);
    if (err != OK) {
        lpdi = NULL;
        di_fail(run, err);
        goto cleanup;
    }
    DiDestroyDeviceInfoList(list);
    list = NULL;

    /*
     * DI_ENUMSINGLEINF: "Set if DiBuildCompatDrvList and DiBuildClassDrvList
     * should only search the INF file specified by atDriverPath" (the
     * DEVICE_INFO block), so no other INF's driver is chosen.
     * DI_QUIETINSTALL with the quiet flag: "Set if device install API should
     * be as silent as possible using default choices wherever possible".
     */
    atom = GlobalAddAtom(cmd->inf);
    if (atom == 0) {
        di_fail_self(run, DI_SELF_NOATOM);
        goto cleanup;
    }
    lpdi->atDriverPath = atom;
    lpdi->hwndParent = hwnd;
    lpdi->Flags |= DI_ENUMSINGLEINF;
    if (cmd->flags & DI_FLAG_QUIET) {
        lpdi->Flags |= DI_QUIETINSTALL;
    }
    /*
     * DI_NOFILECOPY: "Set if DiInstallDevice should skip file copying"
     * (the DEVICE_INFO block). The installer asks for it for a later
     * controller of an INF a controller's job of the same run installed
     * (record 27 section 6, task 45.38): its files are in place, and
     * setupx, one instance for every process, otherwise looks for them a
     * second time at the Windows source and asks for the driver's disk.
     */
    if (cmd->flags & DI_FLAG_NOCOPY) {
        lpdi->Flags |= DI_NOFILECOPY;
    }

    err = DiBuildCompatDrvList(lpdi);
    di_call(run, "DiBuildCompatDrvList", NULL, err);
    if (err != OK) {
        di_fail(run, err);
        goto cleanup;
    }
    if (lpdi->lpCompatDrvList == NULL && cmd->classid[0] != '\0' &&
        run->win95) {
        /*
         * Design record 0257: the class route. Windows 95's PCI enumerator
         * gives a USB controller its vendor and device ids and PCI\CC_0C03
         * alone, which no class-code model of the INF matches; the
         * installer, having read the controller's programming interface
         * (pciread), names the model of its type in the CLASSID line. The
         * class list of this INF alone (DI_ENUMSINGLEINF holds for
         * DiBuildClassDrvList too, the DEVICE_INFO block) is built and the
         * node whose hardware id is that model's taken; the rest of the
         * install is the compatible route's. Windows 95 alone: on 98 and
         * ME the line is not acted on, and an empty list stays no-match.
         */
        err = DiBuildClassDrvList(lpdi);
        di_call(run, "DiBuildClassDrvList", cmd->classid, err);
        if (err != OK) {
            di_fail(run, err);
            goto cleanup;
        }
        for (dn = lpdi->lpClassDrvList; dn != NULL; dn = dn->lpNextDN) {
            infname[0] = '\0';
            GlobalGetAtomName(dn->atInfFileName, infname, sizeof infname);
            if (di_class_node(cmd->classid, dn->lpszHardwareID, infname,
                              cmd->inf)) {
                break;
            }
        }
        if (dn == NULL) {
            di_ids(run, lpdi);
            di_emit(run, di_out_result(&run->out, DI_V_NO_MATCH, 0));
            goto cleanup;
        }
        lpdi->lpSelectedDriver = dn;
        classRoute = 1;
    } else if (lpdi->lpCompatDrvList == NULL) {
        di_ids(run, lpdi);
        di_emit(run, di_out_result(&run->out, DI_V_NO_MATCH, 0));
        goto cleanup;
    }

    /*
     * Windows 95's setupx.h (its DDK's inc16\setupx.h) defines no
     * DIF_SELECTBESTCOMPATDRV (0x0017 first appears in the 98 DDK's): it is
     * not sent there, and the node is chosen as below, as if the
     * dispatcher had answered ERR_DI_DO_DEFAULT (design record 0057, step
     * 5; question 1332). An explicit section selects directly from
     * DiBuildCompatDrvList on either system. No match ends the job before
     * the selected driver is read or the class installer is called.
     */
    if (classRoute) {
        err = OK;
    } else if (cmd->section[0] != '\0') {
        LPDRIVER_NODE node;

        for (node = lpdi->lpCompatDrvList; node != NULL; node = node->lpNextDN) {
            if (di_section_match(cmd->section, node->lpszSectionName)) {
                infname[0] = '\0';
                GlobalGetAtomName(node->atInfFileName, infname, sizeof infname);
                if (di_same_inf(infname, cmd->inf)) {
                    break;
                }
            }
        }
        if (node == NULL) {
            di_ids(run, lpdi);
            di_emit(run, di_out_result(&run->out, DI_V_NO_MATCH, 0));
            goto cleanup;
        }
        lpdi->lpSelectedDriver = node;
        err = OK;
    } else if (run->win95) {
        err = ERR_DI_DO_DEFAULT;
    } else {
        err = DiCallClassInstaller(DIF_SELECTBESTCOMPATDRV, lpdi);
        di_call(run, "DiCallClassInstaller", "DIF_SELECTBESTCOMPATDRV", err);
    }
    /*
     * On 98 SE the dispatcher answers ERR_DI_DO_DEFAULT for this function
     * with DI_NODI_DEFAULTACTION clear, and selects nothing (the smoke run,
     * record 27 section 5.2): it performs no default of its
     * own for DIF_SELECTBESTCOMPATDRV. The helper then takes the node of
     * the best rank (the lowest number; "Ranks go from 0 to n, where 0 is
     * the most compatible", the DRIVER_NODE block), the first of equals, as
     * the DDK's network sample selects from lpCompatDrvList itself.
     */
    if (err == ERR_DI_DO_DEFAULT) {
        LPDRIVER_NODE best = NULL;
        LPDRIVER_NODE node;
        for (node = lpdi->lpCompatDrvList; node != NULL; node = node->lpNextDN) {
            if (best == NULL || node->Rank < best->Rank) {
                best = node;
            }
        }
        lpdi->lpSelectedDriver = best;
        di_emit(run, di_out_default(&run->out, "DIF_SELECTBESTCOMPATDRV"));
        err = OK;
    }
    if (err != OK) {
        di_fail(run, err);
        goto cleanup;
    }
    dn = lpdi->lpSelectedDriver;
    if (dn == NULL) {
        di_fail_self(run, DI_SELF_NOSELECT);
        goto cleanup;
    }
    infname[0] = '\0';
    GlobalGetAtomName(dn->atInfFileName, infname, sizeof infname);
    /*
     * DriverDate is the last but two field of the 98 DDK's DRIVER_NODE,
     * which Windows 95's ends before (its lpszCompatIDs is the last): not
     * read there, the line's date written as none.
     */
    di_emit(run, di_out_driver(&run->out, infname,
                               dn->lpszSectionName != NULL ? dn->lpszSectionName : "",
                               dn->lpszDescription != NULL ? dn->lpszDescription : "",
                               dn->Rank, run->win95 ? 0U : dn->DriverDate));
    /*
     * The node's own flags, DNF_OLDDRIVER and DNF_CURRENT_DRIVER among them
     * (the DRIVER_NODE block). The helper installs the chosen node whatever
     * they say: an install, an update or, with force, a reinstall is the
     * installer's decision (record 23 section 5.4), and whether the engine
     * itself declines a same-version install (ERR_DI_DONT_INSTALL) is the
     * legs' reading (record 27 section 5.2).
     */
    di_emit(run, di_out_node(&run->out, dn->Flags,
                             (cmd->flags & DI_FLAG_FORCE) != 0));
    if (!di_same_inf(infname, cmd->inf)) {
        di_fail_self(run, DI_SELF_OTHERINF);
        goto cleanup;
    }

    /*
     * LDID_SRCPATH, the "source of installation" (setupx.h's logical disk
     * ids), set to the INF's directory for the install and restored after
     * (section 5.3); a path that cannot be saved is not changed.
     */
    if (di_inf_dir(cmd->inf, dir, sizeof dir)) {
        oldpath[0] = '\0';
        err = CtlGetLddPath(LDID_SRCPATH, oldpath);
        di_call(run, "CtlGetLddPath", oldpath[0] != '\0' ? oldpath : "-", err);
        if (err == OK) {
            err = CtlSetLddPath(LDID_SRCPATH, dir);
            di_call(run, "CtlSetLddPath", dir, err);
            ldd_saved = 1;
        }
    }

    /*
     * Both the Windows 95 and 98 SE DDK inc16\setupx.h define
     * DI_DONOTCALLCONFIGMG (0x00020000) and DI_NEEDREBOOT (0x00000100).
     * The installer asks for it on Windows 95 for a controller that
     * already has a driver: without it, DiInstallDevice stops, removes and
     * re-adds the PCI devnode, and Windows 95 then gives the function a
     * new memory range, which can lie inside system memory
     * (record 0057). The new driver takes over at the
     * restart DI_NEEDREBOOT asks for, from the firmware's range.
     */
    if (cmd->flags & DI_FLAG_NOCM) {
        lpdi->Flags |= DI_DONOTCALLCONFIGMG | DI_NEEDREBOOT;
    }

    err = DiCallClassInstaller(DIF_INSTALLDEVICE, lpdi);
    di_call(run, "DiCallClassInstaller", "DIF_INSTALLDEVICE", err);
    flags = (unsigned long)lpdi->Flags;
    di_emit(run, di_out_flags(&run->out, flags));
    if (ldd_saved) {
        RETERR back = CtlSetLddPath(LDID_SRCPATH, oldpath);
        di_call(run, "CtlSetLddPath", oldpath[0] != '\0' ? oldpath : "-", back);
    }
    if (err != OK && err != ERR_DI_USER_CANCEL) {
        di_fail(run, err);
    } else {
        di_emit(run, di_out_result(&run->out,
                                   di_verdict(DI_JOB_INSTALL, (unsigned)err, flags),
                                   (unsigned)err));
    }

cleanup:
    if (lpdi != NULL) {
        DiDestroyDeviceInfoList(lpdi);
    }
    if (list != NULL) {
        DiDestroyDeviceInfoList(list);
    }
    if (atom != 0) {
        GlobalDeleteAtom(atom);
    }
}

/*
 * Record 27 section 9.1 (design record 23 revision 67): removestale's
 * conditions read again in the helper. First, here, everything that reads
 * the registry or writes a trace line: no dnDevnode in the entry found
 * ("If set, this contains the address of the DevNode associated with the
 * device", setupx.h), its Enum entry's Driver value read and of 98's form,
 * and the driver key it names not there: it does not open, and its class
 * key's subkeys, enumerated to their end (ERROR_NO_MORE_ITEMS), do not hold
 * its name (SURegOpenKey answered 1011, not 2, for a missing key on 98 SE,
 * so its code proves nothing). Then di_sys_remove reads presence again as
 * the last act before DIF_REMOVE. Read, never written.
 */
static int di_key_listed(DI_RUN *run, const char *driver)
{
    static char parent[DI_PATH_MAX + 1];
    static char name[64];
    const char *child = di_class_child(driver);
    DWORD rc;
    DWORD i;
    HKEY hk;
    int r = -1;

    if (child == NULL || !di_class_parent(parent, sizeof parent, driver)) {
        return -1;
    }
    rc = SURegOpenKey(HKEY_LOCAL_MACHINE, parent, &hk);
    if (rc != DI_REG_OK) {
        di_call(run, "SURegOpenKey", parent, (RETERR)rc);
        return -1;
    }
    for (i = 0; i < 10000UL; i++) {
        name[0] = '\0';
        rc = SURegEnumKey(hk, i, name, sizeof name);
        if (rc != DI_REG_OK) {
            r = di_listed(child, NULL, (unsigned long)rc);
            break;
        }
        name[sizeof name - 1] = '\0';
        if (di_listed(child, name, 0UL) > 0) {
            r = 1;
            break;
        }
    }
    SURegCloseKey(hk);
    /* The code the enumeration ended on; 0 when it met the name, 65535
     * when it stopped after 10000 names with no end (kept as not known). */
    di_call(run, "SURegEnumKey", child,
            (RETERR)(r == 1 ? 0 : i >= 10000UL ? 65535U : rc));
    return r;
}

static const char *di_stale_why(DI_RUN *run, const DI_CMD *cmd,
                                unsigned long devnode)
{
    static char path[DI_PATH_MAX + 1];
    static char driver[64];
    int driverRead = 0;
    int keyState = -1;
    DWORD rc;
    DWORD cb;
    DWORD type;
    HKEY hk;

    driver[0] = '\0';
    if (di_enum_path(path, sizeof path, cmd->devid) &&
        SURegOpenKey(HKEY_LOCAL_MACHINE, path, &hk) == DI_REG_OK) {
        /* A string, read whole and terminated, or no Driver value at all
         * (kept, "driver"): another type, an over-long value or bytes
         * after a NUL are no value of 98's form. */
        cb = sizeof driver;
        type = 0;
        if (SURegQueryValueEx(hk, "Driver", NULL, &type, driver, &cb) ==
                DI_REG_OK &&
            di_driver_text((unsigned long)type, driver, (unsigned long)cb,
                           sizeof driver)) {
            driverRead = 1;
        } else {
            driver[0] = '\0';
        }
        SURegCloseKey(hk);
    }
    if (driverRead && di_driver_value_ok(driver) &&
        di_class_path(path, sizeof path, driver)) {
        rc = SURegOpenKey(HKEY_LOCAL_MACHINE, path, &hk);
        di_call(run, "SURegOpenKey", driver, (RETERR)rc);
        if (rc == DI_REG_OK) {
            SURegCloseKey(hk);
            keyState = 1;
        } else {
            keyState = di_key_listed(run, driver);
        }
    }
    return di_stale_check(cmd->devid, devnode, driverRead, driver,
                          keyState);
}

/*
 * Record 27 section 9: the entry found among every entry of the enumerator,
 * present or not, rebuilt with its own class (there is no INF), and removed
 * globally through the class installer, the engine's DiRemoveDevice the
 * default. REMOVEDEVICE_PARAMS is attached through lpClassInstallParams
 * with DI_CLASSINSTALLPARAMS ("Set if the lpClassInstallParams field points
 * to a class install parameter block") and detached again before the
 * DEVICE_INFO is destroyed, since it lives on this stack.
 */
void di_sys_remove(DI_RUN *run, const DI_CMD *cmd, HWND hwnd)
{
    REMOVEDEVICE_PARAMS rdp;
    LPDEVICE_INFO list = NULL;
    LPDEVICE_INFO lpdi = NULL;
    LPDEVICE_INFO e;
    LPDEVICE_INFO present = NULL;
    char enumerator[DI_ENUM_MAX];
    const char *kept = NULL;
    unsigned long flags;
    unsigned long devnode;
    RETERR err;
    RETERR presentErr = OK;
    int found;

    err = di_list(run, cmd, hwnd, 0, &list);
    if (err != OK) {
        di_fail(run, err);
        goto cleanup;
    }
    e = di_find(list, cmd->devid);
    di_emit(run, di_out_found(&run->out, e != NULL));
    if (e == NULL) {
        di_emit(run, di_out_result(&run->out, DI_V_NOT_FOUND, 0));
        goto cleanup;
    }
    devnode = (unsigned long)e->dnDevnode;
    err = DiCreateDeviceInfo(&lpdi, e->szDescription, e->dnDevnode,
                             e->hRegKey, e->szRegSubkey,
                             e->szClassName[0] != '\0' ? e->szClassName : NULL,
                             hwnd);
    di_call(run, "DiCreateDeviceInfo",
            e->szClassName[0] != '\0' ? e->szClassName : "-", err);
    if (err != OK) {
        lpdi = NULL;
        di_fail(run, err);
        goto cleanup;
    }
    DiDestroyDeviceInfoList(list);
    list = NULL;

    if (cmd->job == DI_JOB_REMOVESTALE) {
        /* Every registry read and trace line first (record 27 9.1). */
        kept = di_stale_why(run, cmd, devnode);
        if (kept == NULL &&
            !di_enumerator(cmd->devid, enumerator, sizeof enumerator)) {
            kept = DI_KEPT_LIST;
        }
        if (kept != NULL) {
            di_emit(run, di_out_result_text(&run->out, DI_V_KEPT, kept));
            goto cleanup;
        }
    }

    rdp.cbSize = sizeof rdp;
    rdp.dwFlags = DI_REMOVEDEVICE_GLOBAL;
    rdp.dwConfigID = 0;
    lpdi->hwndParent = hwnd;
    lpdi->lpClassInstallParams = (LPARAM)(LPREMOVEDEVICE_PARAMS)&rdp;
    lpdi->Flags |= DI_CLASSINSTALLPARAMS;

    if (cmd->job == DI_JOB_REMOVESTALE) {
        /* The last act before DIF_REMOVE: presence read again, with no
         * registry call and no trace line between it and the dispatch;
         * the listing's own line is written after. This narrows the
         * window; neither call locks the configuration manager. */
        presentErr = DiGetClassDevsEx(&present, NULL, enumerator, hwnd,
                                      DIGCF_PRESENT | DIGCF_ALLCLASSES);
        found = presentErr != OK ? -1 :
                di_find(present, cmd->devid) != NULL ? 1 : 0;
        kept = di_stale_final(found);
        if (kept == NULL) {
            err = DiCallClassInstaller(DIF_REMOVE, lpdi);
        }
        if (present != NULL) {
            DiDestroyDeviceInfoList(present);
        }
        di_call(run, "DiGetClassDevsEx", "DIGCF_PRESENT|DIGCF_ALLCLASSES",
                presentErr);
        if (kept != NULL) {
            lpdi->Flags &= ~DI_CLASSINSTALLPARAMS;
            lpdi->lpClassInstallParams = 0;
            di_emit(run, di_out_result_text(&run->out, DI_V_KEPT, kept));
            goto cleanup;
        }
    } else {
        err = DiCallClassInstaller(DIF_REMOVE, lpdi);
    }
    di_call(run, "DiCallClassInstaller", "DIF_REMOVE", err);
    flags = (unsigned long)lpdi->Flags;
    di_emit(run, di_out_flags(&run->out, flags));
    lpdi->Flags &= ~DI_CLASSINSTALLPARAMS;
    lpdi->lpClassInstallParams = 0;
    if (err != OK && err != ERR_DI_USER_CANCEL) {
        di_fail(run, err);
    } else {
        di_emit(run, di_out_result(&run->out,
                                   di_verdict(DI_JOB_REMOVE, (unsigned)err, flags),
                                   (unsigned)err));
    }

cleanup:
    if (lpdi != NULL) {
        DiDestroyDeviceInfoList(lpdi);
    }
    if (list != NULL) {
        DiDestroyDeviceInfoList(list);
    }
}

/*
 * The configuration manager's entry point for a Windows program, as the
 * Windows 95 DDK's INC32\CONFIGMG.H gets it for Not_VxD
 * (CM_Get_Entry_Point): INT 2Fh, AX 1684h, with BX the VxD's id (33h,
 * CONFIGMG) and ES:DI 0 going in; ES:DI the entry point coming out, 0 for
 * none. Unlike that header's stubs, which answer CR_SUCCESS where there is
 * no entry point, a 0 here fails the read.
 */
static DWORD di_cm_entry(void)
{
    WORD entryOff = 0;
    WORD entrySeg = 0;
    /* BX: 33h, CONFIGMG's VxD id (DI_CM_DEVICE_ID). */
    _asm {
        push es
        push di
        push bx
        xor di, di
        mov es, di
        mov ax, 1684h
        mov bx, 33h
        int 2Fh
        mov entryOff, di
        mov entrySeg, es
        pop bx
        pop di
        pop es
    }
    return ((DWORD)entrySeg << 16) | (DWORD)entryOff;
}

/*
 * One configuration manager service of six double-word parameters, called
 * as the DDK's MAKE_CM_HEADER for Not_VxD calls it: the service's ordinal
 * in AX, a far call to the entry point, the CONFIGRET back in AX. That
 * stub is a near _cdecl function whose parameters lie at SS:[BP+4] above
 * its saved BP and near return address when it calls; the frame is built
 * here by hand in the same shape (the six parameters pushed last to first,
 * a word for the near return, a word for the saved BP, BP pointed at it),
 * so that it does not rest on this compiler's frame. The registers the
 * header says a service may change (and the rest this code holds) are
 * saved around it.
 */
static WORD di_cm_call6(DWORD entry, WORD service, DWORD p1, DWORD p2,
                        DWORD p3, DWORD p4, DWORD p5, DWORD p6)
{
    WORD answer = 0xFFFFU;
    _asm {
        push ds
        push es
        push si
        push di
        push bx
        push cx
        push dx
        push bp
        push word ptr entry+2
        push word ptr entry
        push word ptr p6+2
        push word ptr p6
        push word ptr p5+2
        push word ptr p5
        push word ptr p4+2
        push word ptr p4
        push word ptr p3+2
        push word ptr p3
        push word ptr p2+2
        push word ptr p2
        push word ptr p1+2
        push word ptr p1
        push ax
        push bp
        mov ax, service
        mov bp, sp
        call dword ptr [bp+28]
        mov sp, bp
        add sp, 32
        pop bp
        mov answer, ax
        pop dx
        pop cx
        pop bx
        pop di
        pop si
        pop es
        pop ds
    }
    return answer;
}

/*
 * pciread (design record 0057, question 1333): the devnode found among the
 * present devices as the install job finds it (DIGCF_PRESENT |
 * DIGCF_ALLCLASSES, Enum\<device id>), its dnDevnode handed to CONFIGMG's
 * Call_Enumerator_Function with PCI_ENUM_FUNC_GET_DEVICE_INFO, the offset
 * 08h and a buffer of four bytes; the double word read written as a CONFIG
 * line. Read only: no SETUPX call changes anything, and the function read
 * is the get, never PCI_ENUM_FUNC_SET_DEVICE_INFO.
 */
void di_sys_pciread(DI_RUN *run, const DI_CMD *cmd, HWND hwnd)
{
    static BYTE buf[4];
    LPDEVICE_INFO list = NULL;
    LPDEVICE_INFO e;
    DWORD entry;
    DWORD value;
    WORD cr;
    RETERR err;

    err = di_list(run, cmd, hwnd, 1, &list);
    if (err != OK) {
        di_fail(run, err);
        goto cleanup;
    }
    e = di_find(list, cmd->devid);
    di_emit(run, di_out_found(&run->out, e != NULL));
    if (e == NULL || e->dnDevnode == 0) {
        di_emit(run, di_out_result(&run->out, DI_V_NOT_PRESENT, 0));
        goto cleanup;
    }
    entry = di_cm_entry();
    if (entry == 0) {
        di_fail_self(run, DI_SELF_NOCONFIGMG);
        goto cleanup;
    }
    buf[0] = 0;
    buf[1] = 0;
    buf[2] = 0;
    buf[3] = 0;
    cr = di_cm_call6(entry, DI_CM_SVC_CALL_ENUM_FN,
                     (DWORD)e->dnDevnode, DI_PCI_ENUM_GET_INFO,
                     DI_PCI_CONFIG_OFFSET, (DWORD)(void FAR *)buf,
                     DI_PCI_CONFIG_BYTES, 0UL);
    di_call(run, "CM_Call_Enumerator_Function", "PCI_ENUM_FUNC_GET_DEVICE_INFO",
            (RETERR)cr);
    if (cr != 0) {
        di_emit(run, di_out_error(&run->out, "CR", (unsigned)cr));
        di_fail_self(run, DI_SELF_CMFAILED);
        goto cleanup;
    }
    value = (DWORD)buf[0] | ((DWORD)buf[1] << 8) | ((DWORD)buf[2] << 16) |
            ((DWORD)buf[3] << 24);
    di_emit(run, di_out_config(&run->out, DI_PCI_CONFIG_OFFSET,
                               (unsigned long)value));
    di_emit(run, di_out_result_text(&run->out, DI_V_READ, NULL));

cleanup:
    if (list != NULL) {
        DiDestroyDeviceInfoList(list);
    }
}

/*
 * HKLM\Software\Microsoft\Windows\CurrentVersion's VersionNumber, the
 * build string Windows 98 SE and ME keep there (4.10.2222, 4.90.3000), and
 * Windows 95 (4.00.950, 4.00.1111; di_system_supported).
 */
int di_sys_version_number(char *out, unsigned size)
{
    HKEY hk;
    DWORD cb = (DWORD)size;
    DWORD rc;
    out[0] = '\0';
    if (SURegOpenKey(HKEY_LOCAL_MACHINE,
                     "Software\\Microsoft\\Windows\\CurrentVersion",
                     &hk) != DI_REG_OK) {
        return 0;
    }
    rc = SURegQueryValueEx(hk, "VersionNumber", NULL, NULL, out, &cb);
    SURegCloseKey(hk);
    if (rc != DI_REG_OK || !inst_reg_terminate(out, cb, size)) {
        out[0] = '\0';
        return 0;
    }
    return 1;
}
