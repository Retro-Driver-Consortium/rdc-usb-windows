/*
 * inst_core.h - the pure half of XHCIINST.EXE and XHCIIN64.EXE (design
 * record 23 section 10; roadmap-usb4.md task 40.6).
 *
 * Everything here is a function of its arguments: no Windows header, no
 * registry, no device, no file. The tool links inst_core.c and so does the
 * host suite test\test_inst.c, under /Za, so what the suite checks is what
 * the tool runs. C89.
 */

#ifndef RDCU_INST_CORE_H
#define RDCU_INST_CORE_H

#include "rdcu_scope.h"

#include <stddef.h>
#include "di/rdcu_di_core.h"

typedef unsigned long INST_U32;

/* ---- sizes ---------------------------------------------------------------- */

#define INST_ID_CHARS       208     /* MAX_DEVICE_ID_LEN 200, and a NUL     */
#define INST_LINE_CHARS     1024
#define INST_MAX_IDS        256     /* xhci98.inf's 9x section: 156 (44.55) */
#define INST_NAME_CHARS     64

/* ---- architectures and systems -------------------------------------------- */

#define INST_ARCH_X86       0
#define INST_ARCH_AMD64     1

#define INST_PE_I386        0x014CUL
#define INST_PE_AMD64       0x8664UL

/* The system as the decisions see it. */
typedef struct _INST_ENV {
    int Nt;                 /* 1: Windows 2000 and later; 0: 98 SE, ME  */
    INST_U32 Major;
    INST_U32 Minor;
    int Arch;               /* INST_ARCH_*                              */
    int AnyXhci;            /* a present xHCI controller (PCI\CC_0C0330) */
    int PswController;      /* one of them passes XhciPswGate           */
    int PirqController;     /* one of them passes XhciPirqReviewed (task
                               49.38: the interrupt routing rows)        */
    int CmNhi;              /* a present device xhcicm.inf matches      */
    int AsmHandover;        /* 98 SE and ME: 0 no ASMedia ASM4242 host
                               interface, 1 one whose firmware no record
                               of this start says is a known build, 2
                               every one a known build (record 32
                               section 12.8.11)                         */
    unsigned long Build;    /* Windows build, or 0 if unread           */
} INST_ENV;

#define INST_SERIAL_FOREIGN_IS " from another installation is present; the serial driver was not updated\n"
#define INST_SERIAL_FOREIGN "rdcusrpd.vxd" INST_SERIAL_FOREIGN_IS

/* ---- strings ---------------------------------------------------------------- */

int inst_upper(int c);
int inst_eq(const char *a, const char *b);
int inst_eqn(const char *a, const char *b, size_t n);
int inst_starts(const char *s, const char *prefix);
void inst_copy(char *dst, const char *src, size_t cap);

/* ---- the INF reader (record 23 section 5.2) ---------------------------------- */

/* The first line after "[section]" (compared without case), or NULL. */
const char *inst_inf_section(const char *text, const char *section);

/* The next non-empty logical line of the section p points into, comments
 * (';' outside quotes) removed and the line trimmed, copied to line; the
 * return points past it, or NULL at the section's end or the text's. */
const char *inst_inf_line(const char *p, char *line, size_t cap);

/* key = value. Returns 1 with both trimmed, 0 for a line with no '='. */
int inst_inf_kv(const char *line, char *key, size_t keyCap,
                char *value, size_t valueCap);

/* Field index (0-based) of a comma-separated value, trimmed and unquoted.
 * Returns 1 when the field exists. */
int inst_inf_field(const char *value, int index, char *out, size_t cap);

/* A %token% expanded from [Strings]; text without % is copied. Returns 1
 * when expanded or copied, 0 when the token is not in [Strings]. */
int inst_inf_expand(const char *text, const char *in, char *out, size_t cap);

/* [Version] DriverVer's version field parsed. Returns 1 on success. */
int inst_inf_driverver(const char *text, INST_U32 ver[4]);

/* ---- versions --------------------------------------------------------------- */

/* "a.b.c.d" (1 to 4 fields; missing ones 0). Returns 1 on success. */
int inst_ver_parse(const char *s, INST_U32 ver[4]);
int inst_ver_cmp(const INST_U32 a[4], const INST_U32 b[4]);

/* ---- models sections (record 23 section 5.2) ---------------------------------- */

/* The models section a system reads for one [Manufacturer] value
 * ("Models[,decoration...]"). Windows 2000 (5.0) reads the undecorated
 * name only; XP onward the most specific decoration whose architecture is
 * the system's (or none) and whose version is at most the system's, the
 * undecorated name when none applies. Returns 1. */
int inst_models_section(const char *mfgValue, const INST_ENV *env,
                        char *out, size_t cap);

/* One [Manufacturer] decoration, the whole token: "NT", then "x86" or
 * "amd64" or nothing, then ".major" and ".minor" (each 0 to 255) or less,
 * and nothing after. 1 valid, with its parts; 0 anything else (another
 * architecture, a product-type or suite field, trailing text). Shared by
 * the architecture check and the section choice. */
#define INST_DECO_NONE      0
#define INST_DECO_X86       1
#define INST_DECO_AMD64     2
int inst_decoration_parse(const char *d, int *arch, INST_U32 *major,
                          INST_U32 *minor);

/* The id list of every models section the system reads, from every
 * [Manufacturer] line: each model line's fields from the second on. */
typedef struct _INST_IDLIST {
    int Count;
    int Overflow;
    char Id[INST_MAX_IDS][INST_ID_CHARS];
} INST_IDLIST;

int inst_inf_models(const char *text, const INST_ENV *env, INST_IDLIST *ids);

/* 1 when the INF's [Manufacturer] lines fit the architecture (record 23
 * section 4.2 item 5): x86 - an undecorated or NTx86 section and no
 * NTamd64; amd64 - only NTamd64 decorations. */
int inst_inf_arch_ok(const char *text, int arch);

/* Every file [SourceDisksFiles] (and its decorated forms) names, one by
 * one: the index-th, copied to out. Returns 1 when it exists. */
int inst_inf_source_file(const char *text, int index, char *out, size_t cap);

/* The index-th [SourceDisksFiles] file's path relative to the INF's own
 * directory: the [SourceDisksNames] path of its disk (field 4), its own
 * subdirectory (field 2), then its name, joined with '\'. Returns 1 when it
 * exists, 0 past the last file, -1 for an entry that cannot be used (no
 * name, a path too long, a drive letter): an error, never the list's end.
 * The caller holds the result to the package directory. */
/* Size including NUL (0 on failure); out == NULL only sizes the result. */
size_t inst_9x_inf_media(const char *text, const char *dir, char *out,
                         size_t cap);
int inst_inf_source_path(const char *text, int index, char *out, size_t cap);

/* An HKR,,<name>,flags,value line's value in any section: the INF's default
 * for that value. Returns 1 when found. */
int inst_inf_addreg_default(const char *text, const char *name,
                            INST_U32 *value);

/* 1 when the INF is this project's: its [Version] Provider (expanded) is
 * this project's, "Retro Driver Consortium" (xHCI98's provider is never
 * taken for it), and it installs one of the services rdcuxhci, rdcuas,
 * rdcucm, rdcunet (AddService) or names one of their files as
 * NTMPDriver. */
int inst_inf_is_ours(const char *text);
/* With a service, require an AddService for that service. */
int inst_inf_is_ours_for(const char *text, const char *service);
int inst_inf_older_owned(const char *old, const char *package, const char *service);

/* Whether [Version] names the RDC provider, with string tokens resolved. */
int inst_inf_provider_is_rdc(const char *text);
int inst_inf_rdc_driver(const char *text, const char *name, const char *file);
/* The 9x uninstall sweep also recognizes the storage driver's INFs and the
 * two IOS bridge INFs. */
int inst_inf_is_ours_9x_sweep(const char *text);

/* ---- ids --------------------------------------------------------------------- */

/* 1 when the multi-string (bytes long, double-NUL ended or bounded by
 * bytes) holds id, compared without case. */
int inst_msz_has(const char *msz, size_t bytes, const char *id);

/* Windows 98 SE and ME answer a hardware or compatible id list as one
 * comma-separated string: split it into a multi-string in place (ids hold no
 * comma). cap is the buffer's size; returns the multi-string's length in
 * bytes, the final NUL pair included. */
size_t inst_ids_split(char *buf, size_t cap);

/* A configuration manager's id list answer on 98 SE and ME, longer than
 * the record's array, held whole (record 23 section 5.3.1): it can hold
 * several strings, each perhaps a comma list; every comma in its bytes
 * becomes a NUL, and its length is kept (buf holds two NULs after the
 * bytes). Returns bytes. */
size_t inst_ids_commas(char *buf, size_t bytes);

/* The type a configuration manager's id list answer, read again at its
 * size (record 23 section 5.3.1), may carry: on NT a multi-string only;
 * on 98 SE and ME a string or a multi-string. 1 when type is one. */
int inst_cm_ids_type_ok(int nt, unsigned long type);

/* A device record's id list (record 23 section 5.3.1, roadmap-usb4 task
 * 48.19): its array, or, when the list was longer than the array, the
 * overflow copy (whole, non-NULL); *bytes the chosen list's length. */
const char *inst_ids_pick(const char *arr, size_t arrBytes, const char *whole,
                          size_t wholeBytes, size_t *bytes);

/* 98 SE and ME (record 23 sections 5.3 and 5.3.1): whether a devnode's
 * hardware or compatible id list is read. reg is the registry's answer (1
 * read, 0 absent, -1 unreadable), the authority; haveCm whether the
 * configuration manager was asked, cr its final answer (CR_BUFFER_SMALL
 * when a list too big for the array could not be read again at its
 * size). Absent from the registry, that one answer is unreadable; any
 * other is kept as before, read or no list (the 98 SE root devnode,
 * HTREE\ROOT\0, has no registry list and its configuration manager
 * answer is neither read nor absent). 1 read, 0
 * unreadable. */
int inst_ids9x_ok(int reg, int haveCm, unsigned long cr);

/* A devnode's Driver value names its driver key: a class key name and an
 * instance key name of at most 255 characters each and the separator
 * (record 23 section 5.3.1). The buffer holds the name, its terminator
 * and spare bytes for readers that reserve space. */
#define INST_DRIVER_CHARS       511
#define INST_DRIVER_BYTES       515
/* A driver key path: the longer class root (98 SE's and ME's
 * System\CurrentControlSet\Services\Class, one character longer than
 * NT's), the separator, the value, the terminator. */
#define INST_CLASS_ROOT_NT      "SYSTEM\\CurrentControlSet\\Control\\Class"
#define INST_CLASS_ROOT_9X      "System\\CurrentControlSet\\Services\\Class"
#define INST_DRIVER_PATH_CHARS  (sizeof(INST_CLASS_ROOT_9X "\\") + \
                                 INST_DRIVER_CHARS)

/* The driver key of a devnode, relative to HKLM: the running family's
 * class root (nt) and the Driver value. 1 built; 0, with out "", when
 * driver is empty or longer than INST_DRIVER_CHARS or out cannot hold the
 * path - a path that names no driver key, never to be opened. */
int inst_driver_key_path(char *out, size_t cap, int nt, const char *driver);

/* The first id of the hardware or compatible list that ids holds, or -1. */
int inst_ids_match(const char *hw, size_t hwBytes, const char *compat,
                   size_t compatBytes, const INST_IDLIST *ids);

/* The vendor and device of a PCI id ("PCI\VEN_vvvv&DEV_dddd..."), as
 * (device << 16) | vendor, the dword XhciPswGate takes. 1 on success. */
int inst_pci_vendev(const char *id, INST_U32 *vendorDevice);

/* The bus's own device ids (record 13 sections 10.13.1 and 10.13.8):
 * 1 (USB\RDCUXHCI_ROOT_HUB, _HUB, _HUB30, _COMPOSITE and their &VID_
 * forms), 0 not. 2, xHCI98 2.3.x's XHCI98\..., is not answered: not this
 * package's (design record 0002, section 4.4). */
int inst_bus_id(const char *instanceId);

/* A driver key deleted by hand under an Enum entry that still names it
 * (record 23 sections 5.3 and 6.3, revision 65; run-50 "50.17 (Setup,
 * deleted key)"). INST_MFG_9X is the Mfg string of xhci98.inf, rdcuas.inf
 * and xhcicm.inf, which the setup engine of 98 SE and ME copies into the
 * Enum entry of a device it installs from one of them. */
#define INST_MFG_9X "Retro Driver Consortium"

/* 1 when a Driver value has the system's own form: on 98 SE and ME
 * <class>\NNNN (letters, digits or _, a backslash, four decimal digits),
 * on NT {8-4-4-4-12 hex digits}\NNNN. Only such a value whose key is
 * not found counts as a key that is gone. */
int inst_driver_value_form(int nt, const char *value);

/* 98 SE and ME, a device whose driver key is gone: 1 when its Enum entry
 * proves it this package's - an id only this package's drivers create
 * (inst_bus_id, inst_cm_child_id, inst_uas_unit_id), or an Mfg value
 * (mfg, NULL when the entry has none) of exactly INST_MFG_9X. */
int inst_keygone_ours9x(const char *instanceId, const char *mfg);

/* A line said once per entry in a run that reads the same entries more
 * than once (the 98 SE and ME uninstall walks Enum three times): 1 the
 * first time id is seen, recording it in seen[0..cap-1] (*count of them);
 * 0 when seen before. With the list full it answers 1, so a line is said
 * again rather than lost. */
int inst_once(char (*seen)[INST_ID_CHARS], int *count, int cap,
              const char *id);

/* The plan's row of a device, "    INF <inf>; driver <driver><text>;
 * <action>", into out (cap): on one line when it fits the console's
 * INST_COLUMNS, else with the action on a line of its own under it, as
 * the stale entries' rows are; the words are the same either way. */
void inst_plan_row(char *out, size_t cap, const char *inf,
                   const char *driver, const char *text,
                   const char *action);

/* ---- the action per device (record 23 section 5.4) ----------------------------- */

#define INST_ACT_INSTALL    0   /* no driver                               */
#define INST_ACT_UPDATE     1   /* this INF's service, older               */
#define INST_ACT_CURRENT    2   /* this INF's service, equal               */
#define INST_ACT_NEWER      3   /* this INF's service, newer: not without /force */
#define INST_ACT_FOREIGN    4   /* another driver: left                    */
#define INST_ACT_FILTER     5   /* tunnel port on pci without our filter   */
#define INST_ACT_UNKNOWN    6   /* ours, version unreadable: refused        */
#define INST_ACT_WINDOWS    7   /* 8, 8.1: a UAS disk left to Windows' own  */
#define INST_ACT_ORPHAN     8   /* 98/ME: its driver key gone and the Enum
                                   entry not proven this package's: left  */

/* A driver key's DriverVersion: three answers (record 23 section 5.3). */
#define INST_VS_ABSENT      0
#define INST_VS_HAVE        1
#define INST_VS_UNREADABLE  2

typedef struct _INST_DEV {
    int HasService;
    int OwnService;         /* the service is this INF's               */
    int ServiceIsPci;
    int FilterPresent;      /* UpperFilters holds xhcicm               */
    int FilterInf;          /* the matching INF is xhcicmf.inf         */
    INST_U32 Problem;       /* CM_PROB_*, 0 for none                   */
    int VersionState;       /* INST_VS_*                               */
    INST_U32 Version[4];
} INST_DEV;

int inst_action(const INST_DEV *dev, const INST_U32 pkg[4]);

/* Whether the action changes the device: install, update, filter; a
 * current or newer one with force. */
int inst_action_runs(int action, int force);

const char *inst_action_text(int action);

/* Record 23 section 5.4.1: a file of this package installed at the
 * package's version (state, its file_version answer, 1 read; cmp, its
 * version against the package's) whose bytes differ from the package's
 * (same, 1 equal, 0 different, -1 not read: taken as equal) is replaced
 * as an older one is. 1 such a file. */
int inst_same_ver_stale(int state, int cmp, int same);

/* The row text of a device (section 5.4.1): action as inst_action, runs
 * whether the run changes it, force /force, stale a file of its group
 * replaced by inst_same_ver_stale. */
const char *inst_action_row_text(int action, int runs, int force, int stale);

/* 98 SE and ME (section 5.4.1): 1 when the run places xhci98.sys itself,
 * the installed file at the package's version with other bytes (stale)
 * and no xhci98 device installed by the helper in this run (helperJob),
 * whose setup engine would write its own [rename] line for the file. */
int inst_x98_place9x(int nt, int include, int stale, int helperJob);

/* Section 5.4.1's NT file check: the INFs (a bit per INST_INF_*) that
 * install a file - group's binary (0 xhci98, 1 rdcuas, 2 xhcicm, 3
 * stor98, 4 xhcinet), or with hlpr xhcihlpr.sys - and whether a trap or a
 * failed, refused or cancelled install of any of them (trap[], failed[],
 * INST_INF_COUNT each) keeps the file: a file more than one INF installs
 * (xhcicm.sys by xhcicm.inf and xhcicmf.inf, xhcihlpr.sys by xhci98.inf
 * and xhcicm.inf) is held by either. */
unsigned long inst_stale_infs(int group, int hlpr);
int inst_stale_blocked(unsigned long infs, const int trap[],
                       const int failed[]);

/* xhcihlpr.sys (section 5.4.1): replaced only while neither group whose
 * INF installs it (xhci98's, xhcicm's: v0ok, v2ok, each 1 unless its
 * verdict refuses it; a group out of the run reads 1) is refused, and one
 * of them is in the run (usbIn, cmIn). */
int inst_hlpr_stale_ok(int v0ok, int v2ok, int usbIn, int cmIn);

/* The verdict per service group (record 23 section 5.4): every devnode of a
 * service runs one binary. anyNewer / anyUnknown over the group's devnodes,
 * present or not; binary: the installed .sys's version against the package,
 * -1 older, 0 equal, 1 newer, 2 unknown, -2 absent. */
#define INST_GROUP_OK               0
#define INST_GROUP_REFUSED_NEWER    1
#define INST_GROUP_REFUSED_UNKNOWN  2

int inst_group_verdict(int anyNewer, int anyUnknown, int binary, int force);

/* 98 SE and ME: a UAS entry at Code 2 (CM_PROB_DEVLOADER_FAILED) while
 * System32\Drivers lacks the USBNTMAP.SYS filter of Uas.MapDev.
 * minor: 10 for Windows 98, 90 for ME. INST_UASFIX_ME_STICK: ME copies the file
 * from its own cabinets when its first ordinary stick installs, so a stick
 * and then a replug of the disk; INST_UASFIX_NUSB: 98 SE has it only from
 * NUSB's mass-storage component. A stale mapper binding on 98 first edition
 * needs INST_UASFIX_RDC_BRIDGE. Anything else: INST_UASFIX_NONE. */
#define INST_UASFIX_NONE            0
#define INST_UASFIX_ME_STICK        1
#define INST_UASFIX_NUSB            2
#define INST_UASFIX_RDC_BRIDGE      3

int inst_uas_fix_9x(int nt, INST_U32 minor, int firstEdition, int mapper,
                    INST_U32 problem, int ntmapPresent);

/* The XHCI98_FLAVOUR_* markers in an image: their count, and the first's
 * suffix (RELEASE or QEMU; DEBUG in an image from before task 45.45) in
 * out. */
int inst_flavour_marker(const unsigned char *buf, size_t len, char *out,
                        size_t cap);

/* ---- small pure helpers -------------------------------------------------------- */

/* The PE header's machine field from the file's first bytes. 1 on success. */
int inst_pe_machine(const unsigned char *buf, size_t len, INST_U32 *machine);

/* Whether a PE image carries an embedded (Authenticode) signature: its
 * security directory, inside the optional header, has a size and points to
 * a certificate table inside the buffer (the whole file). 1 yes, 0 no, -1
 * not a readable image or a table outside it. Structure only: no
 * cryptographic check. */
int inst_pe_signed(const unsigned char *buf, size_t len);

/* list;dir appended unless dir is already an entry (without case).
 * Returns 0 present (out = list), 1 appended, -1 out too small. */
int inst_path_append(const char *list, const char *dir, char *out,
                     size_t cap);

/* The list with every entry equal to dir removed. 1 removed, 0 not there,
 * -1 out too small. */
int inst_path_remove(const char *list, const char *dir, char *out,
                     size_t cap);

/* The list with every entry that begins with prefix (without case) removed.
 * 1 removed, 0 none, -1 out too small. */
int inst_path_remove_prefix(const char *list, const char *prefix,
                            const char *keep, const char *alsoKeep, char *out,
                            size_t cap);

/* 1 when name is a local copy's directory name (record 23 section 4.4):
 * eight hex digits, or the same with ".NEW" while it is built. */
int inst_copy_name(const char *name);

/* The list with every entry that is a local copy directly under root
 * (root\<8 hex digits>, without case) removed; another entry under root is
 * kept, so a directory the user chose is never taken out wholesale. 1
 * removed, 0 none, -1 out too small. */
int inst_path_remove_copies(const char *list, const char *root, char *out,
                            size_t cap);

/* The multi-string with every entry equal to name removed, the rest kept in
 * order. Returns the new length in bytes including the final NUL pair, or 0
 * when nothing is left; *removed says whether name was there. (size_t)-1
 * when out is too small. */
size_t inst_msz_remove(const char *in, size_t inBytes, const char *name,
                       char *out, size_t cap, int *removed);

/* The multi-string with name appended as its last entry, the others kept
 * in order, unless an entry already equals it (compared without case):
 * then the same list and *added 0. Returns the new length in bytes
 * including the final NUL pair; (size_t)-1 when out is too small. in may
 * be NULL or empty (inBytes 0). */
size_t inst_msz_append(const char *in, size_t inBytes, const char *name,
                       char *out, size_t cap, int *added);

/* A filter list value (LowerFilters or UpperFilters, read as a
 * multi-string of inBytes; a REG_SZ is passed with its NUL pair) with
 * every entry equal to `name` taken out, the other names kept in order
 * (record 21 section 7.4, the CriticalDeviceDatabase scrub, and the
 * uninstall's step 0): INST_FD_NONE when `name` is not in it (nothing to
 * write), INST_FD_SET with out[0..*outBytes) the value to write back,
 * INST_FD_DELETE when nothing else is left (the value is deleted, never
 * written empty), INST_FD_ERROR when out (cap bytes) is too small. */
#define INST_FD_NONE        0
#define INST_FD_SET         1
#define INST_FD_DELETE      2
#define INST_FD_ERROR       3
int inst_filter_drop(const char *in, size_t inBytes, const char *name,
                     char *out, size_t cap, size_t *outBytes);

/* The CriticalDeviceDatabase key, under HKEY_LOCAL_MACHINE. Windows 2000
 * and XP copy a boot-critical class's device-specific filter values into
 * its entries there (pci#cc_0604, pci#cc_010802) when they install such a
 * device, and every new device of that class then gets them. */
#define INST_CDDB_KEY "SYSTEM\\CurrentControlSet\\Control\\CriticalDeviceDatabase"

/* Whether a CriticalDeviceDatabase entry goes with an uninstall: 1 when
 * its Service value (service, NULL when it has none or it is not a
 * string) names, ignoring case, one of the gone[0..n-1] services this run
 * removed or found absent. Windows writes such an entry when it installs a
 * boot-critical device (the NHI's id and its class, read on 2000, XP and
 * 7); left behind it makes the device's next install start from a service
 * that no longer exists (Code 19). An entry naming another driver's
 * service is never one. */
int inst_cddb_service_gone(const char *service, const char *const *gone,
                           int n);

/* 1 when SystemStartOptions holds TESTSIGNING, DISABLE_INTEGRITY_CHECKS
 * or NOINTEGRITYCHECKS as a complete word. */
int inst_driver_start_option(const char *options);

/* The signature note a run prints (record 23 section 5.10, revision 30):
 * none; the x64 test-signing note (Vista and later, x64); or, on a 32-bit
 * system of the connection-manager-alone kind (osKind INST_OS_CMONLY,
 * inst_os_kind: 8 and 8.1, and every later Windows that kind admits), the
 * Secure Boot note, since Microsoft's Driver Signing Policy lists 32-bit
 * beside 64-bit for 8 and later with Secure Boot on and the x86 drivers
 * are never signed (AGENTS.md); on x64 the connection-manager-alone kind
 * takes INST_SIG_X64_8, whose words are 8's and later's (no F8 menu, no
 * Vista; record 26 section 5.3.3). arch is INST_ARCH_*; nt and major as
 * RtlGetVersion reads them. */
#define INST_SIG_NONE       0
#define INST_SIG_X64        1
#define INST_SIG_X86_SB     2
#define INST_SIG_X64_8      3   /* x64, the CM-alone kind (8 to 10)  */
int inst_sig_note_kind(int arch, int nt, INST_U32 major, int osKind);
/* The Secure Boot note's text, INST_SIG_X86_SB. */
const char *inst_sig_x86_sb_text(void);

/* 64-bit NT 6.0 and later and the connection manager (record 23 section
 * 5.10, revision 30; section 5.14, revision 46): Windows makes xhcicm a
 * boot-start driver when it installs the tunnel-port filter on a PCI
 * bridge (read on 8 x64, 8.1 x64 and 8 x86, task 43.22; on 7 x64 at the
 * 3.2.0.0 cut and task 44.32), and a start that cannot load a boot driver
 * does not finish. The tool sets the start type back at the end of its
 * run (inst_cm_start_fix), but until then, and after any later install
 * of the filter until the mark service sets it back, it is a boot driver.
 * So on 64-bit Vista to 10 (nt, major 6 and later, a kind the tool
 * installs on) the connection manager is installed only with a
 * test-signed package (cmSigned 1) and a qualifying boot (startConfirmed);
 * INST_CMBOOT_WARN goes on with the warning, INST_CMBOOT_REFUSE refuses
 * the run, INST_CMBOOT_NONE is every other system (XP x64, the 32-bit
 * systems). Task 44.12 widened it from the connection-manager-alone kind
 * to Vista and 7 x64. */
#define INST_CMBOOT_NONE    0
#define INST_CMBOOT_WARN    1
#define INST_CMBOOT_REFUSE  2
int inst_cm_boot_gate(int arch, int nt, INST_U32 major, int osKind,
                      int cmSigned, int startConfirmed);
const char *inst_cm_boot_warn_text(void);
const char *inst_cm_boot_refuse_text(void);

/* The connection manager off the boot path (record 23 section 5.14; task
 * 44.32, owner): 1 when xhcicm's Start value, read (found 1)
 * as a REG_DWORD (type), is 0, 1 or 2 - Windows made it a boot driver
 * when it installed the filter on a bridge - and is to be set back to
 * demand start (3); 0 for 3, for 4 (disabled, the user's) and for a
 * value not read or of another type. The installer at the end of a run
 * and the mark service at each poll ask it. */
#define INST_CM_START_DEMAND 3UL
int inst_cm_start_fix(int found, INST_U32 type, INST_U32 start);

/* What is done about it (record 23 section 5.14): fix is
 * inst_cm_start_fix's answer, bootPath whether a devnode on the path of
 * the disk Windows starts from (the disk and every ancestor) names xhcicm
 * in its UpperFilters or LowerFilters (1), none does (0), or it could not
 * be read (-1). A device the system starts from needs every driver of its
 * stack boot start, so the start type is set back only when no such
 * devnode is there (INST_CMST_SET); otherwise it is kept, and said
 * (INST_CMST_KEEP_PATH, INST_CMST_KEEP_UNREAD). INST_CMST_NONE: nothing
 * to do. */
#define INST_CMST_NONE          0
#define INST_CMST_SET           1
#define INST_CMST_KEEP_PATH     2
#define INST_CMST_KEEP_UNREAD   3
int inst_cm_start_action(int fix, int bootPath);

/* One filter property of a devnode on the system disk's path, as
 * CM_Get_DevNode_Registry_Property answered it (inst_bootp.c): cr its
 * CONFIGRET, type the value's type, buf[0..len) the value read (len 0
 * where nothing was read). 1 a REG_MULTI_SZ naming svc; 0 one that does
 * not, or no such value (CR_NO_SUCH_VALUE); INST_BP_GROW the buffer was
 * too small (CR_BUFFER_SMALL: read again with the size the call gave);
 * -1 anything else - an error, another type - which proves nothing. */
#define INST_BP_GROW            2
#define INST_CR_SUCCESS         0x00000000UL
#define INST_CR_BUFFER_SMALL    0x1AUL
#define INST_CR_NO_SUCH_VALUE   0x25UL
#define INST_REG_MULTI_SZ_TYPE  7UL
int inst_bp_prop_verdict(INST_U32 cr, INST_U32 type, const char *buf,
                         size_t len, const char *svc);

/* What a refused staging means (record 23 section 5.10, revision 30): for
 * SPAPI_E_NO_CATALOG_FOR_OEM_INF on a 64-bit system of the
 * connection-manager-alone kind, which refuses an INF with no signed
 * catalog in test-signing mode (read on 8 and 8.1 x64, task 43.22), what
 * to do: restore the package with its .cat files (revision 34); NULL for
 * any other error or system. */
#define INST_E_NO_CATALOG   0xE000022FUL
const char *inst_stage_error_text(INST_U32 err, int arch, int osKind);

/* Secure Boot's state (record 26 section 5.3.2; record 23 section 5.10,
 * revision 30; owner): the value INST_SB_VALUE under
 * HKLM\INST_SB_KEY, read and shown on the connection-manager-alone kind
 * of system (8, 8.1 and 10 below build 22000), never changed. found: the
 * value was read; type its registry type; value its data. A REG_DWORD 1
 * is on, 0 off; absent, another type or another value is not known (a
 * legacy-BIOS computer may have no value, or 0). */
#define INST_SB_UNKNOWN     0
#define INST_SB_OFF         1
#define INST_SB_ON          2
#define INST_SB_KEY  "SYSTEM\\CurrentControlSet\\Control\\SecureBoot\\State"
#define INST_SB_VALUE       "UEFISecureBootEnabled"
#define INST_REG_DWORD_TYPE 4UL
int inst_sb_state(int found, INST_U32 type, INST_U32 value);
/* 1 where the state is read: NT, a system of the connection-manager-alone
 * kind (osKind INST_OS_CMONLY). */
int inst_sb_applies(int nt, int osKind);
/* The note's Secure Boot sentence for arch (INST_ARCH_*) and state; NULL
 * for INST_SB_UNKNOWN, where the note keeps the sentence naming both
 * cases. */
const char *inst_sb_text(int arch, int state);
/* A qualifying boot option counts only when Secure Boot is not read as on. */
int inst_driver_start_confirmed(int startOption, int sbState);

/* Record 26 section 5.3.3 (task 44.25; owner): with Secure Boot
 * read as on, the connection manager on a 32-bit system of the
 * connection-manager-alone kind is refused before any change, as the x64
 * gate refuses it (Windows makes it a boot driver there, and the unsigned
 * 32-bit driver does not load with Secure Boot on: the start would stop in
 * Automatic Repair). cmInRun: the connection manager is in this run. 1
 * refused. The x64 rule stays inst_cm_boot_gate's. */
int inst_cm_sb_refused(int arch, int osKind, int cmInRun, int sbState);
const char *inst_cm_sb_refuse_text(void);
/* The x86 note's sentence when Secure Boot is not known and the connection
 * manager is in the run: Windows makes it a boot driver while it installs
 * its filter, and the run sets it back but where the system disk is below
 * a filtered device or its path cannot be read (record 23 section 5.14;
 * task 44.79: since 44.32 it is no longer a boot driver after the run but
 * there). */
const char *inst_cm_x86_boot_text(void);
/* With Secure Boot read as on, a run with the USB drivers on a system of
 * the connection-manager-alone kind is refused before any change: Windows
 * loads none of them, and every xHCI controller would stop working. 1
 * refused. */
int inst_usb_sb_refused(int nt, int osKind, int usbInclude, int sbState);
const char *inst_usb_sb_refuse_text(void);

/* Memory integrity's configuration (record 26 section 5.3.3): the value
 * INST_HVCI_VALUE under HKLM\INST_HVCI_KEY, read on 64-bit 10 only (the
 * kind INST_OS_CMONLY, NT 10.0), shown, never changed. The same three
 * answers as inst_sb_state, by the same rule. */
#define INST_HVCI_KEY "SYSTEM\\CurrentControlSet\\Control\\DeviceGuard\\" \
                      "Scenarios\\HypervisorEnforcedCodeIntegrity"
#define INST_HVCI_VALUE     "Enabled"
int inst_hvci_state(int found, INST_U32 type, INST_U32 value);
/* 1 where it is read: x64, the connection-manager-alone kind, NT 10. */
int inst_hvci_applies(int arch, int osKind, INST_U32 major);
/* The note's sentence for memory integrity read as on; cmInRun picks the
 * boot-driver form. NULL for any other state. */
const char *inst_hvci_text(int state, int cmInRun);

/* ---- registry values (record 23 section 8) ---------------------------------------- */

#define INST_INF_XHCI       0
#define INST_INF_UAS        1
#define INST_INF_CM         2
#define INST_INF_CMF        3
#define INST_INF_S98        4   /* Stor98's, kept reserved: no plan
                                   selects it (design record 0002, 4.6) */
#define INST_INF_NET        5   /* Thunderbolt networking, when ticked
                                   (record 35 section 9.5); appended, so an
                                   interrupted run's slot numbers keep
                                   their meaning */
#define INST_INF_COUNT      6

/* The one switch of the EHCI box (design record 0002, sections 8.13 and
 * 8.15; questions 1717 and 1766): 0, the box a report where the package
 * carries rdcuehci.sys; 1, Setup installs it there, its box offered as
 * design record 0002, section 8.11's rule has it and no companion runs on
 * Windows' own UHCI or OHCI driver, and the uninstall removes it
 * (rdcuehci among this package's services, inst_own_service); 2, the box
 * acts beside Windows' own companions too, question 36's answer lifted.
 * The release defaults to 2 following task 24.9's passing guest readings
 * beside the companions (question 36, as answered for the first release;
 * task 24.10). */
#ifndef RDCU_EHCI_OFFER
#define RDCU_EHCI_OFFER     2
#endif
#if RDCU_EHCI_OFFER != 0 && RDCU_EHCI_OFFER != 1 && RDCU_EHCI_OFFER != 2
#error RDCU_EHCI_OFFER must be 0, 1 or 2
#endif

#define INST_APPLY_ANY_XHCI 0
#define INST_APPLY_PSW      1
#define INST_APPLY_NT_XHCI  2
#define INST_APPLY_CM       3
#define INST_APPLY_9X_XHCI  4   /* 98 SE and ME with an xHCI controller */
#define INST_APPLY_9X_CM    5   /* 98 SE and ME with a device xhcicm.inf matches */
#define INST_APPLY_MARK     6   /* where the mark service runs (inst_mk_system) */
#define INST_APPLY_NT5_CM   7   /* 2000, XP and XP x64 with the connection
                                   manager (record 33 section 9.1) */
#define INST_APPLY_NT_CM    8   /* 2000 to 10 with the connection manager
                                   (XhciCmAsm4242Reads; XhciCmRingInterrupt
                                   until task 48.26) */
#define INST_APPLY_NT5_XHCI 9   /* 2000, XP and XP x64 with an xHCI
                                   controller (the Tree's XhciInterruptMode
                                   4 rows, task 49.38) */
#define INST_APPLY_NT5X86_XHCI 10 /* 32-bit 2000 and XP with an xHCI
                                   controller (mode 4's input pool) */
#define INST_APPLY_PIRQ     11  /* a controller XhciPirqReviewed admits
                                   (env->PirqController; task 49.38) */
#define INST_APPLY_NOROUTE  12  /* ... on 2000, XP and XP x64 alone, greyed
                                   elsewhere */

/* Where a value lives (record 26 section 5.0): Services\RdcUsb machine-wide,
 * or the mark service's own Parameters key (its Restart). */
#define INST_LOC_MW         0
#define INST_LOC_MARK       1
#define INST_LOC_PFW        2   /* XHCIPFW.VXD's static-VxD key (record 32
                                   section 12.10: XhciPfwNhiLine) */
#define INST_LOC_DRIVE      3   /* one drive's own device key (the UAS
                                   driver's two; task 49.38): the xHCI98
                                   USB Tree's alone, Setup never writes
                                   one */
#define INST_LOC_CTRL       4   /* one xHCI controller's own driver key,
                                   never the machine-wide one (task 50.34:
                                   XhciIntelPortSwitchReady): the xHCI98
                                   USB Tree's alone, Setup never writes
                                   one */
#define INST_LOC_UAS_MW     5   /* Services\RdcUsb alone, a value the UAS
                                   driver reads from a drive's own key
                                   first and then from there, never from
                                   a controller's key (design record 0249:
                                   RdcUsbUasMaxRequestKB): the USB Tree's
                                   alone; Setup neither shows nor writes
                                   it, and its uninstall removes it by
                                   instClassMwValues[] */
/* A value Setup never shows, asks, lists or writes: the Tree's alone.
 * Setup's uninstall removes none of them from instValues[] (it removes
 * INST_LOC_MW rows there); the INST_LOC_UAS_MW value is removed by
 * instClassMwValues[] (design record 0240). */
#define INST_LOC_TREE_ONLY(l) ((l) == INST_LOC_DRIVE || (l) == INST_LOC_CTRL || \
                               (l) == INST_LOC_UAS_MW)

/* A value's kind (task 49.38): a DWORD, or a string (XhciCmTunnelBridge). */
#define INST_VK_DWORD       0
#define INST_VK_TEXT        1
/* A text value's longest form, its NUL included (the driver refuses 64
 * characters or more: cm_vals.h, CM_TUNNEL_BRIDGE_CHARS). */
#define INST_TEXT_CHARS     64

/* The Advanced rows' groups (task 49.38), the headers both tools show
 * above a group's first row; a row with none is under "Advanced
 * settings". */
#define INST_G_M4   "Advanced: interrupt mode 4 on 2000 and XP"
#define INST_G_MEM  "Advanced: memory"
#define INST_G_CHK  "Advanced: faults and checks"
#define INST_G_HW   "Advanced: controller quirks"
#define INST_G_LNX  "Advanced: Linux's controller quirks (leave as installed)"
#define INST_G_NET  "Advanced: Thunderbolt networking"
#define INST_G_U4   "Advanced: USB4 and the ASM4242"
#define INST_G_UAS  "Advanced: one UAS drive (the drive under Applies to)"
#define INST_G_UASMW "Advanced: every UAS drive"
#define INST_MK_PARAMS_KEY  "SYSTEM\\CurrentControlSet\\Services\\rdcumark\\Parameters"

/* The values a choice list names (0 to 4: XhciFastPollFsLs's 4). */
#define INST_CHOICES        5

typedef struct _INST_VALUE {
    const char *Name;
    int Inf;                /* INST_INF_*: whose driver key            */
    int Apply;              /* INST_APPLY_*                            */
    INST_U32 Asked;         /* bit n: value n offered when asked       */
    INST_U32 Settable;      /* bit n: value n accepted by /set         */
    const char *Meaning;
    const char *Caution;    /* shown with the question and with /set, or NULL */
    INST_U32 CautionMask;   /* the values the caution is about (0: every one) */
    const char *Choice[INST_CHOICES]; /* what value n means, or NULL (owner:
                               each choice on its own line with its
                               meaning) */
    /* Record 26 section 11 (task 42-A.2): a value whose allowed set is a
     * range rather than a list (Hi nonzero: Lo to Hi, the masks unused),
     * and a value the INFs do not write (NoInf: Def is its default, the
     * driver's built-in one). A 98 SE and ME Thunderbolt value (task
     * 44.46) has Def too: the x86 INF's default, for the amd64 INF, which
     * does not write it. */
    INST_U32 Lo;
    INST_U32 Hi;
    int NoInf;
    INST_U32 Def;
    int Loc;                /* INST_LOC_*: 0 for every Services\RdcUsb value */
    INST_U32 Step;          /* a range's number a multiple of it (0: any;
                               task 45.54, XhciMaxTransferKB's 4) */
    /* Task 49.38: the Advanced group (INST_G_*, NULL for none), the kind
     * (INST_VK_*), and for a range the numbers below 32 it takes (0:
     * every one; XhciMsiIsaIrq's 0, 3 to 7, 10, 11 and 24 up). */
    const char *Group;
    int Kind;
    INST_U32 Accept;
    /* A range row whose numbers are a few picks (XhciEventRingTrbs's 256
     * and 1024; NULL for none): Choice[k] says what Picks[k] means. */
    const INST_U32 *Picks;
    int PickCount;
    /* The caution's part about an advanced choice (the owner:
     * XhciInterruptMode 4 is said only where it is offered), added to
     * Caution when the values a caution is about include one of
     * CautionAdvMask; NULL for none. */
    const char *CautionAdv;
    INST_U32 CautionAdvMask;
} INST_VALUE;

/* The most values the table holds (the answers' arrays). */
#define INST_MAX_VALUES     128

/* Where the installer writes a value (record 26 section 5.4, task 42-A.17;
 * owner): the machine-wide key both drivers read first, under
 * HKLM. A per-controller value is left as it is. */
#define INST_MW_KEY         "System\\CurrentControlSet\\Services\\RdcUsb"

/* FNV-1a over bytes, continuing from h (start with INST_FNV_START): the
 * local copy's content tag (record 23 section 4.4). */
#define INST_FNV_START 0x811C9DC5UL
INST_U32 inst_fnv1a(INST_U32 h, const unsigned char *buf, size_t len);

extern const INST_VALUE instValues[];
extern const int instValueCount;

/* Machine-wide values written by pinned class-driver INFs that Setup does
 * not show. Uninstall removes these by name. */
extern const char *const instClassMwValues[];
extern const int instClassMwValueCount;

/* One value line of a REGEDIT4 file, "name"=hex:aa,bb,... (the silent
 * install's SILENT.REG): 1 with the name and the bytes, 0 for anything
 * else (two hex digits per byte, commas between, nothing after). */
int inst_reg_hex_line(const char *line, char *name, size_t nameCap,
                      unsigned char *data, size_t dataCap, size_t *n);

/* The index of a value by name (without case), or -1. */
int inst_value_find(const char *name);

/* 1 when the question is shown on this system with this hardware (never
 * for a value whose Asked mask is 0: /set only). */
int inst_value_applies(int index, const INST_ENV *env);

/* 1 when a question asked only on a condition is held back here, its row
 * behind Advanced: XhciCmAsm4242Structural, asked on 98 SE and ME only
 * with an ASM4242 host whose firmware is not known to be a known build
 * (env->AsmHandover 1; record 32 section 12.8.11). */
int inst_value_held(int index, const INST_ENV *env);

/* Record 32 section 12.8.11: 1 when an ASM4242 host's status record (`n`
 * bytes of XhciCmStatus, `started` its devnode started with no problem)
 * says this start knows the firmware as a known build: the record checks,
 * it is of this boot (inst_st_fresh against now and the tick count), and
 * its flags' tier (bits 18:16) is 2. */
int inst_asm_ho_known(const unsigned char *rec, size_t n, int started,
                      INST_U32 nowLo, INST_U32 nowHi, INST_U32 tickMs);

/* The values offered when asked on this system (the Asked mask narrowed:
 * XhciInterruptMode 3 on Vista and 7 only). */
INST_U32 inst_value_asked_mask(int index, const INST_ENV *env);

/* The values /set accepts on this system (XhciInterruptMode 3 on Vista and
 * 7 only, as asked). */
INST_U32 inst_value_set_mask(int index, const INST_ENV *env);

/* 1 when v is a value /set (and the window's Advanced dialog) may give
 * value `index` on this system: in its range, or in its /set mask. */
int inst_value_allowed(int index, const INST_ENV *env, INST_U32 v);

/* Task 19.4 (design record 0057, section 14): whether env is one of the
 * older systems this installer serves through rdc-winwdm - Windows 95 (Nt
 * 0, Minor 0) or NT 3.1 to 4.0 (Nt 1, Major 3 or 4). 98 SE (Minor 10), ME
 * (Minor 90), 2000 and later (Major 5 and up) are not. */
int inst_env_older(const INST_ENV *env);

/* Task 19.4: whether a value's Apply rule applies on the older systems
 * (inst_env_older): rdcuxhci's rows and RdcUsbLogVerbosity (INST_APPLY_ANY_XHCI)
 * everywhere, and the connection manager's (INST_APPLY_CM) on both routes
 * where rdcucmw.inf installs it (design record 0066, section 11). The 2000-and-later rows, the 98 SE and ME
 * rows and the mark service's are not read there. */
int inst_value_older_apply(int apply, const INST_ENV *env);

/* 1 when value `index` concerns this system and hardware, asked or not
 * (the window's Advanced rows): its Apply rule's hardware and system. */
int inst_value_relevant(int index, const INST_ENV *env);

/* 1 when value `index` is shown greyed on this system (owner):
 * its hardware is here and its system is not (a 98 SE and ME value on
 * 2000 to 7, a 2000-to-7 value on 98 SE and ME), or its controller is not
 * one the port switch is for. The window shows such a row disabled, with
 * inst_value_only's words, and it never writes. */
int inst_value_greyed(int index, const INST_ENV *env);

/* What a greyed row says it is for ("Windows 98 SE and ME only"), or NULL
 * for a value every system takes. */
const char *inst_value_only(int index);

/* The four rules above for a definition that need not be a row of
 * instValues[] (the xHCI98 USB Tree's own rows, xhcitr\tr_set.c trsExtra[];
 * task 49.38): the same system rules by its Apply, its Settable mask. The
 * index forms call these. */
int inst_def_relevant(const INST_VALUE *v, const INST_ENV *env);
int inst_def_greyed(const INST_VALUE *v, const INST_ENV *env);
const char *inst_def_only(const INST_VALUE *v);
INST_U32 inst_def_set_mask(const INST_VALUE *v, const INST_ENV *env);

/* The value's default: the INF's AddReg line, or, for a value no INF
 * writes (NoInf) and for a 98 SE and ME Thunderbolt value the INF does
 * not write (the amd64 xhcicm.inf), the table's. 1 when there is one. */
int inst_value_default(int index, const char *infText, INST_U32 *def);

/* The installed and absent defaults for RdcUsbResumeKeepBot (record 0128):
 * off on 95, 98 SE and ME, hibernation on NT 3.1 through 4.0 and 2000,
 * standby on XP through 10. */
INST_U32 inst_keepbot_default(const INST_ENV *env);

/* Whether Setup seeds RdcUsbResumeKeepBot (record 0128): returns 1
 * on NT 3.1 and later with a controller the run is for (targets),
 * no answer given,
 * the machine-wide value absent (mwState 0) and no controller's own key
 * holding a DWORD of it (every State <= 0). An update keeps a value found
 * anywhere. The seed is 1 on NT 3.1 through 4.0 and 2000, and 2
 * on XP through 10. Windows 95, 98 SE and ME never seed. */
struct _INST_VNOW;
int inst_keepbot_seed(int nt, int targets, int answered, int mwState,
                      const struct _INST_VNOW *now, int n);

/* And the seed's second test: every xhci98 controller's own key, present
 * or not and with no cap (all, n of them; a dock unplugged now may hold
 * its user's 0), holds no DWORD of it (State 0), and the list is whole
 * (scanOk) and every key was read (no State < 0). 1 when Setup may seed. */
int inst_keepbot_seed_all(int scanOk, const struct _INST_VNOW *all, int n);

/* XhciIntelPortSwitch (roadmap-usb4 task 49.47; owner): 0 in
 * the INFs and when absent, so an install from the INF alone (by hand, F6,
 * an integrated image) never moves the switchable connectors; Setup
 * proposes 1, and writes it machine-wide unless answered otherwise, at a
 * first install on a listed board. 1 when it does: listedNew (a present
 * controller XhciPswGate admits, which this run installs xhci98 on with
 * no xhci98 driver now), the machine-wide value absent (mwState 0), and
 * no xhci98 controller's own key holding a DWORD of it (scanOk and all
 * as inst_keepbot_seed_all takes them). An update keeps what is set. */
int inst_psw_propose(int listedNew, int mwState, int scanOk,
                     const struct _INST_VNOW *all, int n);

/* 1 when data is a SilentClasses entry that a flash drive or other USB
 * disk (class 08, SCSI, Bulk-Only) matches, as rdcu_silent.c reads it. */
int inst_silent_disk_entry(const unsigned char *data, size_t bytes);

/* RdcUsbSilentInstall on 98 and ME: 1 when Setup turns it on by itself.
 * listDisk: Windows' own list already has a USB disk entry. installed: the
 * package's Add/Remove Programs entry is there, so this run is an update. The
 * value must be absent machine-wide (mwState 0) and at every controller
 * Windows has an entry for, plugged in or not (keysNone). A controller
 * installed before has a 0, from the INF or from the USB Tree: the two cannot
 * be told apart, so it is kept. */
int inst_silent_propose(int nt, int listDisk, int installed, int mwState,
                        int keysNone);

/* The proposal is written only after this run installed xhci98 on a
 * listed controller: never before the install, so a refused, failed or
 * cancelled install, a run that installs no listed controller and a
 * takeover stopped at its failure write nothing for it.
 * inst_psw_counts_nt: one controller's result on 2000 and later - listed
 * (XhciPswGate), its service xhci98 now, and started as the results check
 * wants it (ok) or waiting for the restart its install asked for
 * (pending: problem 14, a replaced controller's restart, 32-bit Vista
 * and 7's helper restart, an update running the old file until then).
 * inst_psw_counts_9x: on 98 SE and ME through the helper - ok (started,
 * this release), swapped (the new file at the next start) or
 * rebootPending ("installed, restart pending").
 * inst_psw_write_now: 1 when the run writes the proposed 1 - proposed,
 * a controller counted, no answer given, not /list, not cancelled, and no
 * takeover of the run stopped at its failure (takeStopped). */
int inst_psw_counts_nt(int listed, int ourService, int ok, int pending);
int inst_psw_counts_9x(int listed, int ok, int swapped,
                       int rebootPending);
int inst_psw_write_now(int proposed, int installedOk, int answered,
                       int list, int cancelled, int takeStopped);

/* inst_value_default for this system: XhciResumeKeepBot's by
 * inst_keepbot_default, every other value's as inst_value_default. */
int inst_value_default_env(int index, const char *infText,
                           const INST_ENV *env, INST_U32 *def);

/* A range value's number (Hi nonzero) within Lo to Hi and on its Step
 * (record 26 section 5.4.1): 1 when it is, 0 otherwise or for a list. */
int inst_value_in_range(int index, INST_U32 v);

/* 1 when a range row takes v (its range, step, the numbers below 32 it
 * takes, and its picks when it has them). */
int inst_value_takes(const INST_VALUE *x, INST_U32 v);


/* A range value's allowed numbers as text, "64 to 2048, a multiple of 4"
 * or "1 to 5000"; "" for a list. */
void inst_value_range_text(int index, char *out, size_t cap);

/* The same for this system (task 49.38: XhciMsiIsaIrq has no input above
 * 23 on the amd64 image), and a range's top here; env NULL for none. */
void inst_value_range_text_env(int index, const INST_ENV *env, char *out,
                               size_t cap);
INST_U32 inst_value_hi(int index, const INST_ENV *env);

/* 98 SE and ME (record 23 section 8.2, revision 51): 1 when a controller
 * takes the values after the run - bound to the INF's service now, or a
 * device with no driver that the run installs (INST_ACT_INSTALL). */
int inst_value_target_9x(int serviceIsOurs, int action);

/* An answer: 0 keep (empty line), 1 *value set, -1 not an allowed value. */
int inst_value_answer(const char *line, INST_U32 mask, INST_U32 *value);

/* "Name=Value" for /set: 1 with *index and *value, 0 unknown name, -1 a
 * value /set does not accept, -2 malformed, -3 a text row (task 49.38:
 * inst_value_set_text takes it). */
int inst_value_set(const char *arg, int *index, INST_U32 *value);

/* "Name=Text" for a text row (XhciCmTunnelBridge): 1 with *index and the
 * text (at most cap - 1 characters), 0 not a text row, -1 a text the
 * driver would not take. */
int inst_value_set_text(const char *arg, int *index, char *text,
                        size_t cap);

/* XhciCmTunnelBridge's form as the driver reads it (src\cm\cm_vals.c,
 * CmValuesTakeBridge; src\cm\tbt_topo.c, XhciTbtParseBdfList): "auto"
 * in any case, or empty, the driver's own finding; or one to four
 * bb:dd.f (bb one or two hex digits, dd one or two up to 1F, f one digit
 * up to 7) separated by commas, no spaces, fewer than INST_TEXT_CHARS
 * characters in all. 1 when it is. */
int inst_bdf_list_ok(const char *text);

/* The settings search (task 49.38, the owner's Find): 1
 * when text, its leading and trailing spaces ignored, is empty or found,
 * without case, in the value's name, its meaning or one of its choice
 * texts. inst_has_text: the same test on one string. */
int inst_value_matches(const INST_VALUE *v, const char *text);

/* XHCIINST /set /show [text] (task 49.38): every row Setup handles (a
 * drive's own two left out) whose text matches find, each as its name and
 * meaning, what it takes, and its machine-wide value now, read by rd (1
 * a DWORD in *v, 2 a string in text, 0 not set, -1 unreadable or another
 * type); `No setting matches "<find>".` when none does. Returns the rows
 * listed. With env, the choices this system's drivers do not take there
 * (inst_value_nine_unoffered) are left out of what it takes, and such a
 * value stored is shown as inst_value_nine_text says; env NULL lists the
 * table's. */
typedef int (*INST_MW_READ)(int index, INST_U32 *v, char *text, size_t cap);
int inst_settings_list(const char *find, const INST_ENV *env, INST_MW_READ rd,
                       char *out, size_t cap);

/* 98 SE and ME (the owner's decision): the drivers run
 * XhciInterruptMode 4 as 0 and poll for XhciCmRingInterrupt 2 there, so
 * Setup does not offer them. inst_value_nine_unoffered: the bits of those
 * choices for this value on this system (0 on NT, or env NULL).
 * inst_value_nine_text: for a stored `now` that is one of them, 1 and its
 * reading as the xHCI98 USB Tree's settings page gives it, "4 (the driver
 * uses its default, 0 - automatic)"; 0, out untouched, otherwise. The
 * stored value itself is never changed. */
INST_U32 inst_value_nine_unoffered(const INST_VALUE *v, const INST_ENV *env);
int inst_value_nine_text(const INST_VALUE *v, const INST_ENV *env,
                         INST_U32 now, char *out, size_t cap);
int inst_has_text(const char *hay, const char *text);

/* "auto", any case, or empty: the driver's own finding. */
int inst_bdf_auto(const char *text);

/* The INF's AddReg string for name ("auto" for XhciCmTunnelBridge), its
 * quotes removed: 1 with it. */
int inst_inf_addreg_text(const char *text, const char *name, char *out,
                         size_t cap);

/* The allowed values of a mask as text ("0, 1, 2"). */
void inst_mask_text(INST_U32 mask, char *out, size_t cap);

/* ---- the console (owner)
 * ------------------------------------------------------------- */

/* Every line the tool prints is at most INST_COLUMNS wide: a line of 80
 * wraps an extra blank line on the 98 and NT consoles. The tool's output
 * goes through a streaming word wrap: a line too long is broken at its
 * last space within the width, the rest indented under the line's text (a
 * line that starts with "- ", "1. ", "[1] " or "NOTE: " hangs under what
 * follows the marker; a first word followed by two spaces, as a choice's
 * key is, hangs under the text after it; any other line two spaces in). A
 * word longer than the room left is broken after its last backslash that
 * fits, or at the width. Spaces at the end of what was fed are held back
 * until a word follows or the text is flushed, so a wrap never leaves
 * them dangling. */
#define INST_COLUMNS        79

typedef struct _INST_WRAP {
    size_t Col;             /* the column the next character goes to     */
    size_t Lead;            /* leading spaces of this logical line       */
    size_t Cont;            /* the indent of its continuation lines      */
    int InLead;             /* still reading the leading spaces          */
    int Words;              /* words placed on this logical line         */
    int Wrapped;            /* this logical line has wrapped             */
    int Hung;               /* its hanging indent is set by a key        */
    size_t Spaces;          /* spaces held before the next word          */
    size_t WordLen;
    char Word[INST_LINE_CHARS];
    INST_U32 Wraps;         /* lines broken so far (a test's measure)    */
    size_t MaxCol;          /* the widest line so far                    */
} INST_WRAP;

void inst_wrap_init(INST_WRAP *w);

/* Text fed through the wrap: what is to be printed now is appended to out
 * (NUL-terminated; cap counts the NUL, and what does not fit is dropped).
 * Returns the length of out. */
size_t inst_wrap_feed(INST_WRAP *w, const char *text, char *out, size_t cap);

/* The word and spaces held back, printed: before input is read, and at the
 * end. */
size_t inst_wrap_flush(INST_WRAP *w, char *out, size_t cap);

/* The line was ended by the user's Enter (the console echoes it): the next
 * character starts a new line. */
void inst_wrap_input(INST_WRAP *w);

/* The whole text wrapped at once (a fresh wrap, flushed). */
size_t inst_wrap_text(const char *text, char *out, size_t cap);

/* The widest line of a text, in columns. */
size_t inst_text_width(const char *text);

/* ---- the questions (owner)
 * ------------------------------------------------------------ */

/* Every question lists its choices one per line, indented, each with its
 * meaning, and its last line says what Enter gives: "Enter for [x]: ",
 * where x is what Enter results in. */

/* One device a value question is about: State 1 the value is set (Value),
 * 0 not set (the install writes the INF's default), -1 a new install (the
 * default). */
typedef struct _INST_VNOW {
    int State;
    INST_U32 Value;
    const char *Desc;
} INST_VNOW;

/* A registry value's question (record 23 section 8.3), wrapped, into out.
 * mask: the values offered; def: the INF's default; cmNewNote: a new
 * install of the Thunderbolt driver, so XhciCmMode and XhciCmApprove take
 * the answer only from the restart; list: /list, so the last line says
 * what Enter would give instead of asking. Enter keeps each device's value:
 * returns 1 with *enter the value it gives when that is one value for
 * every device, 0 when they differ ("each keeps its own"). */
int inst_value_question(char *out, size_t cap, int index, INST_U32 mask,
                        INST_U32 def, const INST_VNOW *now, int n,
                        int cmNewNote, int list, INST_U32 *enter);

/* A value's caution as shown: a "%s" in it names the values it is about
 * that are among values (CautionMask & values), "1" or "1 or 3", so the
 * note never speaks of a value the question does not offer. */
void inst_caution_text(int index, INST_U32 values, char *out, size_t cap);

/* A yes-or-no question: the question, a line each for Y and N with their
 * meaning, and "Enter for [Y]: " or "Enter for [N]: ". */
size_t inst_yesno_question(char *out, size_t cap, const char *question,
                           const char *yes, const char *no, int defaultYes);

/* The install directory's question (record 23 section 9.6): a line for
 * each thing that goes there - toolName, the USB tree tool, when the
 * package carries it; setupName, the installer itself (record 26 section
 * 6.2), NULL for none; copyName, on 98 SE and ME the package copy the
 * hardware wizards search - where they are now (NULL on a first install),
 * the 98 SE and ME naming rule, and "Enter for [<def>]: " (or, with list,
 * what Enter would give). */
size_t inst_dir_question(char *out, size_t cap, const char *toolName,
                         const char *setupName, const char *copyName,
                         const char *now, const char *def, int nt, int list);

/* The install directory checked as text (record 23 section 9.6). path is
 * what was typed or given with /to; on success out holds it in the form
 * kept: surrounding quotes and spaces removed, '/' as '\', no trailing
 * backslash. Refused: anything but "X:\name[\name...]"; a drive's root;
 * the characters " * ? < > | ; and a control character, and ':' after the
 * drive; a "." or ".." part, or a part ending in a space or a dot; longer
 * than INST_DIR_CHARS; inside (or equal to) the Windows directory, unless
 * it is exactly `allowed` (the directory an earlier install used, kept);
 * inside (or equal to) the package directory pkgRoot; and on 98 SE and ME
 * (nt 0) any part that is not an 8.3 name of letters, digits and _ - $ ~
 * ! # & @ ^ ' ( ) { } - no spaces - because the hardware wizards' "Copy
 * files from" and DevicePath take it as typed. Returns INST_DIR_OK or the
 * reason, which inst_dir_reason words. */
#define INST_DIR_CHARS      100
#define INST_DIR_OK         0
#define INST_DIR_FORM       1
#define INST_DIR_ROOT       2
#define INST_DIR_CHAR       3
#define INST_DIR_PART       4
#define INST_DIR_LONG       5
#define INST_DIR_WINDOWS    6
#define INST_DIR_PACKAGE    7
#define INST_DIR_NAME83     8
int inst_dir_check(const char *path, int nt, const char *windir,
                   const char *pkgRoot, const char *allowed, char *out,
                   size_t cap);
const char *inst_dir_reason(int code);

/* 1 when path is dir or lies inside it (without case; a whole part). */
int inst_path_within(const char *path, const char *dir);

/* The default install directory: the root of the drive the system is on
 * (sysDrive "C:", or the Windows directory's drive) and XHCI98. */
void inst_dir_default(const char *sysDrive, const char *windir, char *out,
                      size_t cap);

/* The registry record of the install directory (record 23 section 9.6). */
#define INST_DIR_KEY        "Software\\RdcUsb"
#define INST_DIR_VALUE      "InstallDir"
#define INST_DIR_MOVEFROM   "MoveFrom"

/* The computer's choice of XHCITR's "can run faster" notice (record 25
 * section 7.7; record 23 section 9.5 item 7): a DWORD under INST_DIR_KEY,
 * 0 off and 1 on, written by /faster, /nofaster and the Components page,
 * deleted by the uninstall with InstallDir. */
#define INST_FAST_VALUE     "TrayFasterNotice"

/* 1 when the notice is on by default on this system: on every system
 * (the owner: under xhci98.sys Windows' own notice appears on
 * none); the system stays an argument for a reading that says otherwise
 * (record 25 section 7.7 item 7). */
int inst_fast_default(int nt, INST_U32 major, INST_U32 minor);

/* The setting in force: the user's DWORD when it is 0 or 1, else the
 * computer's when it is 0 or 1, else def. userHave and machineHave: the
 * value was read as a DWORD. 1 on, 0 off. */
int inst_fast_on(int userHave, INST_U32 user, int machineHave,
                 INST_U32 machine, int def);

/* /list's line for the computer's choice: want 1 (/faster) or 0
 * (/nofaster), and the value now (have: read as a DWORD). */
const char *inst_fast_list_text(int want, int have, INST_U32 now);

/* ---- switches and exit codes (record 23 section 7) ----------------------------------- */

#define INST_MAX_SET        16

/* Record 26 section 6.7.11: a package id, and the packages of a set. */
#define INST_PKG_ID_CHARS       64  /* "<class>/<package>"                  */

/* Design record 0002 section 9.7: retain command-line order. */
#define INST_CHOICE_MAX 128
#define INST_TIER_BASIC 1
#define INST_TIER_CLASS 2
#define INST_TIER_MFR   3
#define INST_TIER_TEST  4
typedef struct INST_CHOICE {
    int Tier;              /* 0: individual Id, otherwise a group */
    int Tick;
    int Alias;             /* legacy storage and UAS switches */
    char Id[INST_PKG_ID_CHARS];
} INST_CHOICE;

enum { INST_BOOT_UNSET, INST_BOOT_NONE, INST_BOOT_CONVERT, INST_BOOT_DISK };
enum { INST_BOOT_FLOPPY = 1, INST_BOOT_FOLDER };

typedef struct {
    int Operation;
    int System;
    int Medium;
    char Destination[260];
    char Cd[260];
    char Controller[13];
} INST_BOOT;

#define INST_BOOT_SYSTEMS 13
extern const char *const inst_boot_systems[INST_BOOT_SYSTEMS];
const char *inst_boot_inputs(const INST_BOOT *boot);
int inst_boot_system_allowed(unsigned system);
int inst_boot_controller(const char *text);
int inst_boot_path(const char *s);
int inst_boot_log(int list, const char *log);
int inst_boot_ordinary_allowed(int list, int touchesOwned, int owned);
int inst_boot_pending_allowed(int read, int plan);

typedef struct _INST_OPTS {
    INST_BOOT Boot;
    int ChoiceCount;
    INST_CHOICE Choice[INST_CHOICE_MAX];
    int List;
    int Yes;
    int Defaults;
    int Force;
    int AllowUnsteady;      /* /allowunsteady: first settle, unattended */
    int Restage;
    int Leftovers;          /* /leftovers: what an uninstalled xHCI98 left
                               removed (design record 0051)             */
    int Upgrade;            /* /upgrade: the unattended mode and the script
                               installer upgrade xHCI98 (design record
                               0056; Q37)                               */
    int Uninstall;
    int Thunderbolt;        /* /thunderbolt: the Thunderbolt support, unasked */
    int CmOnly;             /* /cmonly: the connection manager alone (record
                               23 section 4.5)                           */
    int Usb;                /* /usb: the USB drivers in the run on 8 and
                               8.1 (record 23 section 7.1, revision 26)  */
    int NoTray;             /* /notray: XHCITR not started at login     */
    int AllClass;           /* /allclass: select eligible USBDRV offers */
    int NoUas;              /* /nouas: rdcuas.inf left out of the run  */
    int Takeover;           /* /takeover: another manufacturer's driver replaced
                               on xHCI controllers (record 23 section
                               5.4.2, task 49.44)                       */
    /* Design record 0002, section 8.4: a box per controller type, each a
     * pair of switches; index STK_T_* (UHCI, OHCI, EHCI, xHCI). /xhci is
     * /usb under the box's name and sets Usb too. */
    int StkTick[4];         /* /uhci, /ohci, /ehci, /xhci               */
    int StkUntick[4];       /* /nouhci, /noohci, /noehci, /noxhci       */
    int Storage;            /* /storage: the USB storage drivers, 98 SE
                               only (record 26 section 6.5.9)          */
    int NoStorage;          /* /nostorage: left out, on any system      */
    int Faster;             /* /faster: XHCITR's "can run faster" notice
                               on for this computer (record 23 section
                               9.5 item 7)                              */
    int NoFaster;           /* /nofaster: off for this computer         */
    int Pfw;                /* /xhcipfw: XHCIPFW.VXD or .SYS ticked,
                               with the Thunderbolt part (design record
                               32 sections 8 and 11)                   */
    int NoPfw;              /* /noxhcipfw: it unticked                */
    int TbNet;              /* /tbnet: the networking box ticked (record
                               26 section 5.3.5, record 35 section 9.2)  */
    int Audio;              /* /audio: hosted USB audio and MIDI */
    int NoAudio;            /* /noaudio: leave out of this run */
    int NoTbNet;            /* /notbnet: it unticked                  */
    int NoPause;
    int SelfTest;
    int Devices;            /* /devices (record 24)                     */
    int Eject;              /* /eject                                   */
    INST_U32 EjectNum;      /* /eject N: N, 0 for none                  */
    char EjectId[INST_ID_CHARS];  /* /eject id=...: the instance id     */
    char Dir[INST_NAME_CHARS];
    char Log[260];
    char To[260];           /* /to <path>: the install directory, unasked */
    char From[260];         /* /from <dir>: the uninstall's relaunch from the
                               install directory (record 26 section 9.2) */
    int Console;            /* /console: INSTALL.BAT's word, the console's */
    int SetCount;
    int SetIndex[INST_MAX_SET];
    INST_U32 SetValue[INST_MAX_SET];
    char SetText[INST_MAX_SET][INST_TEXT_CHARS]; /* a text row's (49.38) */
    int SetShow;            /* /set /show [text]: the listing (49.38)    */
    char SetFind[INST_TEXT_CHARS];
} INST_OPTS;

/* The class driver sets with a box of their own on Windows 95 and NT 3.1 to
 * 4.0 (design record 0057, section 19). */
#define INST_SET_STOR   0
#define INST_SET_SER    1
#define INST_SET_PRN    2
#define INST_SETS       3
/* A set's box, its two switches, and the reserved setting name that says in
 * the install's record that the user left it out ("" for no set). */
const char *inst_set_label(int set);
/* The box itself on the Components page. The storage set's names UAS too. */
const char *inst_set_box(int set);
const char *inst_set_switches(int set);
const char *inst_set_off_name(int set);
/* What the plan says of a set that is taken away, and what to do first. */
const char *inst_set_away(int set);
/* 1 name is one of the reserved setting names. */
int inst_set_off_any(const char *name);
/* What the command line says of a set, the last switch counting: 1 ticked,
 * 0 not ticked, -1 nothing. */
int inst_set_switch(const INST_OPTS *o, int set);

/* XHCIINST /toomany's text (task 44.4; record 23 section 2): INSTALL.BAT's
 * refusal of a command line that reaches %9 on 98 SE and ME, said by the
 * console tool so that the batch file ends with its exit code, 1. Each
 * line within 79 columns (test_inst). */
#define INST_TOOMANY_TEXT \
    "Too many arguments for INSTALL.BAT on this Windows (eight at most, " \
    "seven\nafter /console; /set Name=Value counts as three). Run\n" \
    "TOOLS\\RDCUINST\\RDCUINST.EXE /dir 98-me with the same " \
    "arguments\ninstead, or use fewer arguments.\n"

/* Returns 0 with opts filled, 1 refused with why in err. */
int inst_parse_args(int argc, char **argv, INST_OPTS *opts, char *err,
                    size_t errCap);
typedef enum _INST_ARG_ROUTE {
    INST_ARGS_ORDINARY,
    INST_ARGS_HOSTED_95,
    INST_ARGS_HOSTED_NT
} INST_ARG_ROUTE;

int inst_parse_args_for_system(int argc, char **argv, INST_OPTS *opts,
                               char *err, size_t errCap, INST_ARG_ROUTE route);

#define INST_EXIT_DONE      0
#define INST_EXIT_REFUSED   1
#define INST_EXIT_FAILED    2
#define INST_EXIT_RESTART   3
#define INST_EXIT_STEPS     4
/* xHCI98 is installed, or whether it is could not be read: nothing
 * changed (design record 0002, section 6.3; maintainers: "Accept both"). */
#define INST_EXIT_XHCI98    5

int inst_exit_code(int refused, int failed, int restart, int steps);

/* The last line before the exit code, and the code it goes with (record 23
 * section 7.4): nothing changed (or /list) - "No changes were made.", the
 * code as it is; a change and a run that finished (0 or 3) - "Changes were
 * made. Please restart Windows now.", always 3; a change and a run that
 * did not finish (2 or 4) - "Changes were made, but not everything is
 * done ...", the code as it is; a change under a refusal's code (1) is
 * reported as failed part-way (2). Returns the final code. */
#define INST_FINAL_NO_CHANGES   0
#define INST_FINAL_RESTART      1
#define INST_FINAL_UNFINISHED   2
int inst_final(int changed, int list, int code, int *line);
/* A run of the xHCI98 tools alone (task 46.22, record 26 section 5.3.7):
 * a change and a run that finished with no restart flagged (0) - "Done. No
 * restart is needed.", 0; otherwise inst_final's. */
#define INST_FINAL_DONE         3
#define INST_FINAL_UPGRADE_DRIVER 4
int inst_final_tools(int changed, int list, int code, int *line);
enum { INST_HLPR_UNREAD, INST_HLPR_STOPPED, INST_HLPR_RUNNING };

typedef struct INST_HLPR_STATE {
    int Service;     /* 0 absent, 1 registered, 2 deleting, -1 unread */
    int BootConfig;  /* 1 correct, 0 incomplete or wrong, -1 unread */
    int Status;      /* INST_HLPR_ status; transitions are unread here */
    int Image;       /* 0 absent, 1 present, -1 unread */
    int HashValid;
    char Hash[65];
} INST_HLPR_STATE;

enum { INST_HLPR_UNCHANGED, INST_HLPR_LOAD, INST_HLPR_REPLACE };
int inst_hlpr_restart(const INST_HLPR_STATE *before,
                      const INST_HLPR_STATE *after, int replaced,
                      int installed);
int inst_hlpr_pending_device(int inf, int bound, unsigned long status,
                             unsigned long problem);
int inst_final_hlpr(int changed, int list, int code, int owed, int *line);
const char *inst_final_text(int line);

/* The window's Finish line: the unfinished one where no Steps page was
 * shown (stepsShown 0) points at the log; every other line as
 * inst_final_text. 98 SE and ME restart as every other system does, a
 * Stor98 update or the storage drivers' copy included (owner; record 26
 * section 5.9, draft 78). */
const char *inst_final_text_shown(int line, int stepsShown);

/* ---- installing beside Windows' own installer (record 23 section 5.8) ------------ */

/* The settle: CMP_WaitNoPendingInstallEvents asked with no wait every
 * INST_SETTLE_POLL_MS, and a signature of the devices below this package's
 * controllers read each time. Settled once nothing has been pending and the
 * signature has been read whole and has not moved for INST_SETTLE_QUIET_MS
 * - and, while a device is expected (a controller this run updated shows
 * no root hub yet, a device of the bus not configured yet), not before
 * ExpectMs. At LimitMs: pending is a timeout; not pending but not settled
 * (moving, or not readable whole) is unsteady. Never settled without the
 * quiet stretch. */
#define INST_SETTLE_POLL_MS     500UL
#define INST_SETTLE_QUIET_MS    3000UL

#define INST_SETTLE_WAIT        0   /* poll again                            */
#define INST_SETTLE_DONE        1   /* settled                               */
#define INST_SETTLE_TELL        2   /* poll again; say why the wait, once    */
#define INST_SETTLE_TIMEOUT     3   /* still pending at the limit            */
#define INST_SETTLE_FAILED      4   /* the question failed                   */
#define INST_SETTLE_UNSTEADY    5   /* not pending, never quiet, at the limit */

typedef struct _INST_SETTLE {
    INST_U32 LimitMs;       /* overall bound                              */
    INST_U32 TellMs;        /* pending this long: TELL, once              */
    INST_U32 ExpectMs;      /* how long an expected device is waited for  */
    INST_U32 QuietFrom;     /* when the quiet stretch began               */
    INST_U32 PendingFrom;   /* when the pending stretch began             */
    INST_U32 Sig;
    int Quiet;              /* in a quiet stretch                         */
    int Pending;            /* in a pending stretch                       */
    int Told;
    int Polls;
    int Moved;              /* pending seen, or the signature moved, or a
                               reading incomplete: something happened     */
} INST_SETTLE;

void inst_settle_init(INST_SETTLE *s, INST_U32 limitMs, INST_U32 tellMs,
                      INST_U32 expectMs);

/* One poll: nowMs since the settle began, pending 1 / 0 / -1 (the question
 * failed), sig the signature now and complete 1 when it was read whole,
 * expect 1 while a device is expected. */
int inst_settle_step(INST_SETTLE *s, INST_U32 nowMs, int pending,
                     INST_U32 sig, int complete, int expect);

/* The device tree as the settle reads it, through the configuration
 * manager's routines (or a test's): each returns INST_TREE_OK,
 * INST_TREE_NONE (CR_NO_SUCH_DEVINST: no child, no further sibling) or
 * INST_TREE_ERROR (anything else). Status's problem is only meaningful
 * with INST_DN_HAS_PROBLEM set, so the walk masks it. */
#define INST_TREE_OK            0
#define INST_TREE_NONE          1
#define INST_TREE_ERROR         2

#define INST_DN_STARTED         0x00000008UL
#define INST_DN_HAS_PROBLEM     0x00000400UL
#define INST_PROB_NOT_CONFIGURED 1UL
#define INST_PROB_REINSTALL     18UL

typedef struct _INST_TREE_OPS {
    void *Ctx;
    int (*Child)(void *ctx, INST_U32 dn, INST_U32 *child);
    int (*Sibling)(void *ctx, INST_U32 dn, INST_U32 *sibling);
    int (*Id)(void *ctx, INST_U32 dn, char *id, size_t cap);
    int (*Status)(void *ctx, INST_U32 dn, INST_U32 *status, INST_U32 *problem);
} INST_TREE_OPS;

/* The problem number as reported: 0 unless the status has a problem. */
INST_U32 inst_dn_problem(INST_U32 status, INST_U32 problem);

/* Diagnostics are independent of the signature and its walk limits. */
#define INST_SETTLE_SNAPSHOT    64
#define INST_SETTLE_NOTES       3
#define INST_SETTLE_LOG_MS      10000UL

typedef enum _INST_SETTLE_REASON {
    INST_SD_LOCATE, INST_SD_STATUS, INST_SD_CHILD, INST_SD_SIBLING,
    INST_SD_ID, INST_SD_DEPTH, INST_SD_NODES, INST_SD_APPEARED,
    INST_SD_DISAPPEARED, INST_SD_CHANGED, INST_SD_OTHER
} INST_SETTLE_REASON;

typedef struct _INST_SETTLE_ENTRY {
    INST_U32 IdHash;
    INST_U32 StateHash;
    char Id[INST_ID_CHARS];
} INST_SETTLE_ENTRY;

typedef struct _INST_SETTLE_SNAPSHOT_T {
    int Count;
    int Overflow;
    INST_SETTLE_ENTRY Entry[INST_SETTLE_SNAPSHOT];
} INST_SETTLE_SNAPSHOT_T;

typedef struct _INST_SETTLE_NOTE {
    INST_SETTLE_REASON Reason;
    char Id[INST_ID_CHARS];
} INST_SETTLE_NOTE;

typedef struct _INST_SETTLE_REPORT {
    unsigned Count;
    INST_SETTLE_NOTE Note[INST_SETTLE_NOTES];
} INST_SETTLE_REPORT;

typedef struct _INST_SETTLE_DIAG {
    INST_SETTLE_SNAPSHOT_T Snapshot[2];
    int Current;
    int HaveWhole;
    INST_U32 WholeSig;
    INST_SETTLE_REPORT Reading;
    INST_SETTLE_REPORT Last;
    char LastId[INST_ID_CHARS];
    int Logged;
    INST_U32 LogMs;
} INST_SETTLE_DIAG;

void inst_settle_diag_begin(INST_SETTLE_DIAG *d);
void inst_settle_diag_note(INST_SETTLE_DIAG *d, INST_SETTLE_REASON reason,
                           const char *id);
void inst_settle_diag_device(INST_SETTLE_DIAG *d, const char *id,
                             INST_U32 status, INST_U32 problem);
int inst_settle_diag_poll(INST_SETTLE_DIAG *d, int whole, INST_U32 sig,
                          INST_U32 nowMs);

/* The devnodes below dn into the signature *h (ids, started, problem);
 * *expect set for a device of the bus (USB\XHCI98_...) not configured yet
 * (Code 1 or 18). 1 when read whole; 0 when a reading failed or the walk
 * was cut short (a subtree below INST_TREE_DEPTH, more than
 * INST_TREE_NODES devnodes in *nodes): the signature is then not to be
 * trusted. */
#define INST_TREE_DEPTH         8
#define INST_TREE_NODES         2048
int inst_tree_sig(const INST_TREE_OPS *ops, INST_U32 dn, const char *parent,
                  int depth, INST_U32 *h, int *expect, int *nodes,
                  INST_SETTLE_DIAG *diag);

/* An install call that failed because Windows was installing the same
 * device at that moment (ERROR_SHARING_VIOLATION, 0x20, read on the 2000
 * leg): 1 when it is tried again after a settle; tries counts the busy
 * answers so far, this one included. */
#define INST_BUSY_TRIES         3
int inst_busy_retry(INST_U32 error, int tries);

/* 1 when a device a call would reach has had INST_BUSY_TRIES busy answers
 * already: the whole call is not made (one call reaches the whole id
 * group, a member that joined later included). */
int inst_busy_spent(const int *tries, int n);

/* A typed or pasted number (a range setting's box): 1 when text is one
 * or more decimal digits and nothing else, and fits 32 bits (*v the
 * number); 0 otherwise ("12abc", "abc", "", 4294967296). */
int inst_parse_dec(const char *text, INST_U32 *v);

#define INST_DEV_CAP_FIRST      1536
#define INST_DEV_CAP_NT         16384

/* The device list's capacity after cap entries filled it: twice cap, at
 * most max; cap itself when cap is max already or not positive. The NT
 * scan starts at INST_DEV_CAP_FIRST and grows to INST_DEV_CAP_NT; 98 SE
 * and ME stay at the first. */
int inst_dev_cap_next(int cap, int max);

/* Make room for entry count (zero-based), of size bytes. Start at first
 * for a NULL list or nonpositive capacity, then grow up to max. first
 * and size must be positive. Return 1 when there is room, 0 when full,
 * or -1 when allocation fails. On 0 or -1, list and capacity are kept. */
int inst_dev_room(void **list, int *cap, int count, int first, int max,
                  size_t size);

/* A parent's job and the devices below it (98 SE update over 3.0.0.0 with
 * an external hub: the root hub's reinstall restarted it, its
 * hub was gone for about four seconds, and the hub's job, made at once,
 * found it not present). A parent is a controller or a device of the bus
 * (root hub, hub, composite entry): its job may restart the devices below
 * it. Outcomes are INST_DI_OUT_* (NT's install call mapped onto them). */
int inst_parent_kind(const char *instanceId, int controller);

/* 1 when the tree settles before the next job of the same pass: the job
 * just made was a parent's, it reached its device (not absent, not
 * refused), and another job of the pass follows. */
int inst_settle_after_job(int parent, int outcome, int more);

/* 1 when a job that found its device not present is made once more after
 * a settle: a parent's job ran earlier in this run (parentJobs), and this
 * device has not been tried again yet (retries). A device that is still
 * not present then is "not present"; one settle is all it costs. */
int inst_absent_retry(int outcome, int parentJobs, int retries);

/* Windows 2000 after a tunnel port's first filter install succeeded in
 * this run (owner): a device of the connection manager's INFs
 * (inf INST_INF_CM or INST_INF_CMF) that is gone, or at Code 12, is waiting
 * for the restart - read on the 2000 leg, all started after it - not a
 * failure. 1 when it is so. */
int inst_tunnel_restart(int win2000, int filterInstalled, int inf, int gone,
                        INST_U32 problem);

/* A device's state as the results print it: "xhci98 3.0.0.0, started",
 * "no driver, problem code 28", "xhci98 2.3.1.0, not started". A device
 * with a problem code is never called started. */
void inst_state_text(char *out, size_t cap, const char *service,
                     const char *version, int started, INST_U32 problem);

/* 1 when SetupCopyOEMInf's answer (a name, or a path whose last part is the
 * name) is the oem*.inf found byte-identical before the call, from a local
 * copy this run did not make: staged already, which is no change. */
int inst_staged_again(int hadIdentical, int copiedNow, const char *before,
                      const char *answer);

/* The confirmation question: devices to change, else option values to
 * write, else neither; nt 0 for 98 SE and ME (the copy and DevicePath);
 * unsure 1 when an entry listed apart may still need a step (98 SE and
 * ME, record 23 section 6.3): then no claim that every device is current. */
const char *inst_confirm_text(int runs, int writes, int nt, int unsure);

/* The window's Summary headline (matrix N1): runs, a device
 * installed or updated; writes, a setting the pages chose (the drivers'
 * or Stor98's); other, any other change the page lists (a component
 * added, the install folder moved). "Every device is current" only when
 * nothing at all changes. */
const char *inst_summary_head(int runs, int writes, int other, int nt);

/* XhciCmMode 0 turns the Thunderbolt 3 and USB4 support off (owner: a wheel
 * turned it off unnoticed on real hardware): 1 when
 * the value written is that one, so the Summary and the console say
 * instCmOffText. */
int inst_cm_mode_off(const char *name, INST_U32 value);

extern const char instCmOffText[];

/* ---- the uninstall's selection and order (record 23 section 9.2) ---------------------- */

/* 1 when the service is one of this package's (xhci98, rdcuas, xhcicm). */
int inst_own_service(const char *service);

/* The removal rank: lower goes first. -1 when the devnode is not removed. */
/* 1 for an instance id under the connection manager's own enumerator,
 * XHCICM\ (the network adapter, record 35 sections 6.1 and 9.5). */
int inst_cm_child_id(const char *instanceId);
int inst_remove_rank(const char *instanceId, const char *service,
                     int filterPresent);

/* The NT uninstall's rank (record 23 section 9.2): inst_remove_rank's, but
 * a root hub after the controllers (6): on 8.1 and 10 a root hub removed
 * under its running controller came straight back, the controller
 * reporting it again (run-43-24, the first uninstall on 8.1 and 10),
 * and the controller's own
 * removal takes it with it. Rank a UAS unit at 0 only when the caller
 * selects it for phantom cleanup. 98 SE and ME keep inst_remove_rank's
 * order. */
int inst_remove_rank_nt(const char *instanceId, const char *service,
                        int uasPhantom);
#define INST_REMOVE_RANK_NT_MAX 6

/* The driver-store check's reading of one source file (record 23 section
 * 5.7): same is same_file3's answer (1 equal, 0 different, -1 a side not
 * read), pkgState and storeState file_state's (1 there, 0 absent, -1 not
 * readable), name the file's. A file the package holds and the stored
 * package lacks is skipped only when no NT install can stage it - a 98 SE
 * and ME port driver or VxD, .mpd or .vxd (run-43-24, the stor98.mpd
 * check on NT; no NT INF names one since the family layout, so this is
 * a guard); any other file the store lacks is unread, and blocks as
 * one. trap_scan and store_matches both take this verdict. */
#define INST_STORE_EQUAL   0
#define INST_STORE_DIFFERS 1
#define INST_STORE_UNREAD  2
#define INST_STORE_SKIP    3
int inst_store_verdict(const char *name, int same, int pkgState,
                       int storeState);

/* The uninstall's step for a tunnel port it filtered (record 23 section
 * 9.2 step 1): present, it is given back to Windows' own driver; not
 * present with no other filter left once xhcicm is off, its entry is
 * removed (revision 43; run-43-24, the uninstall waiting for every
 * filtered port); not present with another
 * filter left, the run stops as before, since removing the entry would
 * drop that filter with it. */
#define INST_PORT_GIVE_BACK 1
#define INST_PORT_REMOVE    2
#define INST_PORT_WAIT      3
int inst_port_step(int present, int otherFilters);

/* ---- the Thunderbolt and USB4 device viewer and eject (record 24) ------------- */

/* The filter INF's model ids (src\cm\xhcicmf.inf), the candidate tunnel
 * ports: the host suite checks the table against the INF both ways. */
extern const char *const instTbPortIds[];
extern const int instTbPortIdCount;

/* 1 when the hardware id list holds one of instTbPortIds. */
int inst_tb_candidate(const char *hw, size_t hwBytes);

/* Record 24 section 4.3's host functions: inst_tb_is_nhi - the service
 * xhcicm, or an id of class 0880 or 0C0340; inst_tb_is_usbhc - an id of
 * class 0C03 (a USB host controller) that is not an NHI. */
int inst_tb_is_nhi(const char *hw, size_t hwBytes, const char *compat,
                   size_t compatBytes, const char *service);
/* 1 when an id of the list has CC_<cls...> at a field start. */
int inst_msz_has_class(const char *msz, size_t bytes, const char *cls);
int inst_tb_is_usbhc(const char *hw, size_t hwBytes, const char *compat,
                     size_t compatBytes, const char *service);

/* Windows 98's PCI instance ids (runs/run-39.md): the last component is
 * BUS_bb&DEV_dd&FUNC_ff on bus 0, else the devfn path in hex, leaf first,
 * ending with the root bus. inst_id_location: 1 with bus 15:8, device 7:3,
 * function 2:0 for the BUS_ form. inst_id_path: 1 with up to `room` path
 * elements for the path form. */
int inst_id_location(const char *id, INST_U32 *bdf);
int inst_id_path(const char *id, unsigned char *path, int *count, int room);

/* 1 when a 98 instance id names the member at `bdf` whose record path is
 * path[0..pathCount-1] (pathCount 0: unknown, so only the BUS_ form can
 * match). */

int inst_tb_loc_match(const char *id, INST_U32 bdf, const unsigned char *path,
                      int pathCount);

/* The status record (src\cm\cm_status.h). */
INST_U32 inst_get32(const unsigned char *b, size_t offset);

/* 1 when the record's magic, version, sizes and counts check, for `n`
 * bytes read. */
int inst_st_check(const unsigned char *b, size_t n);

/* Diagnostic only (record 24 section 3.3): 1 when the boot time a record
 * implies (its system time less its uptime) is within five minutes of the
 * one the tool computes (now less the tick count). Times are FILETIME
 * words (100 ns since 1601). Currency is the echo's, never this. */
int inst_st_fresh(INST_U32 recUptimeS, INST_U32 recTimeLo, INST_U32 recTimeHi,
                  INST_U32 nowLo, INST_U32 nowHi, INST_U32 tickMs);

/* The echo check (record 24 section 3.3): 1 when the record answers the
 * ask the tool wrote (a nonzero ask equal to the echo at offset 124). */
int inst_st_confirmed(const unsigned char *b, INST_U32 ask);

/* The watch after an NT eject (record 24 section 5.2): 1 when record b
 * may stand as read just now - it echoes lateAsk, an ask written late in
 * the watch (nonzero), read no more than INST_WATCH_ASK_MAX_MS after that
 * ask was written (sinceAskMs: from a time taken before the write to one
 * taken after the read), and its stage is
 * active (CM_ST_STAGE_ACTIVE at offset 32). The record is a registry
 * value rewritten only on a change, so an echo of the ask made before the
 * call proves nothing about the time since, and an echo of the late one
 * nothing about a read made long after it (the tool descheduled). */
#define INST_WATCH_ASK_MAX_MS   6000UL
int inst_watch_current(const unsigned char *b, INST_U32 lateAsk,
                       INST_U32 sinceAskMs);

/* A walked tree, nodes in walk order (a parent before its children),
 * parent[i] -1 for the root (record 24 section 4.3).
 * inst_tb_protect: prot[i] set for every NHI and its ancestors, and for a
 * USB host controller whose grandparent is an NHI's grandparent.
 * inst_tb_units: unitOf[i] the index of the unit node i belongs to (i
 * itself for a unit: a child of a verified port that is not itself one),
 * or -1. inst_tb_unit_blocked: 1 when unit u's subtree holds a protected
 * node. */
void inst_tb_protect(const int *parent, const int *isNhi, const int *isUsbHc,
                     int n, int *prot);
void inst_tb_units(const int *parent, const int *verified, int n,
                   int *unitOf);
int inst_tb_unit_blocked(const int *unitOf, const int *prot, int n, int u);

/* The outcomes of an eject, with their exit codes (record 24 sections 7
 * and 8.2). */
#define INST_EJ_DONE            0   /* stopped: exit 0                       */
#define INST_EJ_VETO            1   /* refused by Windows: exit 4            */
#define INST_EJ_CHANGED         2   /* the list changed: exit 1              */
#define INST_EJ_UNSUPPORTED     3   /* the call is not offered: exit 1       */
#define INST_EJ_RIGHTS          4   /* access denied: exit 1                 */
#define INST_EJ_FAILED          5   /* failed after acceptance, or unknown: 2 */
int inst_eject_code(int outcome);

#define INST_CR_INVALID_DEVNODE         0x05UL
#define INST_CR_NO_SUCH_DEVNODE         0x0DUL
#define INST_CR_REMOVE_VETOED           0x17UL
#define INST_CR_ACCESS_DENIED           0x33UL
#define INST_CR_CALL_NOT_IMPLEMENTED    0x34UL

/* 98 SE and ME: the outcome of a query-remove that was not accepted, and
 * its text. */
int inst_eject9x_query(INST_U32 cr, const char **text);

/* NT: the outcome of CM_Request_Device_EjectA's answer and its text; for a
 * veto, `vetoType` (PNP_VETO_TYPE) chooses the text, and *withName says
 * whether the text takes the veto name (one %s). */
int inst_eject_nt(INST_U32 cr, INST_U32 vetoType, const char **text,
                  int *withName);

#define INST_CR_INVALID_FLAG            0x04UL

/* NT: 1 for a unit not marked removable now - its capabilities were read
 * and say neither Removable nor SurpriseRemovalOK, whatever the cause (the
 * first plug of a device Windows has not seen behind a tunnel, a stack
 * rebuilt since, roadmap EJRB.1): Safely Remove Hardware does not list
 * it. */
int inst_unit_not_marked(int capsKnown, INST_U32 caps);

/* 98 SE and ME: the line a unit's devnode status gives (design record 24
 * section 4.3, revision 9): whether Windows has DN_REMOVABLE (0x4000) on
 * it, never who set it - 98 SE and ME set the bit on nearly every devnode
 * of a dynamically loaded driver, the host bridge's and root devices'
 * included, so the connection manager's own mark usually finds it set
 * already (record 34 section 3.3.7). `sentence`: 1 for the USB
 * Tree's sentence, 0 for the install tool's clause. */
#define INST_DN_REMOVABLE_BIT   0x00004000UL
const char *inst_removable_9x_text(INST_U32 status, int sentence);

/* NT: an eject routine's answer as the outcome tables read it. Windows XP
 * answers a vetoed CM_Request_Device_EjectA with CR_SUCCESS and the veto
 * type set, so a veto type other than PNP_VetoTypeUnknown (0) turns
 * success into CR_REMOVE_VETOED. The caller sets the type to 0 first. */
INST_U32 inst_eject_cr(INST_U32 cr, INST_U32 vetoType);

/* NT: what follows CM_Request_Device_EjectA's answer (through
 * inst_eject_cr) for a unit (record 24 section 7.2). notMarked: from
 * inst_unit_not_marked; mayRemove: 0 when the caller is known to lack
 * the right the fallback needs (an unelevated token on Vista and 7). For
 * a unit not marked removable, Windows' refusal as an illegal request
 * leads to CM_Query_And_Remove_SubTree - the same query-remove and
 * remove, a veto still stopping it - and a rights refusal to
 * inst_admin_text. */
#define INST_NT_ANSWER      0   /* the answer is the outcome: inst_eject_nt */
#define INST_NT_FALLBACK    1   /* ask CM_Query_And_Remove_SubTree         */
#define INST_NT_ADMIN      2   /* refuse: inst_admin_text, exit 1        */
int inst_eject_nt_step(INST_U32 cr, INST_U32 vetoType, int notMarked,
                       int mayRemove);

/* NT: the outcome of CM_Query_And_Remove_SubTree's answer (through
 * inst_eject_cr) and its text, as inst_eject_nt, except that a rights
 * refusal gives inst_admin_text (exit 1) and CR_CALL_NOT_IMPLEMENTED
 * inst_not_removable_text (exit 4, nothing changed). */
int inst_eject_nt_removal(INST_U32 cr, INST_U32 vetoType, const char **text,
                          int *withName);

/* The fallback's flags: CM_REMOVE_UI_NOT_OK | CM_REMOVE_NO_RESTART, which
 * 2000, XP, Vista and 7 accept. inst_removal_retry: 1 when an answer of
 * CR_INVALID_FLAG to `flags` is to be asked again with
 * CM_REMOVE_UI_NOT_OK alone (that refusal changes nothing). */
#define INST_REMOVE_UI_NOT_OK       0x00000001UL
#define INST_REMOVE_NO_RESTART      0x00000002UL
int inst_removal_retry(INST_U32 cr, INST_U32 flags);

/* The refusal for a unit not marked removable when the caller lacks the
 * right the fallback needs: exit 1, nothing changed. Promises nothing of
 * a re-plug. */
const char *inst_admin_text(void);

/* The system's kind (record 23 sections 4.3 and 4.5, revisions 13 and
 * 27): a full target; Windows 8, 8.1 and 10 below build 22000 (Server
 * 2016 to 2022 among them) for the connection manager, the USB drivers
 * opt-in; or refused, Windows 11 (10.0 from build 22000) among them.
 * nt and the version as RtlGetVersion (or GetVersionEx before 8) reads
 * them; build is the build number's low word. */
#define INST_OS_REFUSED     0
#define INST_OS_FULL        1
#define INST_OS_CMONLY      2
#define INST_OS_BUILD_W11   22000UL
int inst_os_kind(int nt, INST_U32 major, INST_U32 minor, INST_U32 build);
const char *inst_os_name(int nt, INST_U32 major, INST_U32 minor,
                         INST_U32 build);

/* The Welcome page's system line, "Windows: <name> (<major>.<minor>.<build>
 * <csd>), <arch>": csd (szCSDVersion) with its spaces trimmed, and left out
 * when blank (98 SE's " A " reads "(4.10.2222 A)"). */
void inst_os_line(char *out, size_t cap, const char *name, INST_U32 major,
                  INST_U32 minor, INST_U32 build, const char *csd,
                  const char *arch);

/* Record 26 section 5.3.9: on Windows 8, 8.1 and 10 the USB
 * drivers are opt-in (/usb, the window's box), but over an install whose
 * controllers xhci98 already runs (installed: a devnode's service is
 * xhci98) they are in the run as on every other system, so an update
 * updates them, /cmonly leaving them out: the usbOpt inst_usb_decide
 * takes. */
int inst_usb_opt(int osKind, int usbOpt, int cmOnly, int installed);
/* 1 when a devnode is a present xHCI controller (PCI\CC_0C0330) whose
 * service is xhci98: the "installed" inst_usb_opt takes. A phantom
 * devnode or a hub never counts. */
int inst_usb_runs_ctrl(const char *service, int present, int controller);
/* The USB drivers (xhci98.sys, rdcuas.sys; record 23 section 4.5): 1 in
 * the run, 0 left out, -1 refused (why in *refusal). *offered: the window's
 * box can be unticked. */
int inst_usb_decide(int osKind, int nt, int haveCm, int cmOnly, int usbOpt,
                    int *offered, const char **refusal);

/* The Components page's warnings (record 26 section 5.3.1, task 43.43): a
 * box ticked, or the USB drivers unticked, where it does not apply. is98se,
 * is9x (98 SE or ME), is8 (8 or 8.1); usb, stor, s98 the boxes as ticked. */
#define INST_CW_STOR        0x01UL  /* the 98 SE storage pack elsewhere  */
#define INST_CW_CMALONE     0x02UL  /* 98 SE, ME: the CM alone           */
#define INST_CW_USB8        0x04UL  /* 8, 8.1: the USB drivers           */
#define INST_CW_NOCM8       0x10UL  /* 8, 8.1: no connection manager     */
#define INST_CW_INTELTB     0x20UL  /* over Intel's Thunderbolt driver   */
#define INST_CW_TOOLS9X     0x40UL  /* 98 SE, ME: the tools alone (46.22)*/
#define INST_CW_TAKEOVER    0x80UL  /* another manufacturer's driver replaced on
                                       a controller (record 23 section
                                       5.4.2, task 49.44); set by the
                                       engine, not inst_comp_warnings  */
/* tb: the Thunderbolt component ticked; intel: Intel's Thunderbolt driver
 * runs a controller (record 23 section 8.5.1). */
INST_U32 inst_comp_warnings(int is98se, int is9x, int is8, int haveCm,
                            int usb, int stor, int s98, int tb, int intel);
/* Every warning of the set, one paragraph each in that order, separated by
 * a blank line; dir the install folder. "" for none. */
void inst_comp_warn_text(INST_U32 set, const char *dir, char *out,
                         size_t cap);
/* text (paragraphs; a newline ends a line) wrapped into lines of at most
 * width characters, lead included, each line starting with lead and ending
 * with a newline; the length written. The Components warnings are rendered
 * at INST_WARN_COLUMNS (record 26 section 5.3.2). */
#define INST_WARN_COLUMNS   78
size_t inst_wrap_lines(const char *lead, const char *text, size_t width,
                      char *out, size_t cap);

/* ---- The takeover (record 23 section 5.4.2, record 26 section 5.3.10;
 * roadmap-usb4 task 49.44, owner): an xHCI controller another
 * manufacturer's driver runs, replaced behind a box unticked by default or
 * /takeover. ---- */

/* 1 when a present xHCI controller whose service is service is one the
 * takeover covers: a service, not xhci98, and not Windows' own USBXHCI on
 * 8, 8.1 and 10 (record 26 section 5.3.1 case 3a's). nt 0 (98 SE, ME): 0. */
int inst_take_candidate(int nt, int osKind, const char *service);

/* What the plan does with a candidate. */
#define INST_TAKE_OFF       0   /* the choice off: "Skip (other driver)"  */
#define INST_TAKE_YES       1   /* replaced                               */
#define INST_TAKE_BOOTDISK  2   /* the Windows disk is below it           */
#define INST_TAKE_BOOTUNK   3   /* where that disk is cannot be read:
                                   replaced, with a warning (owner)       */
#define INST_TAKE_STOPPED   4   /* an earlier takeover of the run failed  */
/* chosen: the box or /takeover; bootPath: inst_boot_path_has's answer for
 * the controller (1 below it, 0 not, -1 unread); stopped: an earlier
 * takeover of this run failed. */
int inst_take_reason(int chosen, int bootPath, int stopped);
/* The plan's row for a candidate by its reason; console adds the switch's
 * name to the replacement's row. */
const char *inst_take_row_text(int reason, int console);
/* 1 when the reason replaces the driver (INST_TAKE_YES, INST_TAKE_BOOTUNK). */
int inst_take_runs(int reason);
/* 1 when a candidate would be replaced with the choice on (bootPath and
 * stopped as inst_take_reason's). */
int inst_take_able(int bootPath, int stopped);
/* The count the texts that announce a replacement name (the console's hint,
 * the window's box): the candidates, or 0, the texts not shown, when no
 * candidate can be replaced (able: those inst_take_able admits). */
int inst_take_said(int candidates, int able);
/* The chosen argument a candidate's inst_take_reason gets: chosen (the box
 * or /takeover, the USB drivers in the run) and, once the run has begun
 * (locked), only for a candidate the warning covered (warned), so one a
 * later reading finds stays "Skip (other driver)". */
int inst_take_offered(int chosen, int locked, int warned);
/* INST_TAKE_BOOTUNK's words: result 0 the warning's paragraph naming the
 * controller (no newline), 1 the result's line under "Replaced ..." (with
 * its newline). */
void inst_take_bootunk_text(const char *name, int result, char *out,
                            size_t cap);
/* The warning's one paragraph for every such controller: names[0..n-1],
 * at most INST_TAKE_NAMES_SAID by name, the rest counted, so the text is
 * bounded whatever n is (1: inst_take_bootunk_text's). */
#define INST_TAKE_NAMES_SAID    3
void inst_take_bootunk_many(const char *const *names, int n, char *out,
                            size_t cap);

/* The system-dependent refusal of /takeover, or NULL: 98 SE and ME, and 8,
 * 8.1 and 10 without /usb. (/cmonly and the uninstall's are the parser's,
 * inst_parse_args.) */
const char *inst_take_switch(int nt, int osKind, int usbOpt);

/* The console's one line when /takeover is absent and n candidates are
 * found (n >= 1), with its newline. */
void inst_take_hint(int n, char *out, size_t cap);
/* The window's box for n candidates, and its sentence: service the one
 * service all n run, or NULL when they differ (or it is too long to say). */
void inst_take_box_text(int n, char *out, size_t cap);
void inst_take_line_text(int n, const char *service, char *out, size_t cap);
/* The longest service name the sentence says by name. */
#define INST_TAKE_NAME_MAX  24

/* The results' lines (each ends with a newline): ok 1 "Replaced ...", 0
 * "Could not replace ..."; filters, the devnode's filter names joined by
 * ", " (NULL or "" none), said only after a replacement. */
void inst_take_result_text(int ok, const char *service, const char *name,
                           const char *filters, char *out, size_t cap);

/* The uninstall's line for a recorded controller (with its newline). */
#define INST_TAKE_BACK_GIVEN    0   /* bound to service, not this package's */
#define INST_TAKE_BACK_NONE     1   /* present with no driver               */
#define INST_TAKE_BACK_LATER    2   /* not present, or unreadable           */
#define INST_TAKE_BACK_SETUP    3   /* present, Windows' installs unsettled */
void inst_take_back_text(int kind, const char *name, const char *service,
                         char *out, size_t cap);

/* The kind of a recorded controller's line (record 23 section 5.4.2),
 * from that controller's own reading: settled 1 when Windows' installs
 * settled (one answer for all the recorded controllers); present 1 when
 * the controller was found; svcRead the Service value's read (1 read, 0
 * absent, below 0 unreadable) and service the value; problem its problem
 * code (inst_dn_problem; INST_TAKE_PROB_UNREAD when the status was not
 * read). A controller on a driver not this package's, not waiting to be
 * set up, is GIVEN whatever the settle; one with no driver is SETUP while
 * Windows has not finished (the XP Found New Hardware case) and NONE once
 * it has; one at Code 1 or 18 is SETUP; one whose status was not read is
 * LATER unless the settle ended. */
#define INST_TAKE_PROB_UNREAD   0xFFFFFFFFUL
int inst_take_back_kind(int settled, int present, int svcRead,
                        const char *service, INST_U32 problem);

/* The record HKLM\Software\xhci98\Takeover: one REG_SZ per controller,
 * named by its instance id, "<state>;<service>;<InfPath>". */
#define INST_TAKE_KEY_NAME  "Takeover"
#define INST_TAKE_ATTEMPT   "attempt"
#define INST_TAKE_DONE      "done"
/* 1 composed, 0 it does not fit cap or a field holds ';'. */
int inst_take_rec_text(const char *state, const char *service,
                       const char *infPath, char *out, size_t cap);
/* 1 parsed (state attempt or done, service not empty), 0 not. */
int inst_take_rec_parse(const char *data, char *state, size_t stateCap,
                        char *service, size_t serviceCap, char *infPath,
                        size_t infCap);

/* 1 when this kind of system takes rdcuas.sys at all (owner;
 * design record 13 section 6.13.10): 98 SE, ME and 2000 to 7. On 8, 8.1
 * and 10 (INST_OS_CMONLY) Windows' own UASPStor runs UAS disks through
 * the bus, so rdcuas.inf is neither staged nor installed and an rdcuas
 * an earlier release bound there is neither updated nor removed: the
 * UAS driver is out of the run, its box unticked and greyed. */
int inst_uas_here(int osKind);

/* 2000 to 7 (owner): a devnode not present now that runs
 * rdcuas is updated too, by model selection from the staged INF, since
 * an update by hardware id reaches present devices alone. 1 when one is
 * owed: NT, a system that takes rdcuas, the UAS driver in the run and
 * its group's verdict OK, the devnode not present, its service rdcuas
 * and its DriverVersion read - older than pkg, or with force equal or
 * newer (as inst_action_runs). */
int inst_uas_absent_runs(int nt, int osKind, int uasInRun, int groupOk,
                         int present, const char *service, int versionState,
                         const INST_U32 version[4], const INST_U32 pkg[4],
                         int force);

/* Windows 8 and 8.1 (task 43.29, owner; record 26 section
 * 5.3.1 case 3a; out of use since 3.4.1.0, where inst_uas_here keeps
 * rdcuas.inf out of the run on that kind): rdcuas.inf was staged but never forced, so Windows' own
 * UAS driver stays the default unless the test certificate is trusted
 * (then Windows may rank rdcuas above it). A UAS disk with no driver is left for
 * Windows (INST_ACT_WINDOWS); one on another driver stays foreign; one
 * already on rdcuas (the user's own pick) is kept current. Any other
 * system, or kind: the action as given. */
int inst_uas_nt6_action(int osKind, int action);

/* The step when that routine is not implemented either: exit 4, nothing
 * changed. */
const char *inst_not_removable_text(void);

/* 98 SE and ME: the outcome of the removal that follows an accepted
 * query, and its text (record 24 section 7.1 item 4). */
int inst_eject9x_remove(INST_U32 cr, const char **text);

/* The advice after a successful eject (record 24 section 5.4):
 * INST_UNPLUG_NOW only when the walk after it was whole, no other unit
 * behind the port is still running, the unit was a single storage
 * function (singleFunction: no PCI function below it, not a bridge or a
 * USB controller, of class 01), and the router's USB3 tunnel is known to
 * be none (usb3: CM_ST_TUN_* of a confirmed record, 5 when unknown). */
#define INST_UNPLUG_NOW     0
#define INST_UNPLUG_OTHERS  1
#define INST_UNPLUG_CHECK   2
#define INST_UNPLUG_RESTARTED 3 /* the ejected unit started again: exit 4 */
int inst_unplug_kind(int walkWhole, int othersLeft, int singleFunction,
                     INST_U32 usb3);
/* The text of a kind, for the tool the user is in (roadmap 43.8): only
 * INST_UNPLUG_RESTARTED's differs, naming how to eject again. */
#define INST_TOOL_CONSOLE   0   /* XHCIINST /eject */
#define INST_TOOL_TREE      1   /* the xHCI98 USB Tree */
const char *inst_unplug_text(int kind, int tool);

/* The USB3 tunnel of the one router behind an active port of a checked
 * status record (inst_st_check): CM_ST_TUN_*, 5 when the port is not an
 * active member or not exactly one router is behind it. */
INST_U32 inst_port_usb3(const unsigned char *rec, INST_U32 portBdf);

/* The PCIe tunnel to tunnel port portBdf as a status record shows it, for
 * the watch after an NT eject (record 24 section 5.2): CLOSED when a
 * router entry naming that bridge reads "torn down after an eject", NAMED
 * when an entry names it and none reads so; otherwise UNMAPPED when
 * portBdf is an active member of the set (CM_ST_O_PORTS, so not a chain
 * port) and a router on a host USB4 port (CM_ST_KIND_USB4_PORT) with its
 * PCIe tunnel up or kept from the start has no tunnel port known
 * (CM_ST_UNKNOWN), UNNAMED otherwise; the deeper routers' entries (kids,
 * links) are not read for UNMAPPED. A router entry
 * names its tunnel port only once the connection manager knows which
 * bridge the router's port reaches (record 22 section 7.6: router-named
 * or learned); without that the eject's teardown has no port to close
 * (u4.eject.unmapped), and the tunnel stays up until the unplug, which
 * inst_pcie_unbound_text says. */
#define INST_PCIE_UNNAMED   0
#define INST_PCIE_NAMED     1
#define INST_PCIE_CLOSED    2
#define INST_PCIE_UNMAPPED  3
int inst_port_pcie(const unsigned char *rec, INST_U32 portBdf);
const char *inst_pcie_unbound_text(void);

/* At the end of the watch, not seen closed: 1 when inst_pcie_unbound_text
 * is the line, 0 for the plain one. `before` is inst_port_pcie of the
 * record read immediately before the eject's call, with the unit present
 * behind portBdf: its router was then on a host port and, no entry
 * naming portBdf, it is the one whose tunnel port is not known - so
 * UNMAPPED there is the unit's own port unbound. The line also needs no
 * read of the watch naming the port (everNamed 0) and the last read,
 * made at the watch's last step and shown current (lastFresh 1:
 * inst_watch_current for XHCIINST's record, tr_query_watch_current for
 * XHCITR's answer), UNMAPPED still. A watch whose reads stopped, whose
 * last reading could not be shown current, or whose last record held no
 * such router, keeps the plain line. */
int inst_pcie_unbound(int before, int everNamed, int lastFresh, int last);

/* XHCIINST's watch at its bound: inst_pcie_unbound with the last read's
 * record `rec` (0 when that read failed or was not this run's) judged by
 * inst_watch_current as of the decision. lateAt is the tick count taken
 * before the late ask lateAsk was written, decideAt the one taken at the
 * decision, after the read: a record read in time but decided on past
 * INST_WATCH_ASK_MAX_MS (the tool descheduled between) is not current,
 * as XHCITR measures its answer's age at the decision too. */
int inst_watch_last(int before, int everNamed, const unsigned char *rec,
                    int last, INST_U32 lateAsk, INST_U32 lateAt,
                    INST_U32 decideAt);

/* Before the eject (roadmap 43.8): 1 when the confirmation carries
 * inst_eject_remind_text, i.e. when the unit as it is now would not get
 * INST_UNPLUG_NOW after it. */
int inst_eject_remind(int singleFunction, INST_U32 usb3);
const char *inst_eject_remind_text(void);

/* ---- the Thunderbolt 3 / USB4 question (record 23 section 8.5) ---------------- */

/* Where the local copy keeps the tunnel-port filter's INF, relative to it
 * (the shape of 3.3.0.0's flavour directories, kept by record 36 section
 * 6.1): nt\xhcicmf.inf for x86, xhcicmf.inf, beside xhcicm.inf and
 * xhcicm.sys, for x64. The download ships it as cm\xhcicmf.inx (record 36
 * section 3.2). inst_cmf_pnf is the device installer's precompiled copy of
 * it, and inst_cmf_where the place as the run's text names it for Have
 * Disk: the local copy's, since no wizard takes an .inx. */
const char *inst_cmf_rel(int arch);
const char *inst_cmf_pnf(int arch);
const char *inst_cmf_where(int arch);

/* ---- the download by Windows family (record 36) ------------------------- */

/* The three family folders of the download: 98-me (98 SE and ME), nt-x86
 * (32-bit 2000 to 10) and nt-x64 (XP x64 and Server 2003 x64, Vista to 10
 * x64). The fourth and fifth are the older systems' folders under
 * rdc-winwdm, 95 (Windows 95) and nt3-4 (NT 3.1 to 4.0), which replace the
 * one folder of design record 0053, section 11 (maintainers: "95\ and
 * nt3-4\ (Recommended)"): read by their own install routes, never by
 * inst_family. */
#define INST_FAM_9X         0
#define INST_FAM_NT86       1
#define INST_FAM_NT64       2
#define INST_FAM_95         3
#define INST_FAM_NT34       4
#define INST_FAM_COUNT      5

/* The family of a system: nt 0 on 98 SE and ME (x86 only). */
int inst_family(int nt, int arch);
/* Its folder's name, "98-me", "nt-x86", "nt-x64", "95" or "nt3-4"; NULL for
 * another fam. */
const char *inst_family_dir(int fam);
/* The family whose folder name is name (without case), or -1. */
int inst_family_of_dir(const char *name);

/* One file of the local copy (record 36 section 6.2): its name there,
 * relative to the copy (Local, the shape of 3.3.0.0's flavour
 * directories), and its path in each family folder of the download, NULL
 * where that family does not carry it. The table is held against
 * package-common.ps1's $script:FamilyLayout by the packager's self-test. */
typedef struct _INST_PKG_FILE {
    const char *Local;
    const char *Fam[INST_FAM_COUNT];
} INST_PKG_FILE;

#define INST_PKG_FILE_MAX 88
extern const INST_PKG_FILE instPkgFiles[];
extern const int instPkgFileCount;

/* The path in family fam's folder of the local name local (without case),
 * or NULL when the family does not carry it or the table has no such
 * name. */
const char *inst_pkg_rel(int fam, const char *local);
#define INST_9X_OFFER_DIR "USBDRV\\98-ME"
int inst_pkg_offer_file(const char *rel);
const char *inst_pkg_9x_offer_leaf(const char *rel);
int inst_pkg_9x_offer_unique(const INST_PKG_FILE *files, int count);
const char *inst_pkg_stage_rel(const char *rel, char *staged, size_t cap);
int inst_pkg_offer_devicepath(const char *list, const char *dir,
                              const char *file, int add, char *out, size_t cap);
const char *inst_pkg_local_rel(int fam, const char *local);
/* Where a table path is in the extracted download, from the package root:
 * a USBDRV\uas\<family>\ path is the family folder's, <family>\, where the
 * UAS set sits beside rdcuxhci.inf (design record 0072, section 2.2); the
 * table keeps its USBDRV\uas\ names for the install folder's copies,
 * journals and offers. Any other path is returned as it is. */
#define INST_UAS_OFFER_PREFIX "USBDRV\\uas\\"
const char *inst_pkg_src_rel(const char *rel);
/* 1 when a family folder holding a file of this path (relative to it, any
 * case) is not this release's layout: a stor98w9.inf, an nt\ file, or a
 * filter INF under its installed name (record 36 section 6.4). */
int inst_pkg_foreign(const char *rel);

/* Whether the run installs and stages the Thunderbolt driver (xhcicm.inf,
 * the filter INF, xhcicm.sys). haveCm: the package carries it; nhiPresent:
 * a device xhcicm.inf matches is present. Returns the decision when no
 * question is asked (*ask 0), else 0 with *ask 1 and *defaultYes the
 * answer Enter gives:
 *   no driver in the package     no question, not included;
 *   /thunderbolt                 no question, included;
 *   /yes, /list                  no question, the default: no;
 *   otherwise                    asked, default no, present or not (owner:
 *   the support is experimental
 *                                and ticked only on purpose; nhiPresent
 *                                is said, it no longer decides).
 * A no never removes or updates a Thunderbolt driver already installed: it
 * only leaves this package's out of the copy, the store and the run.
 * cmAlone: the USB drivers are out of the run (the connection manager
 * alone), with the selection rules below. When Intel's Thunderbolt
 * driver runs a controller (inst_tb_intel), it is asked
 * with no the default (record 23 section 8.5.1; owner: ask,
 * the default leave). installed (record 26 section 5.3.8, task 46.22;
 * owner): the Thunderbolt part is installed now (xhcicm a
 * devnode's service or upper filter) and Secure Boot would not refuse it:
 * the default is yes, /yes and /list included, but over Intel's driver. */
int inst_tb_decide(int haveCm, int nhiPresent, int optYes, int optThunderbolt,
                   int cmAlone, int intel, int optList, int installed,
                   int *ask, int *defaultYes);
/* nhiPresent's third value (record 26 section 5.3.6, task 46.5; owner): no
 * device xhcicm.inf matches is present, but a USB4 host's
 * own switch port is (inst_tb_switch_port), on 98 SE and ME: its router
 * not listed. Enter and /yes then give yes, and the window's box opens
 * ticked; /thunderbolt, the connection manager alone and Intel's driver
 * are as above. */
#define INST_TB_ROUTER_UNLISTED 2
/* 1 when vendorDevice (inst_pci_vendev's form) is a port of the ASMedia
 * ASM4242's own PCIe switch, its upstream port 1B21:2421 or its
 * downstream port 1B21:2423 (record 22 section 18.1): a USB4 host is in
 * the machine whether or not its router is listed. No other family's id
 * is taken (record 26 section 5.3.6). */
int inst_tb_switch_port(INST_U32 vendorDevice);
/* The window's Thunderbolt box's own state (record 26 section 5.3, task
 * 44.79): the one it opens with when the USB drivers are ticked, and the one
 * it takes back when they are ticked again after the connection manager
 * alone. It is the console's answer with the USB drivers in the run and
 * /yes: unticked, a controller found or not, but by /thunderbolt - never
 * the connection-manager-alone run's unasked yes. */
int inst_tb_box_default(int haveCm, int nhiPresent, int optThunderbolt,
                        int intel, int installed);
/* Whose driver a Thunderbolt / USB4 part is bound to (0.1.3.0): the box
 * starts ticked over a controller xHCI98 (any version) or this package
 * runs, read from the controller's bound driver, not from files on disk.
 * service is the devnode's driver service, upper its UpperFilters list
 * (upperBytes long, a REG_MULTI_SZ), nhi 1 for a host interface (the
 * connection manager's INF names it), tbXhci 1 for the xHCI function of a
 * known host. Returns INST_TB_BOUND_NONE, _RDC or _X98. */
int inst_tb_xhci_host(const char *hw, size_t hwBytes);
#define INST_TB_BOUND_NONE  0
#define INST_TB_BOUND_RDC   1
#define INST_TB_BOUND_X98   2
int inst_tb_bound(const char *service, const char *upper, size_t upperBytes,
                  int nhi, int tbXhci);
/* 1 when one devnode makes the Thunderbolt support "installed now" (0.1.3.0):
 * it must be present and not a registry leftover, and then be bound to a
 * connection manager (service rdcucm), or to a Thunderbolt part's driver
 * (inst_tb_bound); a UpperFilters entry naming a connection manager counts
 * only on a Thunderbolt / USB4 port (inst_tb_port_known), not on any
 * devnode that lists it. */
int inst_tb_installed_dev(int present, int regOnly, const char *service,
                          const char *upper, size_t upperBytes,
                          const char *hw, size_t hwBytes, int nhi);
/* Record 18 section 15.15: the helper xhcihlpr, which xhci98.inf and
 * xhcicm.inf both install on 32-bit NT, is removed by the uninstall only
 * when both xhci98's and xhcicm's services are gone (removed, marked for
 * deletion or absent). */
int inst_hlpr_removable(int xhciGone, int cmGone);
/* inst_tb_decide's cmAlone for a run (task 46.22): 0 with the USB drivers
 * in the run. With them out on Windows 98 SE through 7, /cmonly
 * includes the CM unasked, and otherwise hardware evidence or an
 * installed CM is needed for an unasked yes. On 8, 8.1 and 10 it is
 * asked, including with /cmonly (record 26 section 5.3.9), with yes the
 * default if an NHI or known switch or tunnel port is found or CM is
 * installed. Over Intel's driver the default is no unless /thunderbolt
 * is given. */
#define INST_TB_ALONE_IF_FOUND  1
#define INST_TB_ALONE_ASK       2
#define INST_TB_ALONE_REQUESTED 3
int inst_tb_alone(int cmOnlySystem, int usbIn, int optCmOnly);
/* nhiPresent's fourth value (record 26 section 5.3.9; owner):
 * no device xhcicm.inf matches is present, but a switch or tunnel port of
 * a known Thunderbolt or USB4 host is (inst_tb_port_known), on any
 * system. */
#define INST_TB_PORT_FOUND 3
/* 1 when a devnode's hardware ids hold a tunnel-port filter id of a real
 * host (instTbPortIds): QEMU's own bridges (PCI\VEN_1B36), which the
 * filter binds for the emulator alone, are not such a port. */
int inst_tb_port_known(const char *hw, size_t hwBytes);
/* A run with no driver in it, on every system (task 46.22; owner):
 * neither the USB drivers nor the Thunderbolt
 * support (and so neither Stor98 nor the network driver), no other driver
 * set ticked (otherIn), and on 98 SE not the USB storage drivers (storIn).
 * Its confirmation and the Summary's head are inst_tools_only_text(). */
int inst_tools_only(int usbIn, int tbIn, int storIn);
const char *inst_tools_only_text(void);
/* The line under the USB drivers' box: INST_PT_DRIVERS_T8 on 8, 8.1 and
 * 10 (notHere), INST_PT_DRIVERS_KEEP ticked with the current drivers
 * kept, INST_PT_DRIVERS_T otherwise ticked, INST_PT_DRIVERS_OFF unticked
 * with the Thunderbolt box ticked, INST_PT_DRIVERS_TOOLS with both
 * unticked (task 46.22). */
int inst_drivers_line(int notHere, int usb, int tb, int keeps);
/* 1 when a controller's service is Intel's Thunderbolt driver's, nhi (its
 * older package and its DCH driver alike; record 21 section 3.6). */
int inst_tb_intel(const char *service);
/* 1 when a device instance id names a Light Ridge or Cactus Ridge 4C NHI
 * (8086:1513, 8086:1547) that is not an Apple machine's - subsystem other
 * than 2222:1111, or none in the id: xhcicm starts inert there (design
 * record 22 section 19.3), so a driver already running it is never
 * installed over. */
int inst_cm_tb1_foreign(const char *instanceId);
/* The id an install call names for a Light Ridge or Cactus Ridge 4C
 * device (`instanceId` 8086:1513 or 1547): its class form, the NHI's
 * PCI\VEN_8086&DEV_xxxx&CC_0880 (`nhi` 1) or a bridge's &CC_0604 (0), the
 * forms the INFs bind (design record 22 section 19.9) - the NHI and its
 * bridges share their hardware ids, which no call may name. 1 with `out`
 * set; 0 for any other device, `out` untouched. */
int inst_cm_tb1_classid(const char *instanceId, int nhi, char *out, size_t cap);

/* The answer to the question: 1 yes, 0 no (Enter: the default), -1 not an
 * answer (asked again). */
int inst_tb_answer(const char *line, int defaultYes);

/* Whether the run's text is also written to standard error (record 23
 * section 7.6): 1 when standard output is not the console (redirected to
 * a file or a pipe) while the answers come from the console's keyboard
 * and standard error is the console - otherwise each question, and the
 * closing "Press Enter", waits for a key with its text only in the file.
 * Each argument is 1 when that handle is the console. */
int inst_out_mirror(int outIsConsole, int errIsConsole, int inIsConsole);

/* ---- the USB tree tool (record 23 section 9.5, record 25 section 8) ---------- */

/* The contract with XHCITR: its hidden tray window's class, the event that
 * asks every running copy to quit (NT: in the Global namespace, so a copy
 * in another session hears it too), and the Run value that starts it. */
#define INST_TRAY_CLASS         "RdcuTrTray"
#define INST_TRAY_QUIT_NT       "Global\\RdcuTrQuit"
#define INST_TRAY_RUN_KEY       "Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#define INST_TRAY_RUN_VALUE     "RDC USB Tree"
#define INST_TRAY_CLOSE_MS      15000UL

/* The tool's file name for an architecture: XHCITR.EXE (x86, 98 SE and ME
 * included) or XHCITR64.EXE. */
const char *inst_tray_file(int arch);

/* The Run value's data, "\"<exe>\" /tray": 1, or 0 when it does not fit
 * or exe holds a quote. */
int inst_tray_run_data(const char *exe, char *out, size_t cap);

/* Whether the package's tool is copied (record 25 section 8). installed:
 * the installed copy's version as file_version answers it (1 read, 0 the
 * file absent, -1 unreadable); pkg the same for the package's copy. Copied
 * when the installed copy is absent, or when the package's version is read
 * and is newer than the installed copy's (an unreadable one counts as
 * older), or equal with other bytes (same as inst_same_ver_stale, record
 * 23 section 5.4.1); otherwise left. */
int inst_tray_copy_needed(int installed, const INST_U32 instVer[4], int pkg,
                          const INST_U32 pkgVer[4], int same);

/* A .BAK left by an interrupted replacement on 98 SE or ME (record 25
 * section 8): with no tool beside it, it is the tool and is renamed back
 * (a failure stops the tool's part of the run before any version is
 * compared); beside the tool it is deleted. */
#define INST_TRAY_BAK_NONE      0
#define INST_TRAY_BAK_RESTORE   1
#define INST_TRAY_BAK_DELETE    2
int inst_tray_leftover(int bakExists, int exeExists);

/* What a copy over the tool came to: in place; left, because the tool was
 * still running after it was asked to close (the run ends with steps
 * left); or failed. */
#define INST_TRAY_PUT_FAILED    0
#define INST_TRAY_PUT_DONE      1
#define INST_TRAY_PUT_IN_USE    2

/* What becomes of the Run value. runState: 0 absent, 1 the wanted data, 2
 * other data; inPlace: the tool's file is at its installed path (the value
 * is written only then). */
#define INST_TRAY_RUN_KEEP      0
#define INST_TRAY_RUN_SET       1
#define INST_TRAY_RUN_DELETE    2
int inst_tray_run_action(int noTray, int runState, int inPlace);

/* /list's words for the start at login (98 SE leg: after an
 * update with the tool unticked, /list said "started at login" with no Run
 * value): what the value is now (runState as above), then what a run with
 * the same switches would do to it (action, INST_TRAY_RUN_*). */
const char *inst_tray_list_text(int runState, int action);

/* 98 SE and ME: SETUPX records each INF\OTHER copy it makes as a value of
 * this key, named by the copy's path, the INF's own name its data. 1 when
 * value name is the path of a copy the uninstall deleted (path, or its
 * short alias shortPath; either may be NULL or empty), case aside. */
#define INST_OEM_NAME_KEY \
    "Software\\Microsoft\\Windows\\CurrentVersion\\Setup\\SetupX\\INF\\OEM Name"
int inst_oem_name_ours(const char *valueName, const char *path,
                       const char *shortPath);

/* 98 SE and ME (record 26 section 6.5.8 step 2, task 47.7): 1 when an
 * Enum\SCSI\<device>\<instance> entry is the disk of the storage unit
 * unitId - instance is unitId with each '\' written '&', then the entry's
 * SCSITargetID and SCSILUN values, each a non-empty string of decimal
 * digits - case aside; 0 otherwise. */
int inst_scsi_disk_of(const char *instance, const char *unitId,
                      const char *target, const char *lun);
/* 1 when id is an entry of the XHCIUAS enumerator, which only rdcuas.sys
 * creates (a UAS unit). */
int inst_uas_unit_id(const char *id);
/* 1 when id is a storage unit that only rdcumsc.sys creates. */
int inst_stor_unit_id(const char *id);
/* inst_remove_rank on 98 SE and ME, where the uninstall also removes the
 * USB storage devices and serial adapters on this package's drivers. */
int inst_remove_rank_9x(const char *id, const char *service);
enum { INST_USB_STORAGE_NONE, INST_USB_STORAGE_BULK, INST_USB_STORAGE_UAS };
int inst_usb_storage(const char *ids, size_t bytes);
enum { INST_USB_STALE = 1, INST_USB_OTHER_STORAGE = 2 };
int inst_usb_binding(int transport, const char *image, int imageState);
int inst_usb_clear_binding(int verdict, int absent, int windowsPath);
int inst_uas_ios_disk(const char *id);
int inst_uas_disk_letter(const char *service, int started, const char *letters,
                         INST_U32 driveMask);
int inst_uas_boot_due(unsigned long nonce, int sameBoot);

/* ---- the machine-wide value (record 26 section 5.4; task 42-A.17) ------------ */

/* The value question with the machine-wide value beside each device's own:
 * mwState 1 set (mwValue), 0 not set, -1 unreadable (said, and treated as
 * not set). Set, it is the value in force on every device: "now: N, set
 * machine-wide", each device whose own value differs listed under it as
 * not used, and Enter gives N. Not set: inst_value_question's form, a
 * mixed state "each keeps its own". Returns as inst_value_question. */
int inst_value_question_mw(char *out, size_t cap, int index, INST_U32 mask,
                           INST_U32 def, const INST_VNOW *now, int n,
                           int mwState, INST_U32 mwValue, int cmNewNote,
                           int list, INST_U32 *enter);

/* 1 when an answer writes the machine-wide value: it differs from the
 * value in force - the machine-wide one where set, else each device's
 * own (its value, or the default where it is not set). 0: nothing to
 * write, every device runs with the answer already. */
int inst_mw_write_needed(int mwState, INST_U32 mwValue, const INST_VNOW *now,
                         int n, INST_U32 def, INST_U32 answer);

/* ---- the gate before a pass on 98 SE and ME (record 27 section 6) ---- */

/* Whether the gate asks the user: a hardware wizard seen open (wizard 1)
 * or a look that could not be made (wizard -1) asks; none seen (wizard 0)
 * goes on without asking, except at the first gate of a run (asked 0) on
 * a system not read as English (english 0, or -1 unread), which asks once
 * as before, the look knowing only the English titles (task 45.32, record
 * 27 section 6). 1 ask, 0 not. */
int inst_gate_ask(int asked, int wizard, int english);
/* Whether the system reads as English for the gate: 1 when both the
 * system's default language (GetSystemDefaultLangID) and the language of
 * KERNEL32's version resource have the primary language LANG_ENGLISH
 * (0x09), 0 when either has another, -1 when either could not be read
 * (a negative argument). */
int inst_gate_english(int sysLang, int resLang);

/* 1 when a visible top-level window's title is a hardware wizard's on 98
 * SE or ME (Found New Hardware, New Hardware Found, Add New Hardware
 * Wizard, Update Device Driver Wizard; any case), 0 for any other. */
int inst_wizard_title(const char *title);

/* ---- the 98 SE and ME helper, XHCIDI.EXE (record 27 sections 4 and 5.4) ---- */

#define INST_DI_NAME            "RDCUDI.EXE"
#define INST_DI_RESULT_NAME     "RDCUDI.RES"

#define INST_DI_INDEX           5
#define INST_DI_PROBE           0
#define INST_DI_INSTALL         1
#define INST_DI_REMOVE          2
#define INST_DI_REMOVESTALE     3   /* a stale bus entry: the helper reads
                                       its conditions again right before
                                       the removal (record 27 9.1)      */

/* A 16-bit program's command tail holds 126 characters (record 27 section
 * 4.1, read on 98 SE: CreateProcessA failed at 127), so the job travels in
 * a job file and the command line is "<version> <job file>": the version
 * at most 31 characters, the job file's path at most 80, 8.3 in every
 * part. */
#define INST_DI_TAIL_CHARS      126
#define INST_DI_JOB_PATH_CHARS  80
#define INST_DI_JOB_BYTES       2048
#define INST_DI_JOB_NAME        "DIJOB.TXT"
#define INST_DI_JOB_ROOT_NAME   "XHCIDIJ.TXT"

/* 1 when p is drive-rooted and every part of it an 8.3 name. */
int inst_di_path(const char *p);

/* The INF a helper job names (issue 0092). inf is the path as found, shortPath
 * what the system gave as its 8.3 form (NULL when it gave none). Writes the
 * name to put in the job to out: shortPath when inf is not 8.3 and shortPath
 * is 8.3 in every part and fits the protocol path limit, else inf.
 * Returns 1 when the short form was taken, 0 when inf is already 8.3,
 * and -1 when inf is not 8.3 and has no usable short form (copies inf
 * if it fits). An oversized 8.3 alias, NULL inf or insufficient cap
 * also returns -1 and leaves out empty if cap is nonzero. */
int inst_di_inf_name(const char *inf, const char *shortPath, char *out,
                     size_t cap);

/* The job file's path: <dir>\DIJOB.TXT when that fits in 80 characters
 * and is 8.3, else XHCIDIJ.TXT at the root of dir's drive. 1, or 0. */
int inst_di_jobpath(char *out, size_t cap, const char *dir);

/* The helper's command tail: "<version> <job file>", one space between,
 * no quoting. 1, or 0 when either cannot be passed. */
int inst_di_cmdline(char *out, size_t cap, const char *version,
                    const char *jobFile);

/* The job file for one job (record 27 section 4.1, format 1), CRLF:
 * RDCUDI-JOB 1, JOB, RESULT, HWND, and for an install and a removal
 * DEVICE, for an install INF, optional SECTION and optional FLAGS
 * (force, quiet, nocopy), then END. The paths are 8.3 in every
 * part and at most 255 characters, the INF ending .INF, the id at most
 * 200 characters with no space, the handle 0 to 65535; the whole at most
 * 2048 bytes. 1 with the text in out; 0 when the job cannot be written. */
int inst_di_jobfile(char *out, size_t cap, int job, const char *result,
                    unsigned long hwnd, const char *devId, const char *inf,
                    int force, int quiet);
/* The same with nocopy, the FLAGS word that has the helper set
 * DI_NOFILECOPY: a later controller of an INF whose files a controller's
 * job of the same run copied (record 27 sections 4.1 and 6, task 45.38):
 * setupx, one instance for every process, then asks for "xhci98 xHCI
 * Host Controller Disk" at the Windows source for the second copy. */
int inst_di_jobfile_ex(char *out, size_t cap, int job, const char *result,
                       unsigned long hwnd, const char *devId, const char *inf,
                       int force, int quiet, int nocopy);
/* First bind defaults to own-IOS. An RDC rebind needs a readable mode. */
int inst_di_uas_section(int bound, const char *service, const char *current,
                        const char **section);

/* Bit 1 of nocopy: the FLAGS word nocm, which has the helper set
 * DI_DONOTCALLCONFIGMG and DI_NEEDREBOOT (Windows 95, a controller that
 * already has a driver; design record 0057). Bit 0 stays nocopy. */
#define INST_DI_NOCM 2

/* A non-NULL section adds SECTION after INF and before FLAGS. */
int inst_di_jobfile_section(char *out, size_t cap, int job, const char *result,
                            unsigned long hwnd, const char *devId, const char *inf,
                            const char *section, int force, int quiet, int nocopy);

typedef struct _INST_DI_PREPARED_JOB {
    char Alias[DI_PATH_MAX + 1];
    const char *ReplyInf;
} INST_DI_PREPARED_JOB;

/* The Windows 95 install route supplies its class job writer. */
typedef int (*INST_DI_CLASS_WRITER)(char *out, size_t cap, const char *result,
                                    unsigned long hwnd, const char *devId,
                                    const char *inf, const char *classId,
                                    int force, int quiet, int nocopy);

/* Write the job and keep its INF name for the reply check. The name points
 * to inf or into prepared. Keep both in place until the reply is read.
 * shortPath is the system's 8.3 form, or NULL. A class install uses
 * classWriter when both it and classId are supplied, and omits SECTION. */
int inst_di_prepare_job(INST_DI_PREPARED_JOB *prepared, char *out, size_t cap,
                        int job, const char *result, unsigned long hwnd,
                        const char *devId, const char *inf, const char *shortPath,
                        const char *section, const char *classId,
                        INST_DI_CLASS_WRITER classWriter, int force, int quiet,
                        int nocopy);

/* 1 when a 98 SE or ME install job passes nocopy: a later controller of an
 * INF a controller's job of this run copied (task 45.38), or a device of
 * an INF whose driver file this installer has put in SYSTEM32\DRIVERS
 * itself before the jobs, or queued for the next start (placed: the UAS
 * disk's rdcuas.sys, the NHI's xhcicm.sys; task 46.24). Any job's copy
 * after the first in a run asks for "xhci98 xHCI Host Controller Disk" at
 * the Windows source, so a copy the placement makes is never asked of the
 * engine again (record 27 section 6). */
int inst_di_nocopy(int controller, int controllerCopied, int placed);

/* The verdicts (record 27 section 5.4 and section 9), and NONE: the
 * helper did not finish (no END line, a count that differs, another
 * version or job, an unknown word). */
#define INST_DI_V_NONE              0
#define INST_DI_V_INSTALLED         1
#define INST_DI_V_INSTALLED_RESTART 2
#define INST_DI_V_CANCELLED         3
#define INST_DI_V_NO_MATCH          4
#define INST_DI_V_NOT_PRESENT       5
#define INST_DI_V_FAILED            6
#define INST_DI_V_REFUSED           7
#define INST_DI_V_REMOVED           8
#define INST_DI_V_REMOVED_RESTART   9
#define INST_DI_V_NOT_FOUND         10
#define INST_DI_V_PROBED            11
#define INST_DI_V_KEPT              12  /* removestale: no longer stale,
                                           nothing removed; Detail the
                                           helper's reason             */

typedef struct _INST_DI_RESULT {
    int Verdict;            /* INST_DI_V_*                                 */
    int Ended;              /* the END line is there                       */
    int Lines;              /* the lines before END                        */
    int HaveFlags;
    INST_U32 Flags;         /* the FLAGS line: DEVICE_INFO.Flags after it  */
    INST_U32 Number;        /* failed: the RETERR                          */
    char Section[DI_SECTION_MAX + 1]; /* install: selected DRIVER section */
    char Error[48];         /* failed: the ERR_DI_* name                   */
    char Detail[128];       /* refused: the reason; failed: what follows   */
} INST_DI_RESULT;

/* 1 when the text holds an END line (the end the wait looks for). */
int inst_di_ended(const char *text);

/* The result file read for the job that was started: its first line
 * "XHCIDI <version>" equal to the installer's, its JOB line naming the
 * job and its device id (and, for an install, the INF; later fields not
 * compared), one RESULT line with a known word for the job, and END with
 * the number of lines above it. Returns the verdict (r filled), or
 * INST_DI_V_NONE. A RESULT refused is taken whatever the version line
 * says. A probe's one RESULT word is "probed" (the helper's; record 27
 * names none). */
int inst_di_parse(const char *text, const char *version, int job,
                  const char *devId, const char *inf, INST_DI_RESULT *r);

/* Check the reply against the INF selected when the job was written. */
int inst_di_parse_prepared(const INST_DI_PREPARED_JOB *prepared,
                           const char *text, const char *version, int job,
                           const char *devId, INST_DI_RESULT *r);

/* What the installer does with a verdict (record 26 section 7, record 27
 * section 5.4): */
#define INST_DI_OUT_OK          0   /* done: read the device back           */
#define INST_DI_OUT_RESTART     1   /* done, a restart pending              */
#define INST_DI_OUT_STEPS       2   /* the steps page, exit 4               */
#define INST_DI_OUT_FAILED      3   /* the steps page, exit 2               */
#define INST_DI_OUT_ABSENT      4   /* not present: "recorded, not running" */
#define INST_DI_OUT_REFUSED     5   /* the helper's route fails this run    */
int inst_di_outcome(int job, int verdict);
/* enumExists is 1 for a readable entry, 0 if missing, -1 if unreadable. */
int inst_enum9x_stale(int outcome, int enumExists, unsigned long locateStatus);

/* 1 when the verdict is not one the helper reported: the helper did not
 * finish (no END line, a count that differs), which is an install left
 * unfinished with steps, never a failure of the device and never
 * "nothing to do" (98 SE update). */
int inst_di_unfinished(int verdict);

/* removestale's "kept" as the step's reason: its entry back in use
 * (devnode, key) or not readable as stale (the rest). */
const char *inst_di_kept_text(const char *detail);

/* The verdict as one phrase ("installed", "the helper did not finish"). */
const char *inst_di_verdict_text(int verdict);

/* ---- the installer's own files and the uninstall (record 26 sections 6.2, 9) --- */

/* The window and the console tool of an architecture: XHCIWIZ.EXE and
 * XHCIINST.EXE (x86, 98 SE and ME included), XHCIWZ64.EXE and
 * XHCIIN64.EXE (x64). which 0 the window, 1 the console tool. */
#define INST_OWN_WINDOW         0
#define INST_OWN_CONSOLE        1
const char *inst_self_file(int arch, int which);

/* The Add/Remove Programs entry (record 26 section 9.1). */
#define INST_ARP_KEY \
    "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\RdcUsb"
#define INST_PUBLISHER          "Retro Driver Consortium"

/* "xHCI98 USB 3 drivers <version>", ending " (incomplete: run again)"
 * for an uninstall that stopped part-way; with cmOnly (no xhci98 service
 * registered, xhcicm's registered: record 26 section 9.1, draft 8) "xHCI98
 * Thunderbolt 3 / USB4 connection manager <version>". */
void inst_arp_name(char *out, size_t cap, const char *version, int incomplete,
                   int cmOnly);
/* 1 when the entry names the connection manager alone: the xhci98 service
 * read as absent (0), this run not installing the USB drivers (runUsb 0),
 * and xhcicm's registered (1) or this run one that installs the connection
 * manager without the USB drivers (runCmOnly: a staging-only run registers
 * no service); -1 is unreadable. On 98 SE and ME, which register no
 * service, "registered" is the driver's file in System32\Drivers (task
 * 44.60). The uninstall's warning takes runCmOnly and runUsb 0. */
int inst_arp_cm_only(int xhciService, int cmService, int runCmOnly,
                     int runUsb);

/* The UninstallString: the window in dir, /uninstall. NT quotes the path;
 * 98 SE and ME, whose install directory is 8.3 with no space, take it as
 * it is. 1, or 0 when it does not fit or holds a quote. */
int inst_arp_command(char *out, size_t cap, const char *dir, const char *exe,
                     int nt);

/* The uninstall's route (record 26 section 9.2): run here, relaunch a
 * temporary copy (started from the install directory, no /from), or
 * refuse (a /from that does not name the install directory, or given to
 * a run that is itself in it). */
#define INST_UN_RUN             0
#define INST_UN_RELAUNCH        1
#define INST_UN_REFUSE          2
int inst_uninstall_route(int selfInInstallDir, int fromGiven,
                         int fromIsInstallDir);

/* The temporary copy's command line: "<exe>" /uninstall /from "<dir>",
 * and /log "<log>", /nopause and /yes when this run had them (the console
 * tool's unattended uninstall stays unattended). 1, or 0 when it does not
 * fit. */
int inst_relaunch_cmd(char *out, size_t cap, const char *exe,
                      const char *fromDir, const char *log, int nopause,
                      int yes);

/* ---- the log's place (record 23 section 7.5.1) ---------------------------- */

#define INST_LOG_NAME           "RDCUINST.LOG"

/* The temp folder's log: folder (GetTempPathA's answer, with its last
 * backslash or without) and the name. 0, out empty, when the folder is
 * empty, when the path does not fit cap, or when it is root, the root
 * file's own path (compared without case). */
int inst_log_temp_path(char *out, size_t cap, const char *folder,
                       const char *root);

/* Where a run's log goes: the /log path (given, not empty) and nothing
 * else; without one the root file, then on 98 SE and ME (nt 0) the temp
 * folder's (temp, empty for none); on 2000 to 10 (nt 1) the root file
 * alone (revision 57). start answers 1 for a place the log was started
 * in. *path is the place taken, NULL for INST_LOG_NONE. */
#define INST_LOG_NONE           0
#define INST_LOG_GIVEN          1
#define INST_LOG_ROOT           2
#define INST_LOG_TEMP           3
typedef int (*INST_LOG_OPEN)(void *ctx, const char *path);
int inst_log_pick(int nt, const char *given, const char *root,
                  const char *temp, INST_LOG_OPEN start, void *ctx,
                  const char **path);

/* What the run says of a place that failed, after inst_log_pick's answer
 * and with its arguments. 0, out empty, when the first place was taken. */
int inst_log_fail_text(char *out, size_t cap, int place, const char *given,
                       const char *root, const char *temp);

/* ---- the window's switches (record 26 section 10) ------------------------- */

/* NULL when the window takes the switches parsed into opts, else the
 * refusal: the console's switches ("use INSTALL /console ..."). argv as
 * given, for the switches the parser does not keep (/console). */
const char *inst_window_refusal(const INST_OPTS *opts, int argc, char **argv);

/* ---- the window's texts (record 26 sections 5 and 11) --------------------- */

/* Every fixed text a page shows, with the size of the control it sits in
 * (dialog units, xhciwiz.rc): the host suite checks each fits its control
 * at the dialog font's average width, and the window's self-test renders
 * them. Width 0: shown in a message box, or in a box that scrolls. */
#define INST_PT_WELCOME         1
#define INST_PT_WAIT            2
#define INST_PT_FOUND           3
#define INST_PT_DRIVERS         4
#define INST_PT_DRIVERS_T       5
#define INST_PT_TB              6
#define INST_PT_TB_T            7
#define INST_PT_TB_ABSENT       8
#define INST_PT_TRAY            9
#define INST_PT_FAST            10  /* was the tray box's sentence */
#define INST_PT_DIR             11
#define INST_PT_DIR_9X          12
#define INST_PT_USB             13
#define INST_PT_TBSET           14
#define INST_PT_TB_LATER        15
#define INST_PT_ADVANCED        16
#define INST_PT_SUMMARY         17
#define INST_PT_PROGRESS        18
#define INST_PT_STEPS           19
#define INST_PT_NOW             20
#define INST_PT_LATER           21
#define INST_PT_UN_TITLE        22
#define INST_PT_UN_WARN         23
#define INST_PT_UN_AGREE        24
#define INST_PT_UN_SUMMARY      25
#define INST_PT_GATE            26
#define INST_PT_S98             27
#define INST_PT_S98_T           28
#define INST_PT_S98SET          29
#define INST_PT_S98_UNUSED      30
/* 31 and 32, the shut-down words of 98 SE and ME after a Stor98 update,
 * retired (owner; record 26 draft 78). */
/* Record 26 draft 8: the connection manager alone (record 23 section 4.5). */
#define INST_PT_WELCOME_CM      33
#define INST_PT_DRIVERS_T8      34  /* 8 and 8.1: not offered              */
#define INST_PT_DRIVERS_OFF     35  /* 2000 to 7: unticked                 */
#define INST_PT_UN_TITLE_CM     36
#define INST_PT_UN_WARN_CM      37
#define INST_PT_UN_AGREE_CM     38
/* IDs 39 and 40 were the UAS box texts. Retired, do not reuse. */
/* Record 26 section 6.5 (task 43.4): the USB storage drivers, 98 SE. */
#define INST_PT_STOR            41
#define INST_PT_STOR_T          42
/* The same drivers' box on Windows 95 and NT 3.1 to 4.0, where UAS has no
 * box of its own. */
#define INST_PT_STOR_OLD        69
/* Record 26 section 5.3.1 case 5: 8 and 8.1, no connection manager. */
#define INST_PT_WELCOME_TOOLS   43
/* Design record 30 section 7.1: S98VSD.VXD's box, and its greyed form on
 * every other system. */
#define INST_PT_VSD             44
#define INST_PT_VSD_OTHER       45
/* Record 23 section 8.5.1 (task 44.28): the Thunderbolt box's line over
 * Intel's Thunderbolt driver. */
#define INST_PT_TB_INTEL        46
/* Design record 32 sections 8 and 11.3 (task 44.49): the box under the
 * Thunderbolt one, naming its file: XHCIPFW.VXD on 98 SE and ME, .SYS on
 * the NT systems. */
#define INST_PT_PFW             47
#define INST_PT_PFW_SYS         48
/* Record 26 section 5.3.5 (task 45.60): the Thunderbolt and USB4 page. */
#define INST_PT_TBT_HEAD        49
#define INST_PT_APPR_HEAD       50
#define INST_PT_APPR_1          51
#define INST_PT_APPR_1_T        52
#define INST_PT_APPR_0          53
#define INST_PT_APPR_0_T        54
#define INST_PT_APPR_MIXED      55
#define INST_PT_APPR_NEW        56
#define INST_PT_TBNET           57
#define INST_PT_TBNET_T         58
/* Task 46.5 (record 26 section 5.3.6): a USB4 host whose router 98 SE or ME
 * has not listed, found by its switch ports. */
#define INST_PT_TB_PORTS        59
#define INST_PT_TB_LATER_ROUTER 60
/* Task 46.22: the USB drivers' line with both boxes unticked, and Stor98's
 * line on Windows 10 (inst_s98_line). */
#define INST_PT_DRIVERS_TOOLS   61
#define INST_PT_S98_T10         62
/* Record 32 section 12.8.15.12: the board's box at the Thunderbolt and
 * USB4 page's Next, its seconds left after it (2000, 32-bit XP). */
#define INST_PT_BOARD_WAIT      63
/* Roadmap task 11.1 (design record 0002, section 9.5): the class drivers'
 * page. */
#define INST_PT_CLASS           64
#define INST_PT_STOR_HALF       66
#define INST_PT_STOR_HALF_FE    67
#define INST_PT_DRIVERS_KEEP    68

typedef struct _INST_PAGE_TEXT {
    int Id;
    const char *Text;
    INST_U32 Width;         /* the control, in dialog units             */
    INST_U32 Height;
} INST_PAGE_TEXT;

extern const INST_PAGE_TEXT instPageTexts[];
extern const int instPageTextCount;

const char *inst_page_text(int id);

/* ---- The Progress page's bar (record 26 section 5.8.1, task 46.8) -------- */

/* One pool of items weighted by their kind, in the engine's own order; the
 * space left (in millionths) shared by the weight to come plus a reserve
 * that grows with each item found late. */
#define INST_PROG_SPACE         1000000UL
#define INST_PROG_RESERVE       6UL
#define INST_PROG_W_DEVICE      6UL
#define INST_PROG_W_WAIT        4UL
#define INST_PROG_W_COPY        4UL
#define INST_PROG_W_FILE        2UL
#define INST_PROG_W_SET         3UL
#define INST_PROG_W_FINISH      3UL     /* settings, tools, record */
#define INST_PROG_W_SMALL       1UL     /* an INF, a devnode, a removal */
#define INST_PROG_CREEP_MS      30000UL /* elapsed / (elapsed + 30 s)    */

typedef struct _INST_PROG {
    INST_U32 Pos;           /* millionths, never back                    */
    INST_U32 WeightLeft;    /* the items known and not ended            */
    INST_U32 Reserve;       /* INST_PROG_RESERVE plus the late weight   */
    int Open;               /* an item running                          */
    INST_U32 OpenShare;     /* its share, fixed at its begin            */
    INST_U32 OpenStart;     /* the clock at its begin, ms               */
    INST_U32 OpenBound;     /* its wait's bound, 0 none                 */
    INST_U32 OpenBase;      /* crept by its earlier waits               */
    INST_U32 OpenW;         /* its weight                               */
    INST_U32 WeightDone;    /* the weight of the items ended (draft 67) */
    int Done;               /* the run ended                            */
} INST_PROG;

void inst_prog_init(INST_PROG *p);
/* An item known from the plan (in WeightLeft), or one found late (in
 * WeightLeft and the reserve). */
void inst_prog_plan(INST_PROG *p, INST_U32 w);
void inst_prog_add(INST_PROG *p, INST_U32 w);
/* A planned item no longer needed: out of WeightLeft, no movement. */
void inst_prog_drop(INST_PROG *p, INST_U32 w);
/* An item, already planned or added, begins at now (ms) and ends; its
 * share is space_left * w / (WeightLeft + the reserve now,
 * inst_prog_reserve_milli). */
void inst_prog_begin(INST_PROG *p, INST_U32 w, INST_U32 now);
/* The run's last item (the run's end) begins: as inst_prog_begin, its
 * share all the space left, the reserve with it. */
void inst_prog_last(INST_PROG *p, INST_U32 w, INST_U32 now);
/* The reserve a share counts now, in thousandths of a weight: the reserve
 * by the square root of WeightLeft / (WeightLeft + WeightDone), at most
 * twice WeightLeft (record 26 section 5.8.1, draft 67). */
INST_U32 inst_prog_reserve_milli(const INST_PROG *p);
/* The open item's current wait (0: no bound); a change keeps what was
 * crept and creeps the new wait over the rest of the item's 0.9. */
void inst_prog_bound(INST_PROG *p, INST_U32 boundMs, INST_U32 now);
void inst_prog_end(INST_PROG *p, INST_U32 w);
void inst_prog_done(INST_PROG *p);
/* The bar's position in thousandths at now: the open item's creep (by its
 * bound, else elapsed / (elapsed + 30 s), at most 0.9 of its share)
 * included; at most 999 until done, 1000 then. */
INST_U32 inst_prog_pos(const INST_PROG *p, INST_U32 now);

/* ---- Help on every page (record 26 section 5.10, task 45.66) --------------- */

/* The kind of page Help was pressed on. */
#define INST_HK_WELCOME         0
#define INST_HK_COMP            1
#define INST_HK_TBT             2
#define INST_HK_SET_USB         3
#define INST_HK_SET_TB          4
/* Stor98's two kinds are not carried (design record 0002, section 4.1);
 * the kinds and topics are internal and follow. */
#define INST_HK_ADV             5
#define INST_HK_SUMMARY         6
#define INST_HK_PROGRESS        7
#define INST_HK_STEPS           8
#define INST_HK_FINISH          9
#define INST_HK_CLASS           10  /* the class drivers' page (task 11.1) */
#define INST_HK_BOOT            11
#define INST_HK_COUNT           12

/* The Finish page's two buttons: the restart words, or none shown (the
 * run changed nothing, whatever the reason). 1 was the shut-down words,
 * retired (owner). */
#define INST_FV_RESTART         0
#define INST_FV_NONE            2

/* The Progress page's: the system, for the name its hardware wizard has
 * (98 SE and ME: the Add New Hardware Wizard; 2000 and later: Found New
 * Hardware). */
#define INST_PV_NT              0
#define INST_PV_9X              1

/* The Components page's on Windows 95 and on NT 3.1 to 4.0, whose boxes are
 * their own. */
#define INST_CV_95              3
#define INST_CV_NT              4

/* The topics, one text each. */
#define INST_HELP_WELCOME       0
#define INST_HELP_UWELCOME      1
#define INST_HELP_COMP          2
#define INST_HELP_TBT           3
#define INST_HELP_SET_USB       4
#define INST_HELP_SET_TB        5
#define INST_HELP_ADV           6
#define INST_HELP_SUMMARY       7
#define INST_HELP_USUMMARY      8
#define INST_HELP_PROGRESS      9
#define INST_HELP_STEPS         10
#define INST_HELP_FINISH        11
#define INST_HELP_FINISH_NONE   12
#define INST_HELP_UFINISH       13
#define INST_HELP_PROGRESS_9X   14
#define INST_HELP_CLASS         15
#define INST_HELP_BOOT          16
#define INST_HELP_COMP_95       17
#define INST_HELP_COMP_NT       18
#define INST_HELP_COUNT         19

/* The help window's text control, in dialog units (xhciwiz.rc IDD_HELP):
 * every text is inst_page_cols wide; one longer than inst_page_rows
 * scrolls there (owner: a blank line between paragraphs). */
#define INST_HELP_W             281
#define INST_HELP_H             163

/* The topic for a kind of page, the run's mode (1: the uninstall) and the
 * page's variant: the Finish page's INST_FV_*, the Progress page's
 * INST_PV_*; -1 for a kind not known. */
int inst_help_topic(int kind, int uninstall, int variant);
const char *inst_help_text(int topic);
const char *inst_help_title(int topic);

/* The lines a text takes, word-wrapped at cols characters. */
INST_U32 inst_text_lines(const char *text, INST_U32 cols);

/* What a control of that many dialog units holds: the characters a line
 * (a quarter of the average character a unit, less a margin), the lines. */
INST_U32 inst_page_cols(INST_U32 widthDlu);
INST_U32 inst_page_rows(INST_U32 heightDlu);

/* ---- The resident files, the hash, the 64-bit catalog, Thunderbolt
 * networking's box (kept from the section Stor98's lines left, design
 * record 0002, section 4.1) ------------------------------------------- */

/* A driver image 98 SE and ME keep resident for the boot (rdcuas.sys and
 * xhcicm.sys register no DriverUnload there): putting the package's file
 * over one already in SYSTEM32\DRIVERS that differs from it needs a
 * restart before the new bytes run, whatever the device installs (record
 * 26 section 5.0, draft 68). 1 when the run needs it. */
int inst_resident_restart(int nt, int exists, int same);
/* How the file is put in place: a new file INST_RES_PUT (copied now), one
 * over a file in place INST_RES_QUEUE (WININIT.INI replaces it at the next
 * start), else INST_RES_FAILED. */
#define INST_RES_FAILED 0
#define INST_RES_PUT    1
#define INST_RES_QUEUE  2
int inst_resident_way(int exists, int putOk, int queueOk);
/* A queued replacement found beside the file (record 26 section 5.0,
 * draft 69), from whether <name>.IN$ exists, whether it and the file in
 * place hold the package's bytes, its WININIT.INI line (INST_VE_*) and
 * whether the run is the uninstall: INST_RQ_NONE nothing queued,
 * INST_RQ_KEEP this package's copy queued (its line written again),
 * INST_RQ_BACK taken back (the line, then the copy), INST_RQ_HOLD a line
 * of another's or one that cannot be read: nothing touched. */
#define INST_RQ_NONE    0
#define INST_RQ_KEEP    1
#define INST_RQ_BACK    2
#define INST_RQ_HOLD    3
int inst_resident_queued(int tmpExists, int tmpIsPkg, int dstIsPkg,
                         int entry, int uninstall);
/* The Windows folder's subfolder 98 SE and ME load a placed driver file
 * from: "SYSTEM" for xhcinet.sys, which NDIS.VXD loads by DeviceVxDs from
 * the INF's dirid 11 (record 35 section 9.5), SYSTEM32\DRIVERS for the
 * others. */
const char *inst_place9x_dir(const char *file);

/* The uninstall's plan for the "USB Printer Port (RDC)" monitor and
 * rdcuprmn.dll on Windows 95, 98 and ME (design record 0250, section 3).
 * key: the monitor key 1 present, 0 absent, -1 unreadable. driver: its
 * Driver value 1 names rdcuprmn.dll, 0 another value, 2 no value, -1
 * unreadable. subkeys: 1 the key has subkeys, 0 none, -1 unreadable.
 * dll: SYSTEM\rdcuprmn.dll 1 present and hashed, 0 absent, -1 unreadable.
 * receipt: 1 a receipt proves the registration was this package's, 0
 * none, -1 unreadable. match: 1 the DLL's bytes are the receipt's. Only
 * key, dll and receipt are read when the key is absent. */
#define INST_PM_KEY     0x01 /* delete the monitor key                   */
#define INST_PM_DLL     0x02 /* delete rdcuprmn.dll                      */
#define INST_PM_FORGET  0x04 /* the receipt goes once the rest is done   */
#define INST_PM_KEEP    0x08 /* a key or DLL not proved ours is left     */
#define INST_PM_HELD    0x10 /* subkeys: key, DLL and receipt are kept   */
#define INST_PM_STOP    0x20 /* a reading failed: change nothing         */
int inst_prnmon_plan(int key, int driver, int subkeys, int dll, int receipt,
                     int match);
/* 1 when hash (64 hex digits, any case) is a released Windows 98 and ME
 * rdcuprmn.dll's: the trusted inventory record 0250 section 2 names. */
int inst_prnmon_shipped(const char *hash);

/* SHA-256 of len bytes, as 64 upper-case hex digits and a NUL. */
void inst_sha256(const unsigned char *data, size_t len, char *hex65);

/* Record 23 D20 (a): the 64-bit package's connection manager without its
 * catalog. arch INST_ARCH_*, haveCm the three files there, cat xhcicm.cat
 * there. The refusal's text, or NULL to go on. */
const char *inst_cm_cat_refusal(int arch, int haveCm, int cat);

/* Thunderbolt networking's box (record 26 section 5.3.5, record 35
 * sections 9.1 and 9.5). INST_TBNET_WIRED is 1 since task 45.59's step S11
 * stages the network driver's INF (INST_INF_NET): the box is shown, /tbnet
 * and /notbnet set it, and the run writes XhciCmNet as inst_tbnet_decide
 * says. At 0 the box is hidden, /tbnet is refused, /notbnet changes
 * nothing, and nothing reads or writes XhciCmNet. */
#define INST_TBNET_WIRED        1

typedef struct _INST_TBNET {
    int Shown;              /* the box shown at all (the gate)          */
    int Enabled;            /* open: the package carries the driver     */
    int First;              /* its first state                          */
    int Write;              /* XhciCmNet to be written                  */
    INST_U32 Value;         /* the value to write                       */
    int ToNhi;              /* into every present host interface's key  */
    int ToMw;               /* into Services\RdcUsb                     */
} INST_TBNET;

/* wired the gate; carried the package carries the network driver for
 * this system; sw -1 none, 0 /notbnet, 1 /tbnet; inForce the XhciCmNet in
 * force, 1 or 0, -1 none set; box the box as left, -1 untouched;
 * nhiPresent a host interface is present; mwHas Services\RdcUsb holds an
 * XhciCmNet. */
void inst_tbnet_decide(int wired, int carried, int sw, int inForce, int box,
                       int nhiPresent, int mwHas, INST_TBNET *d);

/* Record 31 section 9.3 item 10 (c), (task 44.77): the
 * running connection manager gives the places, and one of an earlier
 * release may list none of a host's tunnel ports (3.2.0.0's had no
 * family for the ASMedia ASM4242), so a tunnel drive Stor98 runs reads as
 * of unknown place until the connection manager this run installs runs,
 * after the restart. 1 when the run installs or updates the connection
 * manager: a present device of its INF (isCm) that this plan runs, with
 * no driver or an older release. */
int inst_tb_cm_changes(int present, int isCm, int runs, int action);

/* ---- The VxD steps (design record 30 section 7, written for S98VSD.VXD,
 * which is not carried; XHCIPFW.VXD's steps, design record 32 section 8,
 * use them) ----------------------------------------------------------- */

/* The run's mode for a VxD. */
#define INST_VSD_NONE       0   /* not 98 SE or ME: nothing of it          */
#define INST_VSD_SELECTED   1   /* the box ticked                          */
#define INST_VSD_DESELECTED 2   /* unticked by the user                    */
#define INST_VSD_INACTIVE   3   /* left out with its parent, which the run
                                   keeps                                   */
#define INST_VSD_UNINSTALL  4

/* What a file is, by its SHA-256 against the record's two values. */
#define INST_VF_ABSENT      0
#define INST_VF_FILE        1   /* the bytes File names                    */
#define INST_VF_PENDING     2   /* the bytes Pending names                 */
#define INST_VF_OTHER       3   /* any other bytes, or unreadable          */
/* WININIT.INI's [rename] lines naming either file. */
#define INST_VE_ABSENT      0
#define INST_VE_EXACT       1   /* this installer's one line, and no other */
#define INST_VE_CONFLICT    2   /* any other line naming either file       */

/* WININIT.INI's text, read whole from the file (98 SE's and ME's
 * GetPrivateProfileSectionA did not give its [rename] lines back, the
 * 3.2.0.0 matrix): each line of a [rename] section, the key and the value
 * trimmed, ';' lines skipped, to fn, which returns 0 to stop. 1 read
 * whole; 0 a line longer than INST_RENAME_LINE (nothing then decided). */
#define INST_RENAME_LINE    1040
typedef int (*INST_RENAME_FN)(void *ctx, const char *key, const char *value);
int inst_rename_scan(const char *text, INST_RENAME_FN fn, void *ctx);
/* Task 44.13 (record 23 section 6.6): whether WININIT.INI's text names
 * the file tmp (its long path, or tmpS, its 8.3 form; without regard to
 * case) as the source of a [rename] line. 1 named (a swap is pending, the
 * file is the setup engine's); 0 named by no line (an orphan: 98 SE's
 * engine, installing a controller added later with xhci98.sys loaded and
 * of the same version, queues xhci98.sys=xhci98.tmp without writing the
 * file, so an orphan of that name would be put in place of xhci98.sys at
 * the next start); -1 the text not read whole (nothing decided). A NULL
 * text (no WININIT.INI) names nothing. */
int inst_tmp_named(const char *text, const char *tmp, const char *tmpS);
/* S98VSD.VXD's entry in that text: INST_VE_*, the long and the 8.3 path
 * of each file compared without regard to case; a text not read whole is
 * INST_VE_CONFLICT. */
int inst_vsd_entry_text(const char *text, const char *dest,
                        const char *destS, const char *tmp,
                        const char *tmpS);

typedef struct _INST_VSDFACTS {
    int Pending;            /* the record's Pending value is set          */
    int FileVal;            /* the record's File value is set             */
    int Dest;               /* IOSUBSYS\S98VSD.VXD: INST_VF_*             */
    int Tmp;                /* IOSUBSYS\S98VSD.TMP: INST_VF_*             */
    int Entry;              /* INST_VE_*                                  */
    int Mode;               /* INST_VSD_*                                 */
    int PkgIsPending;       /* the package's file is Pending's bytes      */
    int PkgIsFile;          /* ... is File's bytes                        */
    int FileIsPending;      /* File and Pending name the same bytes       */
} INST_VSDFACTS;

/* The next step of record 30 section 7.3's recovery and placement table,
 * one at a time: the engine makes it, reads the facts again and asks
 * again, until a value below INST_VOP_STEPS. */
#define INST_VOP_DONE       0   /* nothing (more) to do                    */
#define INST_VOP_QUEUED     1   /* done: an update is queued for the start */
#define INST_VOP_FOREIGN    2   /* done: another installation's file left  */
#define INST_VOP_BLOCK_TMP  3   /* stop: a S98VSD.TMP not this installer's */
#define INST_VOP_BLOCK_INI  4   /* stop: another program's rename line     */
#define INST_VOP_STEPS      10
#define INST_VOP_SET_FILE   10  /* File := Pending's hash                  */
#define INST_VOP_DEL_ENTRY  11  /* remove this installer's exact line      */
#define INST_VOP_DEL_TMP    12  /* delete S98VSD.TMP                       */
#define INST_VOP_DEL_PENDING 13 /* delete the Pending value                */
#define INST_VOP_DEL_FILEVAL 14 /* delete the File value                   */
#define INST_VOP_DEL_DEST   15  /* delete S98VSD.VXD (File's bytes)        */
#define INST_VOP_START      16  /* Pending := the package's hash, then the
                                   .TMP written CREATE_NEW and compared   */
#define INST_VOP_MOVE       17  /* move the .TMP into an absent S98VSD.VXD */
#define INST_VOP_WRITE_ENTRY 18 /* write this installer's exact line       */
int inst_vsd_next(const INST_VSDFACTS *f);

/* ---- The step that closes PCI bridges' prefetchable windows above 4 GB
 * at each start (design record 32): XHCIPFW.VXD on 98 SE and ME (section
 * 8), XHCIPFW.SYS on 2000, XP and the 32-bit Vista and 7 (section 11;
 * the owner: Q9 the box ticked whenever the Thunderbolt box
 * is, task 44.72: not on the 32-bit 8, 8.1 and 10, where its
 * start races the PCI driver's) ------------------------------------------- */

/* Which kind of system, for the box. */
/* CM_PROB_NORMAL_CONFLICT: Device Manager's code 12. */
#define INST_CM_PROB_NORMAL_CONFLICT 12UL
#define INST_PFW_SYS_NONE   0   /* 64-bit, any other: not offered        */
#define INST_PFW_SYS_9X     1   /* 98 SE and ME: XHCIPFW.VXD, ticked     */
#define INST_PFW_SYS_ALWAYS 2   /* 2000: XHCIPFW.SYS (it does not start
                                   with such a window)                   */
#define INST_PFW_SYS_SEEN   3   /* XP, Vista and 7 (x86): XHCIPFW.SYS;
                                   the installer reads the problem for
                                   its note                              */
#define INST_PFW_SYS_GONE   4   /* 10 (x86) before version 2004: not
                                   offered; an XHCIPFW.SYS this installer
                                   placed is removed (record 32 sections
                                   11.3, 11.5.2 and 11.5.7)              */
#define INST_PFW_SYS_FILTER 5   /* 8, 8.1 and 10 from version 2004 (x86):
                                   XHCIPFW.SYS as an upper filter of
                                   every PCI root bus (record 32 sections
                                   11.5.2 and 11.5.6), offered as on
                                   Vista and 7                           */
/* Windows 10 version 2004's build, the first offered the filter role. */
#define INST_OS_BUILD_2004  19041UL
/* nt 0: 98 SE or ME. major.minor and build: the version (RtlGetVersion's,
 * the build's low word); x86: a 32-bit system. */
int inst_pfw_sys(int nt, unsigned long major, unsigned long minor,
                 unsigned long build, int x86);
/* The box, the one place its default is decided (record 32 section 9 Q9
 * and section 11.3): shown where the system is offered it and the package
 * carries its file; open (*open) only while the Thunderbolt 3 / USB4
 * support is in the run (tbTicked), unticked and greyed otherwise; when
 * open, ticked on every system, /noxhcipfw unticking it. Returns whether
 * ticked. */
int inst_pfw_box(int sysKind, int havePfw, int tbTicked, int noSwitch,
                 int *shown, int *open);
/* The run's mode for it, as INST_VSD_*: NONE where it is not offered,
 * UNINSTALL, DESELECTED on GONE whatever the boxes (its own removed),
 * INACTIVE where the Thunderbolt support is not in the run or
 * the package does not carry it (an installed one kept), SELECTED ticked,
 * DESELECTED unticked. */
int inst_pfw_mode(int sysKind, int uninstall, int havePfw, int tbTicked,
                  int ticked);
/* Design record 0290: `mode` (inst_pfw_mode's), or SELECTED where that is
 * INACTIVE on 95, 98 SE or ME and a USB controller driver of the package
 * is in the run (usbIn): its decode pass keeps the firmware's address of
 * the controller. /nordcupfw (noSwitch) makes that DESELECTED: left out,
 * and Setup's own copy removed. */
int inst_pfw_usb_mode(int mode, int sysKind, int havePfw, int noSwitch,
                      int usbIn);
/* 1 when the VxD placed by runMode (inst_pfw_usb_mode's of `mode`) is to
 * run its decode pass alone: it is there for the USB controllers, and no
 * Thunderbolt support is in the run or installed already (tbThere). */
int inst_pfw_decode_only(int mode, int runMode, int tbThere);
/* 1 when a devnode's hardware or compatible ids (multi-strings of the
 * byte lengths given) name a PCI root bus, *PNP0A03 or *PNP0A08: the
 * devnodes XHCIPFW.SYS filters on 8 and 8.1. */
/* Record 32 sections 12.8.15.7 and 12.8.15.12 (task 46.12 on NT): 1 when a
 * devnode's hardware ids (a REG_MULTI_SZ of hwBytes) name the ASMedia
 * ASM4242's xHCI, PCI\VEN_1B21&DEV_2426 alone or followed by "&...":
 * the devnode whose UpperFilters takes xhcicm, whatever driver owns it. */
int inst_cm_xhci_target(const char *hw, size_t hwBytes);

/* Record 32 section 12.8.15.12 (task 46.12 on NT): the ASM4242 board's
 * class (INST_BOARD_*, inst_board.h) in words. inst_board_line: the
 * plan's line under the NHI, after a four-space indent; inst_board_note:
 * the sentence the XhciCmAsm4242Reads row's note ends with. "" for
 * INST_BOARD_NONE. Drafts for the owner (task 46.18's rule). */
const char *inst_board_line(int cls);
const char *inst_board_note(int cls);

/* Record 32 section 12.8.15.12: what the run's step does to the ASM4242
 * xHCI's filter entry. None on 98 SE and ME, on Windows 11 and in a run
 * of the tools alone; with the Thunderbolt support not in place after the
 * run (inPlace 0), taken out; in place but not admitted by this run (the
 * support not in it, or its checks not passed), left; else added. */
#define INST_CMX_NONE       0
#define INST_CMX_ADD        1
#define INST_CMX_REMOVE     2
#define INST_CMX_LEAVE      3
int inst_cm_xhci_mode(int nt, int w11, int toolsOnly, int inPlace,
                      int admitted);
/* The head of the plan's list for INST_CMX_ADD or INST_CMX_REMOVE ("" for
 * another): a draft for the owner. */
const char *inst_cm_xhci_head(int mode);
int inst_pfw_rootbus(const char *hw, size_t hwBytes, const char *compat,
                     size_t compatBytes);
/* A device's BootConfig (REG_RESOURCE_LIST, as the registry holds it):
 * 1 when it holds a prefetchable memory window (CmResourceTypeMemory or
 * CmResourceTypeMemoryLarge, CM_RESOURCE_MEMORY_PREFETCHABLE and
 * CM_RESOURCE_MEMORY_WINDOW_DECODE) starting at or above 4 GB; 0 when not, or when the bytes are not such a list. */
int inst_pfw_bootcfg_high(const unsigned char *buf, unsigned long n);

/* 1 when an INF's active text (each line up to its ';') names the file
 * as a word of its own, case aside: a line's start, a blank, ',', '=',
 * '"' or '\\' before it; a blank, ',', '=', '"', ';' or the line's end
 * after it. */
int inst_inf_names_file(const char *text, size_t n, const char *file);

/* ---- the machine-wide value as the drivers read it (task 42-A.17) ------ */

/* xhci_regsrc.c's rule (XhciRegCallSeen, XhciRegPick): `found` is whether
 * the query found the name at all; a zero-length REG_NONE is absent; a
 * REG_DWORD of four bytes is its number; any other type or size is present
 * and wins with the driver's own fallback, which is not always the INF's
 * default (XhciForceBulkOnly's is 1). 1 present with *value its number;
 * 2 present and not a number (*value def, a guess the caller must not
 * decide by); 0 absent. */
#define INST_REG_NONE       0UL
#define INST_REG_DWORD      4UL
int inst_mw_reading(int found, INST_U32 type, INST_U32 bytes, INST_U32 dword,
                    INST_U32 def, INST_U32 *value);

/* ---- the safe-removal mark service (record 21 section 7.4, revision 3;
 * task 42-A.5) ------------------------------------------------------------- */

/* Where the service is installed: Windows 2000 to 7 (decision M5). */
int inst_mk_system(const INST_ENV *env);

/* What the end of an install or update run does about the marks (decision
 * M13, by the state the run ends in): cmService is the xhcicm service's
 * state (1 registered, 0 not, -1 unreadable), tbInRun whether the
 * Thunderbolt component was in this run, markSystem inst_mk_system,
 * safeEject the XhciCmSafeEject in force after the run (inst_mk_safe_eject;
 * owner: with 0 the service is neither installed nor kept). */
#define INST_MK_LEAVE       0   /* nothing changes                         */
#define INST_MK_INSTALL     1   /* the service installed or updated, started */
#define INST_MK_REMOVE      2   /* every mark removed, the service deleted */
int inst_mk_end_action(int cmService, int tbInRun, int markSystem,
                       int safeEject);

/* The run's hold of the service's poll (record 21 section 7.8.4, task
 * 49.26): the event a run keeps open from before its first change to its
 * end, and the idle event the service keeps for its life, reset around
 * each poll, which a run waits for once as a barrier. */
#define INST_MK_HOLD_EVENT  "Global\\RdcuMarkHold"
#define INST_MK_IDLE_EVENT  "Global\\RdcuMarkIdle"
#define INST_MK_HOLD_WAIT_MS 60000UL
/* The run's own hold told apart from the last run's (record 21 section
 * 7.8.4): REG_DWORD values of the service's Parameters key, which only
 * SYSTEM and the Administrators can write. HoldRun the run's number,
 * written before its hold event is made; HoldAck the number the service
 * last held its poll for, written by a poll that found the hold with that
 * number and skipped. */
#define INST_MK_HOLD_RUN    "HoldRun"
#define INST_MK_HOLD_ACK    "HoldAck"
/* The run's number after the last one written (never 0, which a value not
 * read gives). */
INST_U32 inst_mk_hold_gen_next(INST_U32 last);
/* The run's number from what was read before it is written: lastRead and
 * ackRead 1 the value read, 0 absent, -1 not readable. 0 (no number: the
 * service is stopped for the run) when either could not be read; else the
 * one after HoldRun (1 when absent), passing over HoldAck's, so a number
 * already acknowledged is never reused. */
INST_U32 inst_mk_hold_gen_pick(int lastRead, INST_U32 last, int ackRead,
                               INST_U32 ack);
/* How a run holds the poll: eventMade the hold event was created (or found
 * with a trusted owner) and its number written, idleEvent the service's
 * idle event opened with SYSTEM as its owner (a service that knows the hold
 * runs: no other process can make an object owned by SYSTEM), idle the
 * barrier passed within the wait: that event seen set once the hold
 * existed and HoldAck read back as this run's number, running the
 * service's state (1 running or starting, 0 stopped or not registered, -1
 * unreadable). A barrier not passed stops the service. */
#define INST_MK_HOLD_HELD   0   /* the event holds the poll                */
#define INST_MK_HOLD_STOP   1   /* the service stopped for the run         */
#define INST_MK_HOLD_NONE   2   /* no service polls: the event is enough   */
int inst_mk_hold_how(int eventMade, int idleEvent, int idle, int running);

/* One run at a time on NT (record 21 section 7.8.4): the run's guard, a
 * named event open to SYSTEM and the Administrators alone whose existence
 * is the guard (no thread owns it: the wizard reads on one thread and runs
 * on another), made before the run reads the system - the plan, the
 * recovery journal, the restart marker, HoldRun, the service's state - and
 * kept to the hold's end; a run that dies closes it with its process. got:
 * 1 made by this run, 0 found (another process has it), -1 not made;
 * owner the found object's (INST_OWNER_*; this run's own is taken
 * whatever its owner). Not taken: the run is refused before any change,
 * without waiting. */
#define INST_RUN_GUARD      "Global\\RdcuSetupRun"
#define INST_GUARD_TAKEN    0   /* this run is the only one                */
#define INST_GUARD_BUSY     1   /* another Setup run holds it: refused     */
#define INST_GUARD_FOREIGN  2   /* made by no installer: refused           */
#define INST_GUARD_ERROR    3   /* not made or not waited for: refused     */
int inst_run_guard_how(int got, int owner);

/* NT before 5.0 and 9x use unqualified object names. The result points
 * into name. */
const char *inst_obj_name(const char *name, int nt, INST_U32 major);

/* A named object's owner (record 21 section 7.8.4): the idle event is
 * trusted with SYSTEM alone (the service makes it), the hold event with
 * SYSTEM or the Administrators (an elevated installer makes it). */
#define INST_OWNER_OTHER    0
#define INST_OWNER_SYSTEM   1
#define INST_OWNER_ADMINS   2
int inst_mk_owner_ok(int owner, int systemOnly);

/* The restart a run owes a service it stopped (the run's flag or the
 * service key's Parameters\SetupStopped marker of a run that ended before
 * it restarted it): registered 1/0/-1 (svc_state), state the service's
 * after the wait for a pending state (0 stopped, 1 SERVICE_RUNNING itself,
 * 2 stop pending, 3 another pending or paused state, -1 unreadable): only
 * SERVICE_RUNNING read back settles it. */
#define INST_MK_RESTORE_NONE  0 /* nothing owed                            */
#define INST_MK_RESTORE_CLEAR 1 /* running, or no longer registered: done  */
#define INST_MK_RESTORE_START 2 /* stopped: start it, then read it again   */
#define INST_MK_RESTORE_FAIL  3 /* still pending or unreadable: reported,
                                   the marker kept for the next run       */
int inst_mk_restore_how(int owed, int registered, int state);
/* The hold's end touches the restart marker and the service only for the
 * run that holds the run's guard (ownsGuard): a run that takes none, and a
 * second call after the guard was given back, do nothing, so they never
 * start a service another run has stopped. 1 when the end may read the
 * marker and restart. */
int inst_mk_end_may(int ownsGuard);
/* Which runs take the run's guard (record 21 section 7.8.4): every install,
 * update or uninstall run on NT that can change anything - the drivers,
 * the other USB driver sets, the tools, settings, staging records, the
 * service - a run of the tools alone and a run of a driver set alone
 * included; not a /list run (nt 1, list 1), which changes nothing. On 98
 * SE and ME (nt 0) too, which have no service and no hold, so that a second
 * run stops before any change there as well (design record 0002, section
 * 9.3; roadmap question 165). 1 needed. */
int inst_run_guard_needed(int nt, int list);
/* While a front end may keep the run's guard after the read: readCode
 * (inst_eng_begin's or inst_eng_read's, -1 went on), planFirst (the plan
 * made before any page or question, -1 went on), ended (inst_eng_end has
 * been reached: a run's end, a refusal at the questions or the run's
 * start, the window closed). 1 kept: the run can still go on (the wizard's
 * Components page may change a choice its plan refused); 0 given back now:
 * the run can no longer change anything. */
int inst_run_guard_keep(int readCode, int planFirst, int ended);

/* The service's copy moved over system32's failed with Win32 error err
 * (task 44.76): the old copy still in use (5, access denied, or 32, a
 * sharing violation; Windows 2000 reports a service stopped before its
 * process has let go of its image) is tried again while timeLeft, then,
 * when the service was registered (had), replaced at the restart. Any
 * other error fails the step. */
#define INST_MK_PUT_FAIL    0
#define INST_MK_PUT_RETRY   1
#define INST_MK_PUT_QUEUE   2
int inst_mk_put_next(int had, INST_U32 err, int timeLeft);

/* The XhciCmSafeEject in force after a run, by task 42-A.17's precedence:
 * the machine-wide value when present (mwState 1, mwValue; -1 present and
 * not a DWORD, which the driver reads as its default 1), else each
 * connection manager device's own (now[0..nNow-1], as value_targets reads
 * them: State 1 set, 0 not set or -1 a new install, both the default 1).
 * 0 only when the value in force is 0 for every device; with no device
 * and no machine-wide value, the default 1. */
int inst_mk_safe_eject(int mwState, INST_U32 mwValue, const INST_VNOW *now,
                       int nNow);

/* The confirmation of an administrator tool's own eject (decision M16;
 * cm_query.h CM_QC_*), from the marks answer b[0..n) (cm_query.h CM_QM_*):
 * the one located entry at member location `member`, bus `bus` and address
 * `address` whose departure is pending, built into out[INST_QC_BYTES].
 * 1 built; 0 no such entry, or not an answer; -1 more than one such entry
 * (nothing is built); -2 a header asking for *need bytes. */
#define INST_QC_BYTES       28
int inst_qc_build(const unsigned char *b, size_t n, INST_U32 member,
                  INST_U32 bus, INST_U32 address, unsigned char *out,
                  INST_U32 *need);

/* ---- the other USB drivers: usb-wdm-free and usb-wdm-nonfree (record 26
 * section 6.7; roadmap-usb4 task 43.48) --------------------------------- */

/* Legacy uninstall journal identifiers. */
#define INST_WDMFREE_DIR        "USBDRV\\FREE"
#define INST_NONFREE_DIR        "USBDRV\\NONFREE"
#define INST_SET_FREE           0
#define INST_SET_NONFREE        1
#define INST_SET_EXT            2
#define INST_SET_COUNT          3
#define INST_OTHER_KEY          "Software\\RdcUsb\\Other"

const char *inst_other_folder(int set);
const char *inst_other_subkey(int set);
const char *inst_other_label(int set);
int inst_other_pnf(const char *path, char *out, size_t cap);

/* Relative paths and hashes in release file inventories. */
#define INST_OTHER_REL_CHARS    141
int inst_other_rel_ok(const char *rel);
int inst_sums_parse(const char *line, char hex65[65], char *rel, size_t cap);

typedef struct _INST_STAGE_LINE {
    char Inf[INST_OTHER_REL_CHARS];
} INST_STAGE_LINE;

/* The longest DevicePath with which 98 SE's hardware wizard was read to
 * find a driver (280 characters; none with 285 or more, section 6.7.6). */
#define INST_9X_DEVICEPATH_MAX  280
/* ME's (task 45.7's ME leg, section 6.7.13): its wizard found a driver
 * with 259 characters and stopped responding, its window "locating the
 * software" for good, with 260, 270 and 280. */
#define INST_ME_DEVICEPATH_MAX  259
/* The limit on this system: me 1 for ME, 0 for 98 SE. */
int inst_9x_devicepath_max(int me);
/* What a longer DevicePath does there, after "past which ": "Windows 98
 * SE's hardware wizard finds no driver" or ME's words. */
const char *inst_9x_devicepath_harm(int me);
/* The same limit for the install directory's own entry: 1 when withDir,
 * DevicePath as the run would write it with that entry, stays within max;
 * 0 when it passes it, and the entry is left off (a longer value takes
 * every driver from the wizard, not only this package's). */
int inst_9x_devicepath_room(const char *withDir, int max);
/* The record file (section 6.7.5): its header line, and one later line
 * read: 1 (Kind 'F' with Token, Hash and Path; 'T', 'D' or 'A' with Token
 * and Path), -1 a line it cannot read. */
typedef struct _INST_REC_LINE {
    char Kind;
    char Token[9];          /* 8 hex digits, upper case                   */
    char Hash[65];
    char Path[520];
} INST_REC_LINE;
void inst_rec_header(char *out, size_t cap, int set, const char *dir);
int inst_rec_parse(const char *line, INST_REC_LINE *out);

/* ---- the USB storage drivers on Windows 98 SE (record 26 section 6.5;
 * roadmap-usb4 task 43.4) ----------------------------------------------- */

/* NUSB 3.3's seven storage files, each with where its INF sends it and its
 * SHA-256, as facts to observe them by (a check of the NUSB 3.3 profile,
 * design record 0002, section 7.3); no file of them is carried. The
 * binaries come first, the two INFs last. */
#define INST_STOR_COUNT         7
#define INST_STOR_BINARIES      5
#define INST_STOR_IDX_USBSTOR_INF   5
#define INST_STOR_IDX_USBNTMAP_INF  6
#define INST_STOR_DIR_DRIVERS   0   /* %windir%\SYSTEM32\DRIVERS (dirid 10) */
#define INST_STOR_DIR_IOS       1   /* the system directory's IOSUBSYS (12) */
#define INST_STOR_DIR_INF       2   /* INF or INF\OTHER, the engine's copy  */
/* S98VSD.VXD's own record (design record 30 section 7.4): File and
 * Pending, apart from Stor98's. */
#define INST_VSD_KEY            "Software\\RdcUsb\\Stor98Vxd"
/* XHCIPFW.VXD's own record (design record 32 section 8), File and
 * Pending as S98VSD.VXD's, and the static-VxD key 98 SE and ME load it
 * by (record 32 section 5.1), where the VxD writes its log (section 6). */
#define INST_PFW_KEY            "Software\\RdcUsb\\RdcUsbPfw"
#define INST_PFW_VXD_KEY \
    "System\\CurrentControlSet\\Services\\VxD\\RDCUPFW"
#define INST_PFW_FILE           "RDCUPFW.VXD"
#define INST_PFW_TMPNAME        "RDCUPFW.TMP"
/* XHCIPFW.SYS (record 32 section 11): the package's file, its service and
 * the two image names an update alternates between (the loader reads a
 * boot-start image before a pending rename runs). */
#define INST_PFWSYS_FILE        "RDCUPFW.SYS"
#define INST_PFWSYS_SERVICE     "rdcupfw"
#define INST_PFWSYS_NAME_A      "rdcupfw.sys"
#define INST_PFWSYS_NAME_B      "rdcupf2.sys"
#define INST_PFWSYS_GROUP       "System Reserved"
/* The filter role on 8 and 8.1 (record 32 section 11.5.2): its group, and
 * a service, two image names and a record of its own, which 3.3.0.0's
 * installer (it removes the xhcipfw service there without its root bus
 * entries) does not recognise. */
#define INST_PFWSYS_GROUP_FILTER "PnP Filter"
#define INST_PFWSYS_SERVICE_F   "rdcupff"
#define INST_PFWSYS_NAME_FA     "rdcupff.sys"
#define INST_PFWSYS_NAME_FB     "rdcupff2.sys"
#define INST_PFW_KEY_F          "Software\\RdcUsb\\RdcUsbPfwFilter"
#define INST_STOR_USB20U_KEY \
    "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\USB20U"

typedef struct _INST_STOR_FILE {
    const char *Name;
    int Dir;                /* INST_STOR_DIR_*                          */
    const char *Sha256;     /* hex, upper case                         */
    const char *KeyFile;    /* an INF: the file its text names (found
                               under a renamed name by it); else NULL   */
} INST_STOR_FILE;

extern const INST_STOR_FILE instStorFile[INST_STOR_COUNT];

/* The index of a name among the seven, -1 none. */
int inst_stor_index(const char *name);

/* A file's state (record 26 section 6.5.3). */
#define INST_STOR_ABSENT        0
#define INST_STOR_OWN           1   /* recorded, its bytes the recorded   */
#define INST_STOR_SAME          2   /* present, the download's bytes      */
#define INST_STOR_OTHER         3   /* other bytes, or unreadable         */
/* present: found where it installs; readable: its bytes read; recordHash:
 * the install record's hash for it (NULL none); hash: its SHA-256 now. */
int inst_stor_state(int present, int readable, const char *recordHash,
                    const char *packHash, const char *hash);
/* An INF's state over its candidates (each already a state): absent with
 * none, other when any is other, own when every one is own, else same. */
int inst_stor_inf_state(const int *candidates, int n);

/* 1 when a device INF's text (one with a [Manufacturer] section) names the
 * key file of the INF at index i as a word: the INF found under another
 * name (record 26 section 6.5.3). */
/* text, when supplied, is NUL-terminated with n bytes before the NUL. */
int inst_stor_inf_is(const char *text, size_t n, int i);

/* The run's case (record 26 section 6.5.4). */
#define INST_STOR_CASE_NONE     0
#define INST_STOR_CASE_COMPLETE 1
#define INST_STOR_CASE_SAME     2   /* partial, the same bytes            */
#define INST_STOR_CASE_OTHER    3   /* partial, another file present      */
#define INST_STOR_CASE_OWN      4   /* every present file this installer's */
/* source: the record's Source (an earlier run deployed the seven): with
 * it, a file of other bytes is partial-other however many are present. */
int inst_stor_case(const int st[INST_STOR_COUNT], int source);
/* The two INFs are all or nothing wherever Windows can find them (record
 * 26 section 6.5.5; roadmap-usb4 task 43.5): USBSTOR.INF without
 * USBNTMAP.INF lets 98 SE's own NTMAP.INF take the disk unit, and its
 * NTMAPHLP.PDR stops Windows: the row says so (stor_pair_left). */
/* The pair in one place: stor and ntmap 1 present, 0 absent, -1 unread. */
#define INST_STOR_PAIR_NONE     0
#define INST_STOR_PAIR_BOTH     1
#define INST_STOR_PAIR_STOR     2   /* USBSTOR.INF alone: the hazard     */
#define INST_STOR_PAIR_NTMAP    3   /* USBNTMAP.INF alone                */
int inst_stor_pair(int stor, int ntmap);
/* A presence scan of INF and INF\OTHER for one INF: found (a copy by name
 * or text), unread (an INF whose text could not be read) and incomplete
 * (a listing that ended in an error): 1 found, -1 unknown, 0 none. */
int inst_stor_scan(int found, int unread, int incomplete);
/* 1 when the INF directories' pair (an INST_STOR_PAIR_* or -1 unread),
 * after a withdrawal or the uninstall's INF step, must be said as a step:
 * USBSTOR.INF without USBNTMAP.INF, or not known. */
int inst_stor_pair_warn(int pair);
/* The sentence said with the row (Components, Summary, console) when the
 * INF directories hold USBSTOR.INF without USBNTMAP.INF; fixable 0 (no
 * run of this package completes the pair). */
const char *inst_stor_half_text(int fixable, int firstEdition);
/* The detection's text: none, some ("not known to be ready"), all, or
 * this installer's. */
void inst_stor_found_text(char *out, size_t cap,
                          const int st[INST_STOR_COUNT]);
/* The row's note on every page and in the console: the detection's text,
 * and with usb20u (NUSB's Uninstall\USB20U entry) a sentence saying NUSB
 * is installed (owner); the row's own sentence says to leave
 * it unticked then (task 44.36: the words short enough to show whole). */
#define INST_STOR_NUSB_TEXT \
    "NUSB is installed on this computer (found its Uninstall\\USB20U " \
    "entry)."
void inst_stor_note_text(char *out, size_t cap,
                         const int st[INST_STOR_COUNT], int usb20u);
/* The Components page's one line under the row's sentence (owner; task
 * 44.36: the row's words shown whole, no box that
 * scrolls), the Summary and the console keeping the note above whole. The
 * most pressing state alone: the lone USBSTOR.INF (half), then what was
 * found, then NUSB's entry alone. Each within 62 characters, one line of
 * the page at its width (drafts). */
void inst_stor_short_text(char *out, size_t cap,
                          const int st[INST_STOR_COUNT], int usb20u,
                          int half);

/* A device's storage kind by its ids (record 26 section 6.5.5). */
#define INST_STOR_KIND_NONE     0
#define INST_STOR_KIND_BULK     1   /* USB\Class_08&SubClass_0{2,5,6}&Prot_50 */
#define INST_STOR_KIND_UAS      3
#define INST_STOR_KIND_UAS_UNIT 4
#define INST_STOR_KIND_UNIT     2   /* USBSTOR\GenDisk, GenCdRom, GenSfloppy */
#define INST_STOR_BULK_IDS 3
extern const char *const instStorBulkIds[INST_STOR_BULK_IDS];
int inst_stor_kind(const char *hw, size_t hwBytes, const char *compat,
                   size_t compatBytes);

/* ---- controller names (task 43.73; design record 23 section 5.13, record
 * 21 section 3.3) --------------------------------------------------------- */

/* The longest name, in characters: 98 SE's Device Manager showed a 48-
 * character name whole in the tree, in the Properties title and on the
 * General tab at 640x480 and the default font, and cut a 49-character one
 * in all three (task 43.73's reading); the table holds every name below. */
#define INST_NAME_MAX       46
#define INST_NAME_USB3      "USB 3 Controller (RDC)"
#define INST_NAME_TB1       "TB1 Controller (RDC)"
#define INST_NAME_TB2       "TB2 Controller (RDC)"
#define INST_NAME_TB3       "TB3 Controller (RDC)"
#define INST_NAME_USB4      "USB4 Router (RDC)"

/* A row: PCI vendor and device, the base (NHI rows only: INST_NB_*) and
 * the maker-and-product text the parentheses carry. */
#define INST_NB_USB3        0
#define INST_NB_TB2         1
#define INST_NB_TB3         2
#define INST_NB_USB4        3
#define INST_NB_TB1         4
typedef struct _INST_NAMEROW {
    INST_U32 Ven;
    INST_U32 Dev;
    int Base;
    const char *Product;
} INST_NAMEROW;
extern const INST_NAMEROW instXhciNames[];  /* xHCI controllers (0C0330) */
extern const int instXhciNameCount;
extern const INST_NAMEROW instNhiNames[];   /* xhcicm.inf's NHI ids      */
extern const int instNhiNameCount;
const char *inst_name_base(int base);
/* The canonical name of an xHCI controller (1: a row of the table, the
 * product in parentheses; 0: not one, the plain name) and of an NHI (1: a
 * row; 0: the class line's plain name). out holds at least
 * INST_NAME_MAX + 1 bytes. */
int inst_xhci_name(INST_U32 ven, INST_U32 dev, char *out, size_t cap);
int inst_nhi_name(INST_U32 ven, INST_U32 dev, char *out, size_t cap);
/* A devnode's canonical name: 1 for an xHCI controller (PCI\CC_0C0330 in
 * its ids) whose service is xhci98, or a PCI device whose service is
 * xhcicm (the NHI), out then the name; 0 for any other. */
int inst_dev_canon(const char *hw, size_t hwBytes, const char *compat,
                   size_t compatBytes, const char *service, char *out,
                   size_t cap);
/* The reconciliation of one controller's FriendlyName (record 23 section
 * 5.13): ours whether xhci98 drives it, canon its table name or NULL (an
 * id the table does not hold), current the FriendlyName now ("" none),
 * recorded the name this installer recorded writing or NULL. *record is
 * set to 1 when the record is to hold canon afterwards, 0 when it is to be
 * forgotten. */
#define INST_NAME_NONE      0   /* nothing written                          */
#define INST_NAME_SET       1   /* FriendlyName := canon                    */
#define INST_NAME_CLEAR     2   /* FriendlyName removed                     */
/* A disconnected node's recorded name is retained during an install. */
int inst_name_visit(int uninstall, int present);
/* x98State describes the legacy Names value for an adopted xHCI devnode. */
#define INST_NAME_X98_OFF      0
#define INST_NAME_X98_ABSENT   1
#define INST_NAME_X98_READ     2
#define INST_NAME_X98_UNREAD   3
#define INST_NAME_X98_ABSENT_EXACT 4
int inst_name_action(int ours, const char *canon, const char *current,
                     const char *recorded, int x98State,
                     const char *x98Recorded, int *record);

/* ---- the upgrade's changed-settings list (design record 0002, section 6.5) ---- */

/* One changed setting of xHCI98's, read before stage 1's first change and
 * listed, not carried across (Q33): its scope as the key it was read from
 * is worded (machine-wide, a device by its name and instance id, the mark
 * service's, the filter's, the Tree's notice), its xHCI98 name, and its
 * data, whole. The table of these entries is the list; each becomes lines
 * of the log. */
typedef struct _INST_UPG_SET {
    const char *Scope;
    const char *Name;
    const char *Value;      /* the value as read, already worded, whole    */
} INST_UPG_SET;

/* The value's characters on one line of the list: a longer value goes on
 * over continuation lines, so that no line is cut by the log's writer. */
#define INST_UPG_SET_CHUNK  160

/* The list's head (a draft): said once, then each changed setting's lines
 * (inst_upg_setting_line). */
const char *inst_upg_setting_head(void);

/* xHCI98's name for a setting as this project's, from the shipped settings
 * table (instValues[]): a setting the table holds in its controller form
 * keeps xHCI98's Xhci ("XhciMsiAvoid" gives "RdcUsbXhciMsiAvoid"), any
 * other the table holds drops it ("XhciCmMode" gives "RdcUsbCmMode"), any
 * case, so that a user who had tuned a value can set it again in this
 * project's USB Tree. A name the table holds in neither form
 * (TrayFasterNotice, the test build's) has no such name: 1 with out "", 0. */
int inst_upg_setting_rd(const char *name, char *out, size_t cap);

/* Line `part` (from 0) of a changed setting: part 0 "scope: name = " and
 * the value's first INST_UPG_SET_CHUNK characters, each further part
 * "  (continued) " and the next INST_UPG_SET_CHUNK, so that the parts'
 * value characters joined in order are the value whole; " (RDC name:
 * rdname)" ends the last part where the name has a project name. 1 the
 * line is written; 0 the setting has fewer parts (part 0 always is one);
 * -1 the line does not fit cap or the entry is not whole. */
int inst_upg_setting_line(const INST_UPG_SET *s, unsigned part, char *out,
                          size_t cap);

/* 1 when a plan or confirmation text begins with the upgrade's head
 * ("xHCI98 "): the front ends tell an upgrade run from an install's by it,
 * since the engine reports the upgrade to them only through this text. */
int inst_upg_text_head(const char *text);

/* ---- SYSTEM.INI's mouse line on 98, 98 SE and ME (design record 0292) ---- */
#define INST_VMD_OWN    "*vmouse, msmouse.vxd"  /* Windows' own value */
#define INST_VMD_NONE   0   /* no mouse=*vmd                               */
#define INST_VMD_FIX    1   /* one, and its value is to be put right       */
#define INST_VMD_LEFT   2   /* one, left: a mouse driver that does not
                               register with VMOUSE, WINUSB still loaded,
                               or a second line that loads a mouse VxD     */
/* SYSTEM.INI's text, len bytes of it: INST_VMD_*. With FIX, *at and *n are
 * the value's place: the bytes INST_VMD_OWN is to take. */
int inst_vmd_line(const char *text, unsigned long len, unsigned long *at,
                  unsigned long *n);

#endif /* INST_CORE_H */
