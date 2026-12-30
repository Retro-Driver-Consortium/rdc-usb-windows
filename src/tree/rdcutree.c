/*
 * xhcitr.c - XHCITR.EXE (32-bit) and XHCITR64.EXE (x64): the USB and
 * Thunderbolt tree with eject and tray icon (roadmap-usb4.md tasks 41-A.3
 * to 41-A.5; design record 25).
 *
 * WHAT IT DOES. One window laid out like a USB viewer: every USB host
 * controller Windows reports, its hubs, ports and devices with their
 * descriptors (section 5), and every Thunderbolt 3 / USB4 host interface
 * xhcicm.sys drives with its ports, routers, tunnels and the Windows
 * devices behind each tunnel (section 3). A unit behind a tunnel can be
 * stopped from the window or the notification-area icon, under record
 * 24's rules and the transaction of section 6.2. The icon polls
 * xhcicm.sys's query device once a second and says what changed (section
 * 7).
 *
 * RIGHTS. It runs as the invoker (xhcitr.manifest). Every device it opens
 * is opened with no access rights, and every IOCTL it sends is
 * FILE_ANY_ACCESS; the registry is read only. An eject Windows refuses for
 * want of rights is offered elevated on Vista and later (section 6.4).
 *
 * TARGETS AND BUILDS. ANSI C89, built with the in-repo MSVC 6.0 as
 * XHCITR.EXE (/SUBSYSTEM:WINDOWS,4.0) and with WDK 7.1's amd64 compiler as
 * XHCITR64.EXE (build.cmd). The import table names KERNEL32, USER32,
 * GDI32, ADVAPI32, SHELL32, COMCTL32 and COMDLG32 alone, each function a
 * row of xhcitr-imports.allow (check-imports.ps1);
 * every SetupAPI and configuration-manager routine, the security routines
 * and shell32's version are looked up at run time, so the one image starts
 * on Windows 98 SE. The pure half is tr_core.c (host suite test\test_tr.c);
 * record 24's unit rules and eject texts are xhciinst\inst_core.c's.
 */

#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#ifdef _WIN64
#define _WIN32_IE 0x0500
#endif
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commdlg.h>
#include <setupapi.h>
#include <dbt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../include/rdcu_version.h"
#include "../installer/rdcu_inst_core.h"
#include "../include/cm_status.h"
#include "../include/rdcu_cm_query.h"
#include "../include/rdcu_cm_ejask.h"
#include "rdcu_tr_cmsw.h"
#include "../installer/rdcu_inst_ej9x.h"
#include "rdcu_tr_core.h"
#include "rdcu_tr_log.h"
#include "rdcu_tr_lgx.h"
#include "../include/rdculogx.h"
#include "rdcu_tr_pci.h"
#include "rdcu_tr_net.h"
#include "rdcu_tr_diag.h"
#include "rdcu_tr_acpi.h"
#include "../include/rdcu_acpi.h"
#include "rdcu_tr_red.h"
#include "rdcu_tr_popw.h"
#include "rdcu_tr_res.h"
#include "../include/rdcu_qry.h"
#include "../include/rdcu_sfr.h"
#include "rdcu_tr_set.h"
#include "rdcu_tr_reg.h"
#include "rdcu_tr_rst.h"
#include "rdcu_tr_pswt.h"
#include "../installer/rdcu_inst_silent.h"
#include "../installer/rdcu_inst_safe.h"
#include "../installer/rdcu_inst_safew.h"
#include "../installer/rdcu_inst_trkeyw.h"
#include "rdcu_tr_wcm.h"
#include "rdcu_tr_wcmw.h"
#include "rdcu_tr_wcm.h"

static int report_snapshots(HANDLE f);
static void save_snapshot_dialog(void);
static void save_acpi_dialog(void);
static void set_block(TR_TEXT *t);
static int set_report_inputs(HANDLE f);
static int set_report_block(HANDLE f);
static int set_write_dword(const char *path, const char *name, DWORD v, int create);
static const char *setBlockFind;    /* set_block's search (49.38), or NULL */
static void settings_dialog(HWND owner, int tab, int dn);
static void set_snapshot_file(const char *dir, char *box, size_t cap);
static int setOpen;     /* the Settings window is open (one at a time) */
static int setMissed;   /* a refresh asked for while it was open (48.17) */
static void hk_fill(HWND dlg, int state);
static void hk_changed(HWND dlg);
static void quick_save(void);
static void snd_save(int on);
static TR_U32 hkKey;
static int hkRegistered;

#define XHCITR_VERSION XHCI_VER_STR

#ifdef _WIN64
#define TR_MY_NAME          "RDCUTR64.EXE"
typedef NOTIFYICONDATAA TR_NID;
#define TR_NID_V1           NOTIFYICONDATAA_V1_SIZE
#define TR_NID_V2           NOTIFYICONDATAA_V2_SIZE
#define TR_NID_VERSION(n)   ((n).uVersion)
#else
#define TR_MY_NAME          "RDCUTR32.EXE"
typedef TR_NIDA TR_NID;
#define TR_NID_V1           TR_NIDA_V1_BYTES
#define TR_NID_V2           TR_NIDA_V2_BYTES
#define TR_NID_VERSION(n)   ((n).uTimeoutOrVersion)
#endif

/* ---- numbers not in MSVC 6.0's SDK headers -------------------------------- */

#ifndef NIF_INFO
#define NIF_INFO            0x00000010
#endif
#ifndef NIM_SETVERSION
#define NIM_SETVERSION      0x00000004
#endif
#ifndef NIIF_INFO
#define NIIF_INFO           0x00000001
#define NIIF_WARNING        0x00000002
#endif
#ifndef DIGCF_DEVICEINTERFACE
#define DIGCF_DEVICEINTERFACE 0x00000010
#endif

#define TR_CR_SUCCESS               0x00000000UL
#define TR_CR_NO_SUCH_DEVINST       0x0000000DUL
#define TR_CR_NO_SUCH_VALUE         0x00000025UL
#define TR_CR_NO_MORE_LOG_CONF      0x0000000EUL
#define TR_CR_CALL_NOT_IMPLEMENTED  0x00000034UL
#define TR_CM_DRP_DEVICEDESC        0x00000001UL
#define TR_CM_DRP_HARDWAREID        0x00000002UL
#define TR_CM_DRP_COMPATIBLEIDS     0x00000003UL
#define TR_CM_DRP_SERVICE           0x00000005UL
#define TR_CM_DRP_CLASS             0x00000008UL
#define TR_CM_DRP_CLASSGUID         0x00000009UL
#define TR_CM_DRP_DRIVER            0x0000000AUL
#define TR_CM_DRP_FRIENDLYNAME      0x0000000DUL
#define TR_IOCTL_STORAGE_GET_DEVICE_NUMBER 0x002D1080UL
#define TR_CM_DRP_CAPABILITIES      0x00000010UL
#define TR_CM_DRP_LOWERFILTERS      0x00000013UL
#define TR_CM_DRP_BUSNUMBER         0x00000016UL
#define TR_CM_DRP_ADDRESS           0x0000001DUL
#define TR_CM_DEVCAP_REMOVABLE      0x00000004UL
#define TR_CM_DEVCAP_SURPRISEOK     0x00000080UL
#define TR_UI_NOT_OK                0x00000001UL
#define TR_LIVE_ACTIVE              1UL     /* CM_LIVE_ACTIVE (cm_live.h) */

#define TR_MSZ          1024
#define TR_MAX_DEVS     3072
#define TR_MAX_TNODES   4096
#define TR_MAX_CTRL     64
#define TR_MAX_UPORTS   1024
#define TR_NAME_LEN     320
#define TR_DETAIL_BYTES 65536
#define TR_EJ_DEVS      64
#define TR_PROP_SCRATCH 8192

#define WM_TRAYICON     (WM_APP + 1)
#define TIMER_POLL      1
#define TRAY_POLL_MS    1000    /* TIMER_POLL's period                    */
#define TIMER_CHANGE    2
#define TIMER_CLICK     3
#define TIMER_EJECT     4
#define WM_TREJECT      (WM_APP + 10)

/* GUID_DEVINTERFACE_DISK */
static const GUID trGuidDisk = {
    0x53F56307L, 0xB6BF, 0x11D0, { 0x94, 0xF2, 0x00, 0xA0, 0xC9, 0x1E, 0xFB, 0x8B }
};

/* GUID_DEVINTERFACE_USB_HOST_CONTROLLER */
static const GUID trGuidHc = {
    0x3ABF6F2DL, 0x71C4, 0x462A, { 0x8A, 0x92, 0x1E, 0x68, 0x61, 0xE6, 0xAF, 0x27 }
};

/* ---- the routines, looked up at run time ---------------------------------- */

typedef DWORD (WINAPI *PFN_CM_LOCATE)(DWORD *, char *, ULONG);
typedef DWORD (WINAPI *PFN_CM_STATUS)(ULONG *, ULONG *, DWORD, ULONG);
typedef DWORD (WINAPI *PFN_CM_REL)(DWORD *, DWORD, ULONG);
typedef DWORD (WINAPI *PFN_CM_ID)(DWORD, char *, ULONG, ULONG);
typedef DWORD (WINAPI *PFN_CM_PROP)(DWORD, ULONG, ULONG *, void *, ULONG *,
                                    ULONG);
typedef DWORD (WINAPI *PFN_CM_QREMOVE)(DWORD, ULONG);
typedef DWORD (WINAPI *PFN_CM_EJECT)(DWORD, PULONG, LPSTR, ULONG, ULONG);
typedef DWORD (WINAPI *PFN_CM_QANDR_W)(DWORD, PULONG, LPWSTR, ULONG, ULONG);
typedef DWORD (WINAPI *PFN_CM_LISTSIZE)(PULONG, PCSTR, ULONG);
/* LOG_CONF and RES_DES are DWORD_PTR: 8 bytes on x64. */
#ifdef _WIN64
typedef unsigned __int64 TR_CMH;
#else
typedef unsigned long TR_CMH;
#endif
typedef DWORD (WINAPI *PFN_CM_FIRSTLC)(TR_CMH *, DWORD, ULONG);
typedef DWORD (WINAPI *PFN_CM_NEXTRD)(TR_CMH *, TR_CMH, ULONG, ULONG *, ULONG);
typedef DWORD (WINAPI *PFN_CM_RDSIZE)(ULONG *, TR_CMH, ULONG);
typedef DWORD (WINAPI *PFN_CM_RDDATA)(TR_CMH, PVOID, ULONG, ULONG);
typedef DWORD (WINAPI *PFN_CM_FREEH)(TR_CMH);
typedef DWORD (WINAPI *PFN_CM_LIST)(PCSTR, PCHAR, ULONG, ULONG);
typedef HDEVINFO (WINAPI *PFN_GETCLASSDEVS)(const GUID *, PCSTR, HWND, DWORD);
typedef BOOL (WINAPI *PFN_ENUMIFACE)(HDEVINFO, PSP_DEVINFO_DATA, const GUID *,
                                     DWORD, PSP_DEVICE_INTERFACE_DATA);
typedef BOOL (WINAPI *PFN_IFACEDETAIL)(HDEVINFO, PSP_DEVICE_INTERFACE_DATA,
                                       PSP_DEVICE_INTERFACE_DETAIL_DATA_A,
                                       DWORD, PDWORD, PSP_DEVINFO_DATA);
typedef BOOL (WINAPI *PFN_DESTROY)(HDEVINFO);
/* The restart of a controller (record 25 section 27 item 2). */
typedef HDEVINFO (WINAPI *PFN_RST_CREATELIST)(const GUID *, HWND);
typedef BOOL (WINAPI *PFN_RST_OPENINFO)(HDEVINFO, PCSTR, HWND, DWORD,
                                        PSP_DEVINFO_DATA);
typedef BOOL (WINAPI *PFN_RST_DIPARAMS)(HDEVINFO, PSP_DEVINFO_DATA,
                                        PSP_DEVINSTALL_PARAMS_A);
typedef BOOL (WINAPI *PFN_RST_CIPARAMS)(HDEVINFO, PSP_DEVINFO_DATA,
                                        PSP_CLASSINSTALL_HEADER, DWORD);
typedef BOOL (WINAPI *PFN_RST_CALLCI)(DI_FUNCTION, HDEVINFO,
                                      PSP_DEVINFO_DATA);
/* The 98 SE and ME rescan (record 25 section 27 item 3). */
typedef DWORD (WINAPI *PFN_CM_REENUM)(DWORD, ULONG);

static struct {
    HMODULE SetupApi;
    HMODULE CfgMgr;
    PFN_CM_LOCATE Locate;
    PFN_CM_STATUS Status;
    PFN_CM_REL Child;
    PFN_CM_REL Sibling;
    PFN_CM_REL Parent;
    PFN_CM_ID DeviceId;
    PFN_CM_PROP Property;
    PFN_CM_QREMOVE QueryRemove;
    PFN_CM_QREMOVE Remove;
    PFN_CM_EJECT Eject;
    PFN_CM_QANDR_W QueryAndRemove;
    PFN_CM_LISTSIZE ListSize;   /* NT: a devnode's removal relations       */
    PFN_CM_LIST List;
    PFN_CM_FIRSTLC FirstLogConf;    /* the resources (both families)     */
    PFN_CM_NEXTRD NextResDes;
    PFN_CM_RDSIZE ResDesSize;
    PFN_CM_RDDATA ResDesData;
    PFN_CM_FREEH FreeLogConf;
    PFN_CM_FREEH FreeResDes;
    PFN_GETCLASSDEVS GetClassDevs;
    PFN_ENUMIFACE EnumIface;
    PFN_IFACEDETAIL IfaceDetail;
    PFN_DESTROY Destroy;
    PFN_RST_CREATELIST CreateList;  /* the restart (section 27)       */
    PFN_RST_OPENINFO OpenInfo;
    PFN_RST_DIPARAMS GetDiParams;
    PFN_RST_DIPARAMS SetDiParams;
    PFN_RST_CIPARAMS SetCiParams;
    PFN_RST_CALLCI CallCi;
    PFN_CM_REENUM Reenumerate;      /* 98 SE and ME: the restart's rescan */
} api;

/* ---- the model ----------------------------------------------------------- */

typedef struct _DNODE {
    DWORD Dn;
    int Parent;
    char Id[INST_ID_CHARS];
    char Desc[128];
    char Service[64];
    char Driver[128];
    char Hw[TR_MSZ];
    DWORD HwBytes;
    char Compat[TR_MSZ];
    DWORD CompatBytes;
    ULONG Status;
    ULONG Problem;
    int HasStatus;          /* Status and Problem were read                */
    ULONG Caps;
    int HasCaps;
    ULONG Bus;
    ULONG Addr;
    int HasLoc;
    int IsNhi;
    int IsUsbHc;
    int Candidate;
    int PortNhi;            /* a tunnel port of this NHI, by location, -1 */
    int PortIdx;
    int Verified;           /* ... of an NHI whose query answered          */
    int Prot;
    int UnitOf;
    int Ejectable;          /* a unit, not blocked                          */
    int IsDisk;             /* setup class DiskDrive                        */
    char Friendly[128];     /* disk or xHCI controller FriendlyName         */
    int IsXhci;
    char Canon[64];         /* NHI's canonical name (task 43.73)           */
    char Letters[TR_LETTERS_BYTES]; /* a disk's drive letters, where found  */
    char Cls[32];           /* the setup class                              */
    int ReadOk;             /* every property read whole                    */
    int Incomplete;         /* its children were not all read (the walk)    */
    int IsVolume;           /* setup class Volume                           */
    int IsHid;              /* an input device (tr_node_is_hid)             */
    int IsHubId;            /* its ids say a hub                            */
    int UPort;              /* the USB port it is the device of, or -1      */
    int UsbRule;            /* TR_UE_* for that device (section 6.5)        */
    const char *UsbWhy;
    int UsbOf;              /* the USB device whose set holds it, or -1     */
} DNODE;

typedef struct _WALK {
    DNODE *N;
    int Count;
    int Bad;
} WALK;

typedef struct _NHI {
    char Id[INST_ID_CHARS];
    int Node;
    char QName[24];
    int NameUnique;         /* no other NHI of the reading has QName       */
    int ByName;             /* the answer had no instance ID (98 SE, ME)   */
    unsigned char *QBuf;
    TR_QUERY Q;
    int HaveQ;              /* the query answered and names this NHI       */
    unsigned char Rec[CM_ST_MAX_BYTES];
    int HaveRec;            /* the registry record, read only              */
    const unsigned char *R; /* the record shown                            */
    char Why[160];
    MK_MARKS *M;            /* the marks answer (NT; 42-A.5)               */
    int MAnswered;          /* 1 read, 0 not served, -1 failed             */
    unsigned char *NBuf;    /* the networking answer (record 35 section 17) */
    TR_QNET N;
    int NAnswered;          /* 1 read, 0 not served, -1 failed             */
} NHI;

/* UCTRL.Drv: the driver a controller runs on, by its service. */
typedef struct _UCTRL {
    char Path[TR_NAME_LEN];
    char Hcd[16];
    char DrvKey[128];
    int Dn;
    char RootHub[TR_NAME_LEN];
    unsigned char Node[TR_NI_BYTES];
    int HaveNode;
    int Ours;               /* xhci98 drives it                            */
    int Drv;                /* TR_DRV_*: which of this project's drivers
                               runs it (design record 0064, section 9.2) */
    int RootErr;           /* its root hub: 1 not opened, 2 no answer     */
    char Behind[TR_NAME_CHARS + 16];
    /* The running driver's version (record 25 section 18): VerHave 1 when
     * the query's header answered, VerRunning its packed version, 0 from
     * a driver before 3.3.0.0. */
    int VerHave;
    TR_U32 VerRunning;
    /* The query's whole answer, read once a refresh when a device of this
     * controller is shown (section 19 item 5): XqState 0 not asked, 1
     * read, -1 refused or failed. */
    int XqState;
    unsigned char *Xq;
    TR_XHQ X;
    /* Task 49.43: the tolerance's holds, read through the door (tr_log.h
     * tr_tol_map): HoldState 1 read, -1 not (the door closed at level 0,
     * or a read failed), 0 not asked; Hold[loc] each location's TR_HOLD_*,
     * root port i + 1 at i, the hub locations after them. HoldSkip: the
     * tick before which the tray does not ask again (a slow answer). */
    int HoldState;
    TR_TOLMAP HoldMap;
    unsigned char Hold[2 * TR_TOL_MAX_LOCS];
    DWORD HoldSkip;
    /* Task 50.30 step 1 (record 25 section 26 item 1): the recovery-status
     * request, read with the holds at each refresh: RecState 1 read, 0
     * not asked or not served (a driver before it), -1 failed; RecFailed
     * the query's XHQ_F_FAILED where it is not served; RecName the name
     * Windows recorded for the newest record's VID:PID, or empty. */
    int RecState;
    int RecFailed;
    TR_XHR Rec;
    char RecName[96];
    /* Design record 0261: a controller of this project's drivers whose
     * start failed or that is not started. Down 1; DownDrv the driver
     * (TR_DRV_*), while Ours and Drv read as another driver's, so that no
     * reading of a running controller asks it. Path is empty where no door
     * opened (NT removes the driver's device after a failed start), else
     * the door that serves its log (98 SE and ME). */
    int Down;
    int DownDrv;
} UCTRL;

typedef struct _UPORT {
    int Ctrl;
    int ParentUp;               /* the hub's own port, -1 for the root hub  */
    int HubErr;                 /* a hub: 1 not opened, 2 no node answer    */
    char Hub[TR_NAME_LEN];      /* the hub to ask about this port           */
    char Path[64];
    TR_CONN Conn;
    int HaveConn;
    int Ex;
    int HaveV2;
    TR_U32 V2Proto;
    TR_U32 V2Flags;
    char DrvKey[128];
    int Dn;
    unsigned char *Cfg;
    DWORD CfgN;
    int CfgTried;
    int DescBusy;
    char HubName[TR_NAME_LEN];
    unsigned char HubNode[TR_NI_BYTES];
    int HaveHubNode;
    int Fetched;                /* strings and BOS asked                    */
    unsigned char *Bos;
    DWORD BosN;
    char Str[3][128];
    unsigned char StrRaw[3][256];
    DWORD StrN[3];
    int HaveStr[3];
    char Prod[128];             /* a counted device's product string, read
                                   by the notice's scan when it has no
                                   devnode (record 25 section 7.7 item 4) */
} UPORT;

#define K_ROOT      0
#define K_TBROOT    1
#define K_NHI       2
#define K_PORT      3
#define K_ROUTER    4
#define K_TUNNEL    5
#define K_DEV       6
#define K_USBROOT   7
#define K_CTRL      8
#define K_ROOTHUB   9
#define K_UPORT     10
#define K_NOTE      11
#define K_LOG       12      /* a driver log: A the controller or NHI, B
                               LOG_HCD or LOG_CM (record 25 section 3.5) */
#define LOG_HCD     0
#define LOG_CM      1
#define LOG_EHCI    2       /* rdcuehci's, any controller type (design
                               record 0064, section 9.2)                 */
#define K_PCI      13      /* PCI configuration: A the controller or NHI, B
                               LOG_HCD or LOG_CM (record 25 section 3.6) */
#define K_DIAG      14      /* the PCI and bridge diagnostics (record 25
                               section 20, revision 23)                  */
#define K_NET       15      /* Thunderbolt networking (record 35 section
                               17): A the NHI, B -1 the service, else
                               the link entry                            */

typedef struct _TNODE {
    int Parent;
    int Kind;
    int A;
    int B;
    int C;
    int Dn;
    char Label[200];
    char Key[280];
    HTREEITEM Item;
} TNODE;

static HINSTANCE hInst;
static int envNt;
static DWORD envMajor;
static DWORD envMinor;
static TR_OPTS opts;

static WALK gw;
static NHI nhi[TR_SNAP_NHI];
static int nhiCount;
static UCTRL *uc;
static int ucCount;
static UPORT *up;
static int upCount;
static TNODE *tn;
static int tnCount;
static int usbDevices;
/* The installed files' versions (record 25 section 18), read at each
 * refresh, and whether any running driver differs from its file. */
static TR_U32 verFileHcd[4];
static int verFileHcdOk;
static TR_U32 verFileCm[4];
static int verFileCmOk;
static int verWarn;
static DWORD hcdOpenError;      /* why controller 0's door did not open, 0
                                 * when it did (tr_door_stem) */
static const char *tr_door_stem(void);
static int hcdNameRefused;      /* controllers that did not name their key */
static int tbDevices;
static DWORD viewFlags = TR_V_DEFAULT;
static char detail[TR_DETAIL_BYTES];
/* Task 50.39: the details as shown and as saved, fitted (tr_fit_text). */
static char detailFit[TR_DETAIL_BYTES];

static HWND hTray;
static HWND hMain;
static HANDLE colWindowProcess;
static HWND hTree;
static HWND hEdit;
static HWND hStatus;
#ifdef RDCU_TREE_EARLY
static int statusStatic;
static TR_TREE_NODE earlyNodes[TR_MAX_TNODES];
static TR_TREE_ROW earlyRows[TR_MAX_TNODES];
static int earlyRowCount;
#endif
static HFONT hFixed;
static HACCEL hAccel;
static HICON hIconBig;
static HICON hIconSmall;
static int splitX = 300;     /* as the user set it, stored             */
static int drawnSplit = 300; /* as drawn: splitX clamped to the window  */
static int dragging;
static UINT msgTaskbarCreated;
static UINT msgShow;
static int shellV5;
static int shellV6;             /* XP and later: a balloon plays its own sound */
static int balloonNoSound;      /* the next balloon goes without its sound  */
static int qsSending;           /* the balloon being sent is the quick save's */
/* 98 SE: only a whole save's pop-up (an information one) names a slot, and
 * the pop-up queue drops its oldest information notice first, so one older
 * than TR_POP_QMAX + 1 later quick saves is gone; more slots than that, and a
 * slot is never reused while a pop-up naming it is out. A save not whole is
 * a warning, which the queue keeps longer: it names no folder (its text
 * does). */
#define QS_DIRS (TR_POP_QMAX + 8)
static char qsDirs[QS_DIRS][MAX_PATH + 64]; /* each quick-save balloon's folder */
static int qsDirN;              /* the quick-save balloons sent             */
static int iconAdded;
static int trayNoClick;     /* the button-up after a double click */
static int trayV3;          /* NIM_SETVERSION 3 took: WM_CONTEXTMENU comes */
/* The red icon (record 25 section 7.2.1): what tray_red last chose. */
#define TR_RED_HC_MAX   TR_MAX_CTRL
/* Room for every port of the model: red_slow hands over each counted
 * device, so the count, the first kind and the click's destination are
 * whole however many there are. */
#define TR_RED_DEV_MAX  TR_MAX_UPORTS
#define TR_RED_KEY      280     /* TNODE.Key's size: the same cut */
static HICON hIconRedSmall;
static int trayRedOn;
static char trayRedTip[128];
static char trayRedMenu[260];   /* 127 characters, each '&' doubled */
static char trayRedKey[TR_RED_KEY];
static TR_REDHC redHc[TR_RED_HC_MAX];
static char redHcKey[TR_RED_HC_MAX][TR_RED_KEY];
static int redHcCount;
static void red_hc_read(void);
static void hold_read_all(void);
static int hold_root(int c, TR_U32 port);
static int hold_hub_kinds(int c);
static void details_note(TR_TEXT *t, const char *s);
static void tray_red(void);
static void set_tool_fill(HWND dlg);
static void set_tool_option(HWND dlg, int id);
static int fastQuiet;
static void tray_update(void);
static int setToolRefresh;      /* a tool option asks for a scan after the window */
static TR_SNAP snapOld;
/* The poll's last answer per NHI, kept apart from the model the tree and
 * the details were built from (they change only with a refresh). */
static unsigned char *pollBuf[TR_SNAP_NHI];
static TR_QUERY pollQ[TR_SNAP_NHI];
static char pollId[TR_SNAP_NHI][INST_ID_CHARS];
static int viewStale;       /* the poll saw a change the tree does not show */
static int pollCount;
static char lastEvent[128];
static char trayUnitIds[64][INST_ID_CHARS];
static int trayUnitCount;
static int quitting;
static int firstBuild = 1;
static int reportMode;     /* a report decodes every descriptor */
/* Design record 0262: the controllers part carries the controller logs. */
static int collectMode;
/* Device-change broadcasts counted by the watcher thread (record 25
 * section 6.5), and the count read just before the model was. */
static volatile LONG chgCount;
static int watchOk;
/* XHCITR.EXE on 64-bit Windows with no XHCITR64.EXE beside it
 * (wow64_handoff): the restart is not offered there (R4). */
static int trWow64Limited;
static int rst_offered(int c);
static int rst_blocked(int c);
static void rst_ui(HWND owner, int c, int fromTray);
/* UI-owned: another restart or stop is refused through the answer. */
static int trActionBusy;
static struct _USBJOB *usbJob;
/* A restart's call or settle is running (in this process, or the elevated
 * run's while the window waits for it): no reading of the controller, the
 * hold job's included (record 25 section 27 item 4). */
static volatile int rstBusy;
/* Held by the hold job around each controller's read, and taken and given
 * back by a restart once rstBusy is set, so that no read is under way at
 * the call and none begins until rstBusy clears; made on the tray's
 * thread before the first job. */
static HANDLE holdGate;

/* ======================================================================== */
/* Small helpers                                                             */
/* ======================================================================== */

static const char *ej_why_not(int u);
static void usb_label(int d, char *out, size_t cap);
static const char *usb_suffix(int d);
static int usb_port_device(int d);
static int usb_listed(int d);
static const char *usb_why(int d);
static void details_eject(TR_TEXT *t, int d);
static void usb_derive(void);
static void log_node_add(int parentT, int which, int index, const char *id);
static void pci_node_add(int parentT, int which, int index, const char *id);
static void net_node_add(int parentT, int k, const char *id);
static void net_read_nhi(NHI *h);
static void details_net(TR_TEXT *t, int k, int link);
static void say(const char *text, int warn);
static void say_titled(const char *text, int warn, const char *title);
static void save_report_dialog(void);
static void collect_window_poll(void);
static int tree_model_alloc(void);
static void fast_scan(void);
static void stor_scan(void);
static int stor_setting(void);
static int fast_port(int k, TR_FAST *f, int ask);
static void fast_in(int k, TR_FAST_IN *in0, int ask);
static void fast_name(int k, char *out, size_t cap);
static unsigned int fast_vid(const UPORT *p);
static unsigned int fast_pid(const UPORT *p);

/* Windows 2000, whose devnode held for eject reads Code 24. */
static int env_w2k(void)
{
    return envNt && envMajor == 5 && envMinor == 0;
}

/* Code 24 is also 2000's failed start, so it reads as held for eject only
 * for a devnode this process stopped, until it starts again or leaves. */
static char w2kStopped[16][INST_ID_CHARS];
static int w2kStoppedN;

static void w2k_stopped_add(const char *id)
{
    int i;

    for (i = 0; i < w2kStoppedN; i++) {
        if (tr_eq(w2kStopped[i], id)) {
            return;
        }
    }
    if (w2kStoppedN == 16) {
        memmove(w2kStopped[0], w2kStopped[1], 15 * sizeof(w2kStopped[0]));
        w2kStoppedN = 15;
    }
    tr_copy(w2kStopped[w2kStoppedN++], id, sizeof(w2kStopped[0]));
}

static int w2k_stopped_has(const char *id)
{
    int i;

    for (i = 0; i < w2kStoppedN; i++) {
        if (tr_eq(w2kStopped[i], id)) {
            return 1;
        }
    }
    return 0;
}

/* The w2k argument of tr_held_for_eject for devnode n. */
static int w2k_code24(const DNODE *n)
{
    return tr_w2k_code24(env_w2k(), w2k_stopped_has(n->Id), n->UPort >= 0,
                         n->UPort >= 0 ? up[n->UPort].Conn.Config : 0);
}

/* 1 where named objects take Local\ and Global\: NT 5.0 and later. NT
 * before it has no such name spaces without Terminal Services (design
 * record 0065, section 6). */
static int env_ns(void)
{
    return envNt && envMajor >= 5;
}

static FARPROC proc(HMODULE module, const char *name)
{
    return module != NULL ? GetProcAddress(module, name) : NULL;
}

static void load_routines(void)
{
    api.SetupApi = inst_sys_load("setupapi.dll");
    api.CfgMgr = inst_sys_load("cfgmgr32.dll");
    api.Locate = (PFN_CM_LOCATE)proc(api.CfgMgr, "CM_Locate_DevNodeA");
    api.Status = (PFN_CM_STATUS)proc(api.CfgMgr, "CM_Get_DevNode_Status");
    api.Child = (PFN_CM_REL)proc(api.CfgMgr, "CM_Get_Child");
    api.Sibling = (PFN_CM_REL)proc(api.CfgMgr, "CM_Get_Sibling");
    api.Parent = (PFN_CM_REL)proc(api.CfgMgr, "CM_Get_Parent");
    api.DeviceId = (PFN_CM_ID)proc(api.CfgMgr, "CM_Get_Device_IDA");
    api.Property = (PFN_CM_PROP)proc(api.CfgMgr, "CM_Get_DevNode_Registry_PropertyA");
    api.QueryRemove = (PFN_CM_QREMOVE)proc(api.CfgMgr, "CM_Query_Remove_SubTree");
    api.Reenumerate = (PFN_CM_REENUM)proc(api.CfgMgr, "CM_Reenumerate_DevNode");
    api.Remove = (PFN_CM_QREMOVE)proc(api.CfgMgr, "CM_Remove_SubTree");
    api.FirstLogConf = (PFN_CM_FIRSTLC)proc(api.CfgMgr, "CM_Get_First_Log_Conf");
    api.NextResDes = (PFN_CM_NEXTRD)proc(api.CfgMgr, "CM_Get_Next_Res_Des");
    api.ResDesSize = (PFN_CM_RDSIZE)proc(api.CfgMgr, "CM_Get_Res_Des_Data_Size");
    api.ResDesData = (PFN_CM_RDDATA)proc(api.CfgMgr, "CM_Get_Res_Des_Data");
    api.FreeLogConf = (PFN_CM_FREEH)proc(api.CfgMgr, "CM_Free_Log_Conf_Handle");
    api.FreeResDes = (PFN_CM_FREEH)proc(api.CfgMgr, "CM_Free_Res_Des_Handle");
    api.Eject = (PFN_CM_EJECT)proc(api.CfgMgr, "CM_Request_Device_EjectA");
    if (api.Eject == NULL) {
        /* Windows 2000 exports it from setupapi.dll alone (record 24
         * section 7.2). */
        api.Eject = (PFN_CM_EJECT)proc(api.SetupApi, "CM_Request_Device_EjectA");
    }
    if (envNt) {
        /* The W form: Windows 2000's A form answers
         * CR_CALL_NOT_IMPLEMENTED and does nothing else (record 24
         * section 7.2). */
        api.QueryAndRemove = (PFN_CM_QANDR_W)proc(api.SetupApi,
                                                  "CM_Query_And_Remove_SubTreeW");
        if (api.QueryAndRemove == NULL) {
            api.QueryAndRemove = (PFN_CM_QANDR_W)proc(api.CfgMgr,
                                                      "CM_Query_And_Remove_SubTreeW");
        }
        api.ListSize = (PFN_CM_LISTSIZE)proc(api.CfgMgr, "CM_Get_Device_ID_List_SizeA");
        api.List = (PFN_CM_LIST)proc(api.CfgMgr, "CM_Get_Device_ID_ListA");
        if (api.ListSize == NULL || api.List == NULL) {
            api.ListSize = (PFN_CM_LISTSIZE)proc(api.SetupApi,
                                                 "CM_Get_Device_ID_List_SizeA");
            api.List = (PFN_CM_LIST)proc(api.SetupApi, "CM_Get_Device_ID_ListA");
        }
        api.GetClassDevs = (PFN_GETCLASSDEVS)proc(api.SetupApi, "SetupDiGetClassDevsA");
        api.EnumIface = (PFN_ENUMIFACE)proc(api.SetupApi, "SetupDiEnumDeviceInterfaces");
        api.IfaceDetail = (PFN_IFACEDETAIL)proc(api.SetupApi,
                                                "SetupDiGetDeviceInterfaceDetailA");
        api.Destroy = (PFN_DESTROY)proc(api.SetupApi, "SetupDiDestroyDeviceInfoList");
        /* The restart of a controller (record 25 section 27 item 2):
         * SetupAPI's property change, looked up like the rest. */
        api.CreateList = (PFN_RST_CREATELIST)proc(api.SetupApi,
                                                  "SetupDiCreateDeviceInfoList");
        api.OpenInfo = (PFN_RST_OPENINFO)proc(api.SetupApi,
                                              "SetupDiOpenDeviceInfoA");
        api.GetDiParams = (PFN_RST_DIPARAMS)proc(api.SetupApi,
                                                 "SetupDiGetDeviceInstallParamsA");
        api.SetDiParams = (PFN_RST_DIPARAMS)proc(api.SetupApi,
                                                 "SetupDiSetDeviceInstallParamsA");
        api.SetCiParams = (PFN_RST_CIPARAMS)proc(api.SetupApi,
                                                 "SetupDiSetClassInstallParamsA");
        api.CallCi = (PFN_RST_CALLCI)proc(api.SetupApi,
                                          "SetupDiCallClassInstaller");
    }
    if (tr_wcm_on()) {
        /* NT before 5.0 and Windows 95: the devices are rdc-winwdm's,
         * which no configuration manager there knows (design record 0065,
         * section 4); NT 4.0's own routines are not used. */
        memset(&api, 0, sizeof(api));
        api.Locate = tr_wcm_locate;
        api.Status = tr_wcm_status_of;
        api.Child = tr_wcm_child;
        api.Sibling = tr_wcm_sibling;
        api.Parent = tr_wcm_parent;
        api.DeviceId = tr_wcm_device_id;
        api.Property = tr_wcm_property;
        api.QueryRemove = tr_wcm_query_remove;
        api.Remove = tr_wcm_remove;
        api.Eject = tr_wcm_eject;
        api.QueryAndRemove = tr_wcm_query_and_remove;
        api.ListSize = tr_wcm_list_size;
        api.List = tr_wcm_list;
    }
}

static void join(char *out, size_t cap, const char *a, const char *b)
{
    tr_sprintf(out, cap, "%s\\%s", a, b);
}

/* A string value: 1 read, 0 absent, -1 unreadable. */
static int reg_text(HKEY rootKey, const char *path, const char *name,
                    char *outText, DWORD cap)
{
    HKEY k;
    DWORD t;
    DWORD n = cap - 1;
    LONG r;

    outText[0] = '\0';
    if (RegOpenKeyExA(rootKey, path, 0, KEY_READ, &k) != ERROR_SUCCESS) {
        return -1;
    }
    r = RegQueryValueExA(k, name, NULL, &t, (LPBYTE)outText, &n);
    RegCloseKey(k);
    if (r == ERROR_FILE_NOT_FOUND) {
        outText[0] = '\0';
        return 0;
    }
    if (r != ERROR_SUCCESS || (t != REG_SZ && t != REG_EXPAND_SZ)) {
        outText[0] = '\0';
        return -1;
    }
    outText[n < cap ? n : cap - 1] = '\0';
    return 1;
}

static const char *first_hw(const DNODE *d)
{
    return d->Hw[0] ? d->Hw : d->Id;
}

static int dn_started(const DNODE *d)
{
    return (d->Status & INST_DN_STARTED) != 0 && d->Problem == 0;
}

static int dn_known_down(const DNODE *d)
{
    /* A status that was not read says nothing: such a controller is taken
     * as running, as before. */
    return d->HasStatus && !dn_started(d);
}

static const char *dn_name(const DNODE *d)
{
    if (d->IsXhci) {
        if (d->Friendly[0]) {
            return d->Friendly;
        }
    } else if (d->Canon[0]) {
        return d->Canon;
    }
    return d->Desc[0] ? d->Desc : first_hw(d);
}

static int legacy_nt(void)
{
    return envNt && envMajor >= 3 && envMajor < 5;
}

#define TR_HOST_DEVICES "SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Devices"

/* The driver (software) key of a devnode, relative to HKLM. */
static void driver_key_path(const DNODE *d, char *path, size_t cap)
{
    join(path, cap, envNt && envMajor >= 3 && envMajor < 5
         ? "SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Devices" : envNt ? "SYSTEM\\CurrentControlSet\\Control\\Class"
                          : "System\\CurrentControlSet\\Services\\Class",
         d->Driver);
}

/* ======================================================================== */
/* The drivers' logging levels (record 25 section 7.5)                      */
/* ======================================================================== */

/* The devices of each driver whose level is read and set, from the last
 * walk: xhci98's controllers and xhcicm's NHIs, by service and a PCI
 * instance ID, each with a driver key of the configuration manager's
 * form. */
typedef struct _LVDEV {
    int Dn;
    TR_LEVEL L;
} LVDEV;

/* The two drivers' controllers, and since task 49.38 a third list, the
 * present UAS drives (SET_UAS), for the Settings window's drive rows. */
#define SET_UAS             TR_LV_DRIVERS
#define SET_NET             (SET_UAS + 1)
#define SET_CLASS           (SET_NET + 1)

/* Driver d's (TR_LV_*) level line and first radio button in the Logging
 * level window (design record 0064, section 9.3). */
#define IDC_LV_NOW(d)   ((d) == TR_LV_EHCI ? IDC_LV_NOW2 : IDC_LV_NOW0 + (d))
#define IDC_LV_R(d)     ((d) == TR_LV_EHCI ? IDC_LV_R2 : (d) == TR_LV_XHCICM ? IDC_LV_R1 : IDC_LV_R0)
static LVDEV lvDev[SET_CLASS + 1][TR_MAX_CTRL];
static int lvCount[SET_CLASS + 1];

static int lv_is_controller(const DNODE *d, int driver)
{
    return tr_eq(d->Service, tr_level_driver(driver)) &&
           inst_starts(d->Id, "PCI\\");
}

static int lv_is_device(const DNODE *d, int driver)
{
    return lv_is_controller(d, driver) &&
           (legacy_nt() ? tr_wcm_pci_key_ok(d->Driver)
                        : tr_driver_key_ok(d->Driver));
}

static int lv_has_controller_id(const char *id, int driver)
{
    int i;

    if (*id != '\0') {
        for (i = 0; i < gw.Count; i++) {
            if (lv_is_controller(&gw.N[i], driver) && tr_eq(gw.N[i].Id, id)) {
                return 1;
            }
        }
    }
    return 0;
}

static void read_setting_dword(HKEY k, const char *name, TR_RVAL *v)
{
    DWORD type = 0;
    BYTE data[4];
    DWORD n = sizeof(data);
    LONG r = RegQueryValueExA(k, name, NULL, &type, data, &n);

    tr_rv_from_query(r == ERROR_SUCCESS ? TR_Q_OK
                     : r == ERROR_FILE_NOT_FOUND ? TR_Q_NOT_FOUND
                     : r == ERROR_MORE_DATA ? TR_Q_MORE_DATA
                                            : TR_Q_ERROR,
                     (TR_U32)type, (TR_U32)n, data, v);
}

/* A driver's level value in the machine-wide key (task 42-A.17): absent
 * when the key is not there. */
static void lv_machine(int driver, TR_RVAL *m)
{
    HKEY k;
    LONG r;

    m->State = TR_RV_UNREAD;
    m->Value = 0;
    r = RegOpenKeyExA(HKEY_LOCAL_MACHINE, TR_LV_MACHINE_KEY, 0,
                      KEY_QUERY_VALUE, &k);
    if (r == ERROR_FILE_NOT_FOUND) {
        m->State = TR_RV_ABSENT;
    } else if (r == ERROR_SUCCESS) {
        read_setting_dword(k, tr_level_value_name(driver), m);
        RegCloseKey(k);
    }
}

/* Devnode dn's level as its driver reads it: the machine-wide value when
 * it is there, else its driver key's. */
static void lv_read(int dn, int driver, TR_LEVEL *l)
{
    char path[300];
    HKEY k;
    TR_RVAL cur;
    TR_RVAL m;

    cur.State = TR_RV_UNREAD;
    cur.Value = 0;
    driver_key_path(&gw.N[dn], path, sizeof(path));
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_QUERY_VALUE, &k) ==
        ERROR_SUCCESS) {
        read_setting_dword(k, tr_level_value_name(driver), &cur);
        RegCloseKey(k);
    }
    lv_machine(driver, &m);
    tr_level_pick(&m, &cur, l);
}

/* Whether the walk in gw holds a device of driver d whose driver key the
 * Tree reads (design record 0255: the Action menu's Settings... for an
 * rdcuehci node, before lv_collect has run). */
static int lv_any_device(int d)
{
    int i;

    for (i = 0; i < gw.Count; i++) {
        if (lv_is_device(&gw.N[i], d)) {
            return 1;
        }
    }
    return 0;
}

/* Every device's level, from the walk in gw. */
static void lv_collect(void)
{
    int d;
    int i;

    for (d = 0; d < TR_LV_DRIVERS; d++) {
        lvCount[d] = 0;
        for (i = 0; i < gw.Count && lvCount[d] < TR_MAX_CTRL; i++) {
            if (lv_is_device(&gw.N[i], d)) {
                LVDEV *v = &lvDev[d][lvCount[d]++];
                v->Dn = i;
                lv_read(i, d, &v->L);
            }
        }
    }
}

/* The levels block: the report's, and the dialog's list; lv_block
 * writes it fitted (task 50.39). */
static void lv_block_raw(TR_TEXT *t)
{
    int d;
    int i;

    lv_collect();
    for (d = 0; d < TR_LV_DRIVERS; d++) {
        TR_RVAL m;
        lv_machine(d, &m);
        tr_level_head(t, d, lvCount[d], &m);
        for (i = 0; i < lvCount[d]; i++) {
            tr_level_device(t, d, dn_name(&gw.N[lvDev[d][i].Dn]),
                            &lvDev[d][i].L);
        }
    }
}

static void lv_block(TR_TEXT *t)
{
    static char raw[TR_DETAIL_BYTES];
    TR_TEXT r;

    tr_text_init(&r, raw, sizeof(raw));
    lv_block_raw(&r);
    tr_text_mark_cut(&r);
    tr_fit_text(t, raw, TR_TEXT_COLS);
    tr_text_mark_cut(t);
}

/* One line of a device's details: its level. */
static void lv_details(TR_TEXT *t, int dn, int driver)
{
    TR_LEVEL l;
    char line[96];

    if (dn < 0 || !lv_is_device(&gw.N[dn], driver)) {
        return;
    }
    lv_read(dn, driver, &l);
    tr_level_line(driver, &l, line, sizeof(line));
    tr_printf(t, "  Logging level: %s\n", line);
}

/* Writes the levels asked (level[driver] 0-4, or -1 for none) into every
 * device of each driver the walk in gw found, and reads each back.
 * XHCIINST's exit code; the outcome, one line a driver, in msg. Only the
 * two values, only in those keys, and only 0-4. Where the driver's value
 * is set machine-wide (task 42-A.17), that one value is the one in force
 * for every device, so it is the one written, and the devices' own are
 * left as they are. */
static int lv_set(const int *level, char *msg, size_t cap)
{
    TR_TEXT t;
    int d;
    int i;
    int wrote = 0;
    int failed = 0;
    int changed = 0;        /* a value written, verified or not */

    tr_text_init(&t, msg, cap);
    lv_collect();
    /* rdcuxhci and rdcuehci read one machine-wide RdcUsbLogVerbosity
     * (design record 0064, section 9.3): two levels asked for them while
     * it is set would write it twice, the second over the first. */
    if (level[TR_LV_XHCI98] >= 0 && level[TR_LV_EHCI] >= 0 &&
        level[TR_LV_XHCI98] != level[TR_LV_EHCI]) {
        TR_RVAL shared;
        lv_machine(TR_LV_XHCI98, &shared);
        if (legacy_nt() || shared.State != TR_RV_ABSENT) {
            tr_printf(&t, "rdcuxhci and rdcuehci both read the machine-wide "
                          "RdcUsbLogVerbosity, so they take one level: %d and "
                          "%d were asked; nothing written.\n",
                      level[TR_LV_XHCI98], level[TR_LV_EHCI]);
            return INST_EXIT_REFUSED;
        }
    }
    for (d = 0; d < TR_LV_DRIVERS; d++) {
        const char *name = tr_level_value_name(d);
        int ok = 0;
        DWORD v;
        if (level[d] < 0) {
            continue;
        }
        if (level[d] > TR_LV_MAX) {
            tr_printf(&t, "%s: %d is out of range; nothing written.\n",
                      tr_level_driver(d), level[d]);
            failed++;
            continue;
        }
        v = (DWORD)level[d];
        /* On NT 3.1 to 4.0 the host copies each INF's AddReg values over
         * the hosted devices' keys at every start, so a level written
         * there would not outlast a restart: every driver's level goes to
         * the machine-wide key, which each reads first (design record
         * 0286). */
        if (legacy_nt()) {
            /* The names as literals rather than through
             * tr_level_value_name, so that scripts\check-settings.ps1 can
             * match each write to its documented setting. */
            int e = d == TR_LV_XHCICM
                        ? set_write_dword(TR_LV_MACHINE_KEY, TR_LV_NAME_XHCICM, v, 1)
                        : set_write_dword(TR_LV_MACHINE_KEY, TR_LV_NAME_XHCI98, v, 1);
            if (e == 0) {
                wrote++;
                tr_printf(&t, "%s set to %d - %s, machine-wide (Services\\RdcUsb).\n",
                          name, level[d], tr_level_text(v));
            } else {
                failed++;
                changed += e == -1;
                tr_printf(&t, "%s could not be saved and verified "
                             "machine-wide (error %d).\n", name, e);
            }
            continue;
        }
        if (lvCount[d] == 0) {
            tr_printf(&t, "%s: no device is driven by %s; nothing written.\n",
                      tr_level_driver(d), tr_level_driver(d));
            failed++;
            continue;
        }
        {
            TR_RVAL m;
            lv_machine(d, &m);
            if (m.State != TR_RV_ABSENT) {
                HKEY k;
                LONG r = RegOpenKeyExA(HKEY_LOCAL_MACHINE, TR_LV_MACHINE_KEY,
                                       0, KEY_SET_VALUE | KEY_QUERY_VALUE, &k);
                if (r == ERROR_SUCCESS) {
                    r = RegSetValueExA(k, name, 0, REG_DWORD,
                                       (const BYTE *)&v, sizeof(v));
                    if (r == ERROR_SUCCESS) {
                        changed++;
                    }
                    RegCloseKey(k);
                }
                for (i = 0; i < lvCount[d]; i++) {
                    lv_read(lvDev[d][i].Dn, d, &lvDev[d][i].L);
                    if (lvDev[d][i].L.State == TR_RV_DWORD &&
                        lvDev[d][i].L.Value == v) {
                        ok++;
                    }
                }
                if (r != ERROR_SUCCESS) {
                    tr_printf(&t, "%s: %s was not written machine-wide "
                              "(error %ld).\n", tr_level_driver(d), name,
                              (long)r);
                    failed++;
                } else if (ok != lvCount[d]) {
                    tr_printf(&t, "%s: %s machine-wide did not read back as "
                              "written.\n", tr_level_driver(d), name);
                    failed++;
                } else {
                    wrote += ok;
                    tr_printf(&t, "%s: %s set to %d - %s, machine-wide "
                              "(Services\\RdcUsb), for every %s.\n",
                              tr_level_driver(d), name, level[d],
                              tr_level_text(v),
                              d == TR_LV_XHCICM ? "host interface"
                                                : "controller");
                }
                continue;
            }
        }
        for (i = 0; i < lvCount[d]; i++) {
            const DNODE *n = &gw.N[lvDev[d][i].Dn];
            char path[300];
            HKEY k;
            LONG r;
            driver_key_path(n, path, sizeof(path));
            r = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0,
                              KEY_SET_VALUE | KEY_QUERY_VALUE, &k);
            if (r == ERROR_SUCCESS) {
                r = RegSetValueExA(k, name, 0, REG_DWORD, (const BYTE *)&v,
                                   sizeof(v));
                if (r == ERROR_SUCCESS) {
                    changed++;
                }
                RegCloseKey(k);
            }
            lv_read(lvDev[d][i].Dn, d, &lvDev[d][i].L);
            if (r == ERROR_SUCCESS && lvDev[d][i].L.State == TR_RV_DWORD &&
                lvDev[d][i].L.Value == v) {
                ok++;
                wrote++;
            } else if (r != ERROR_SUCCESS) {
                tr_printf(&t, "%s: %s was not written for %s (error %ld).\n",
                          tr_level_driver(d), name, dn_name(n), (long)r);
                failed++;
            } else {
                tr_printf(&t, "%s: %s for %s did not read back as written.\n",
                          tr_level_driver(d), name, dn_name(n));
                failed++;
            }
        }
        if (ok > 0) {
            tr_printf(&t, "%s: %s set to %d - %s, for %d %s%s.\n",
                      tr_level_driver(d), name, level[d],
                      tr_level_text(v), ok,
                      d == TR_LV_XHCICM ? "host interface" : "controller",
                      tr_plural(ok));
        }
    }
    /* Plain LF lines, none at the end: the text goes to a message box, the
     * console or the window's section. */
    {
        char *s = msg;
        char *o = msg;
        for (; *s != '\0'; s++) {
            if (*s != '\r') {
                *o++ = *s;
            }
        }
        while (o > msg && o[-1] == '\n') {
            o--;
        }
        *o = '\0';
    }
    if (failed == 0 && wrote > 0) {
        return INST_EXIT_DONE;
    }
    /* 2 when anything in the registry changed, so the caller offers the
     * restart; 1 only when nothing did. */
    return wrote > 0 || changed > 0 ? INST_EXIT_FAILED : INST_EXIT_REFUSED;
}

/* ======================================================================== */
/* The device tree (record 24 section 4.1, adapted from xhciinst.c)          */
/* ======================================================================== */

/* A property into buf (cap bytes, two NULs kept). The configuration
 * manager writes into a scratch buffer larger than any field and the
 * result is copied when it fits cap, as the routine answered before: the
 * routine's honouring of the length it is given is not read on 98 SE and
 * ME, and a heap corruption was seen there (T.7 leg). */
static DWORD cm_prop(DWORD dn, ULONG prop, char *buf, DWORD cap, DWORD *bytes)
{
    char scratch[TR_PROP_SCRATCH];
    ULONG type;
    ULONG n = TR_PROP_SCRATCH - 64;
    DWORD cr = 0xFFFFFFFFUL;

    memset(buf, 0, cap);
    memset(scratch, 0, sizeof(scratch));
    if (api.Property != NULL && cap >= 2) {
        cr = api.Property(dn, prop, &type, scratch, &n, 0);
    }
    if (cr != TR_CR_SUCCESS || n > TR_PROP_SCRATCH - 64) {
        n = 0;
    } else {
        if (n > cap - 2) {
            cr = 0x0000001AUL;      /* CR_BUFFER_SMALL, as before */
            n = 0;
        } else {
            memcpy(buf, scratch, n);
        }
    }
    if (bytes != NULL) {
        *bytes = n;
    }
    return cr;
}

static DWORD dword_prop(DWORD dn, ULONG prop, ULONG *value)
{
    ULONG type;
    ULONG n = sizeof(ULONG);

    if (api.Property == NULL) {
        return 0xFFFFFFFFUL;
    }
    return api.Property(dn, prop, &type, value, &n, 0);
}

static int prop_ok(DWORD cr)
{
    return cr == TR_CR_SUCCESS || cr == TR_CR_NO_SUCH_VALUE;
}

/* 98 and ME: a value of HKLM\Enum\<id>, the authority for the id lists
 * (the configuration manager's answer stops at the first id there). */
static int prop9x(DWORD dn, const char *id, ULONG prop, const char *name,
                  char *buf, DWORD cap)
{
    char path[INST_ID_CHARS + 16];
    char tmp[TR_MSZ];
    int r;

    /* 0xFFFF names a value the registry alone holds: no call for it. */
    if (prop != 0xFFFFUL) {
        cm_prop(dn, prop, buf, cap, NULL);
    } else {
        memset(buf, 0, cap);
    }
    tr_sprintf(path, sizeof(path), "Enum\\%s", id);
    r = reg_text(HKEY_LOCAL_MACHINE, path, name, tmp, cap - 2 < sizeof(tmp)
                                                       ? cap - 2 : sizeof(tmp));
    if (r > 0) {
        memset(buf, 0, cap);
        tr_copy(buf, tmp, cap - 2);
    }
    return r >= 0 || buf[0] != '\0';
}

static int dn_read(DNODE *t)
{
    ULONG status;
    ULONG problem;
    DWORD bytes;
    int ok = 1;

    if (api.DeviceId(t->Dn, t->Id, sizeof(t->Id), 0) != TR_CR_SUCCESS) {
        t->Id[0] = '\0';
        return 0;
    }
    if (envNt) {
        if (!prop_ok(cm_prop(t->Dn, TR_CM_DRP_HARDWAREID, t->Hw, sizeof(t->Hw),
                             &bytes))) {
            ok = 0;
        }
        t->HwBytes = bytes;
        if (!prop_ok(cm_prop(t->Dn, TR_CM_DRP_COMPATIBLEIDS, t->Compat,
                             sizeof(t->Compat), &bytes))) {
            ok = 0;
        }
        t->CompatBytes = bytes;
        if (!prop_ok(cm_prop(t->Dn, TR_CM_DRP_DRIVER, t->Driver,
                             sizeof(t->Driver), NULL)) ||
            !prop_ok(cm_prop(t->Dn, TR_CM_DRP_SERVICE, t->Service,
                             sizeof(t->Service), NULL))) {
            ok = 0;
        }
        cm_prop(t->Dn, TR_CM_DRP_DEVICEDESC, t->Desc, sizeof(t->Desc), NULL);
        {
            /* The class decides what is an input device or a disk
             * (record 25 section 6.5): a failed read is a node not read. */
            if (!prop_ok(cm_prop(t->Dn, TR_CM_DRP_CLASS, t->Cls, sizeof(t->Cls),
                                 NULL))) {
                ok = 0;
            }
            if (t->Cls[0] == '\0') {
                /* Windows 2000 gives a USB disk its class GUID alone, no
                 * class name (run 42): the name is its class key's. */
                char guid[64];
                char path[128];
                if (cm_prop(t->Dn, TR_CM_DRP_CLASSGUID, guid, sizeof(guid),
                            NULL) == TR_CR_SUCCESS && guid[0] == '{') {
                    join(path, sizeof(path),
                         "SYSTEM\\CurrentControlSet\\Control\\Class", guid);
                    reg_text(HKEY_LOCAL_MACHINE, path, "Class", t->Cls,
                             sizeof(t->Cls));
                }
            }
            t->IsDisk = tr_eq(t->Cls, "DiskDrive");
            t->IsVolume = tr_eq(t->Cls, "Volume");
            if (t->IsDisk) {
                cm_prop(t->Dn, TR_CM_DRP_FRIENDLYNAME, t->Friendly,
                        sizeof(t->Friendly), NULL);
            }
        }
        t->HasCaps = dword_prop(t->Dn, TR_CM_DRP_CAPABILITIES, &t->Caps) ==
                     TR_CR_SUCCESS;
        t->HasLoc = dword_prop(t->Dn, TR_CM_DRP_BUSNUMBER, &t->Bus) ==
                        TR_CR_SUCCESS &&
                    dword_prop(t->Dn, TR_CM_DRP_ADDRESS, &t->Addr) ==
                        TR_CR_SUCCESS;
    } else {
        char path[300];
        char text[64];
        if (!prop9x(t->Dn, t->Id, TR_CM_DRP_HARDWAREID, "HardwareID", t->Hw,
                    sizeof(t->Hw)) ||
            !prop9x(t->Dn, t->Id, TR_CM_DRP_COMPATIBLEIDS, "CompatibleIDs",
                    t->Compat, sizeof(t->Compat)) ||
            !prop9x(t->Dn, t->Id, TR_CM_DRP_DRIVER, "Driver", t->Driver,
                    sizeof(t->Driver))) {
            ok = 0;
        }
        prop9x(t->Dn, t->Id, TR_CM_DRP_DEVICEDESC, "DeviceDesc", t->Desc,
               sizeof(t->Desc));
        {
            char letters[32];
            if (!prop9x(t->Dn, t->Id, TR_CM_DRP_CLASS, "Class", t->Cls,
                        sizeof(t->Cls))) {
                ok = 0;
            }
            t->IsDisk = tr_eq(t->Cls, "DiskDrive");
            if (t->IsDisk) {
                /* The 9x storage stack records the letters it gave the
                 * disk in its Enum key. */
                prop9x(t->Dn, t->Id, TR_CM_DRP_FRIENDLYNAME, "FriendlyName",
                       t->Friendly, sizeof(t->Friendly));
                letters[0] = '\0';
                if (prop9x(t->Dn, t->Id, 0xFFFFUL, "CurrentDriveLetterAssignment",
                           letters, sizeof(letters))) {
                    tr_letters_add(t->Letters, letters);
                }
            }
        }
        t->HwBytes = (DWORD)inst_ids_split(t->Hw, sizeof(t->Hw));
        t->CompatBytes = (DWORD)inst_ids_split(t->Compat, sizeof(t->Compat));
        if (t->Driver[0] != '\0') {
            /* 98 and ME bind a WDM driver by the driver key's NTMPDriver;
             * an IOS miniport is named by PortDriver, a disk by DevLoader. */
            driver_key_path(t, path, sizeof(path));
            if (reg_text(HKEY_LOCAL_MACHINE, path, "NTMPDriver", text,
                         sizeof(text)) > 0) {
                char *dot = strchr(text, '.');
                if (dot != NULL) {
                    *dot = '\0';
                }
                tr_copy(t->Service, text, sizeof(t->Service));
            } else if (reg_text(HKEY_LOCAL_MACHINE, path, "PortDriver", text,
                                sizeof(text)) > 0 ||
                       reg_text(HKEY_LOCAL_MACHINE, path, "DevLoader", text,
                                sizeof(text)) > 0) {
                tr_copy(t->Service, text, sizeof(t->Service));
            }
        }
    }
    t->IsXhci = inst_msz_has(t->Hw, t->HwBytes, "PCI\\CC_0C0330") ||
                inst_msz_has(t->Compat, t->CompatBytes, "PCI\\CC_0C0330");
    if (t->IsXhci) {
        if (envNt) {
            cm_prop(t->Dn, TR_CM_DRP_FRIENDLYNAME, t->Friendly,
                    sizeof(t->Friendly), NULL);
        } else {
            prop9x(t->Dn, t->Id, TR_CM_DRP_FRIENDLYNAME, "FriendlyName",
                   t->Friendly, sizeof(t->Friendly));
        }
    } else {
        inst_dev_canon(t->Hw, t->HwBytes, t->Compat, t->CompatBytes, t->Service,
                       t->Canon, sizeof(t->Canon));
    }
    tr_tidy_name(t->Desc);
    tr_tidy_name(t->Friendly);
    if (api.Status(&status, &problem, t->Dn, 0) == TR_CR_SUCCESS) {
        t->Status = status;
        t->Problem = (status & INST_DN_HAS_PROBLEM) ? problem : 0;
        t->HasStatus = 1;
    } else {
        ok = 0;
    }
    t->IsHid = tr_node_is_hid(t->Id, t->Hw, t->HwBytes, t->Compat, t->CompatBytes,
                              t->Service, t->Cls);
    t->IsHubId = tr_node_is_hub(t->Hw, t->HwBytes, t->Compat, t->CompatBytes);
    t->ReadOk = ok;
    return ok;
}

static void walk_from(WALK *w, DWORD dn, int parent, int depth)
{
    DWORD child;
    DWORD sib;
    DWORD cr;
    int me;

    for (;;) {
        DNODE *t;
        if (w->Count >= TR_MAX_DEVS) {
            w->Bad++;
            if (parent >= 0) {
                w->N[parent].Incomplete = 1;
            }
            return;
        }
        me = w->Count++;
        t = &w->N[me];
        memset(t, 0, sizeof(*t));
        t->Dn = dn;
        t->Parent = parent;
        t->UnitOf = -1;
        t->PortNhi = -1;
        t->UPort = -1;
        t->UsbOf = -1;
        if (!dn_read(t)) {
            /* The tree's root has no registry entry of its own on NT. */
            if (parent >= 0 || t->Id[0] == '\0') {
                w->Bad++;
            }
        }
        cr = api.Child(&child, dn, 0);
        if (cr == TR_CR_SUCCESS) {
            if (depth >= 32) {
                w->Bad++;
                w->N[me].Incomplete = 1;
            } else {
                walk_from(w, child, me, depth + 1);
            }
        } else if (cr != TR_CR_NO_SUCH_DEVINST) {
            w->Bad++;
            w->N[me].Incomplete = 1;
        }
        cr = api.Sibling(&sib, dn, 0);
        if (cr != TR_CR_SUCCESS) {
            if (cr != TR_CR_NO_SUCH_DEVINST) {
                w->Bad++;
                if (parent >= 0) {
                    w->N[parent].Incomplete = 1;
                }
            }
            return;
        }
        dn = sib;
    }
}

/* The whole tree into w; 0 when the routines are missing. */
static int walk_into(WALK *w, DNODE *nodes)
{
    DWORD root;
    int i;

    w->Count = 0;
    w->Bad = 0;
    w->N = nodes;
    if (api.Locate == NULL || api.Child == NULL || api.Sibling == NULL ||
        api.DeviceId == NULL || api.Status == NULL ||
        api.Locate(&root, NULL, 0) != TR_CR_SUCCESS) {
        return 0;
    }
    walk_from(w, root, -1, 0);
    if (!tr_wcm_whole()) {
        /* rdc-winwdm's list not whole: no node is taken as read whole, so
         * nothing is offered on it (design record 0065, section 4). */
        w->Bad++;
        for (i = 0; i < w->Count; i++) {
            w->N[i].Incomplete = 1;
        }
    }
    for (i = 0; i < w->Count; i++) {
        DNODE *t = &w->N[i];
        t->IsNhi = inst_tb_is_nhi(t->Hw, t->HwBytes, t->Compat, t->CompatBytes,
                                  t->Service);
        t->IsUsbHc = inst_tb_is_usbhc(t->Hw, t->HwBytes, t->Compat,
                                      t->CompatBytes, t->Service);
        t->Candidate = inst_tb_candidate(t->Hw, t->HwBytes);
    }
    return 1;
}

/* UI and synchronous callers may allocate the walk on demand. */
static int walk(WALK *w)
{
    if (w->N == NULL) {
        w->N = (DNODE *)calloc(TR_MAX_DEVS, sizeof(DNODE));
        if (w->N == NULL) {
            w->Count = 0;
            w->Bad = 0;
            return 0;
        }
    }
    return walk_into(w, w->N);
}

static int walk_find_id(const WALK *w, const char *id)
{
    int i;

    for (i = 0; i < w->Count; i++) {
        if (tr_eq(w->N[i].Id, id)) {
            return i;
        }
    }
    return -1;
}

static int walk_find_driver(const WALK *w, const char *key)
{
    int i;

    if (key[0] == '\0') {
        return -1;
    }
    {
        /* NT before 5.0: the one node with the key among the host's forms
         * of it, none where two have it (design record 0065, section 4). */
        DWORD own = 0;
        int m = tr_wcm_driver_owner(key, &own);
        if (m >= 0) {
            for (i = 0; m > 0 && i < w->Count; i++) {
                if (w->N[i].Dn == own) {
                    return i;
                }
            }
            return -1;
        }
    }
    for (i = 0; i < w->Count; i++) {
        if (tr_eq(w->N[i].Driver, key)) {
            return i;
        }
    }
    return -1;
}

/* ======================================================================== */
/* xhcicm.sys's query and the registry record (record 25 section 4)          */
/* ======================================================================== */

static HANDLE open_device(const char *name)
{
    char path[TR_NAME_LEN + 8];
    HANDLE h;
    DWORD access = 0;

    if (name[0] == '\\') {
        tr_copy(path, name, sizeof(path));
    } else {
        tr_sprintf(path, sizeof(path), "\\\\.\\%s", name);
    }
    /* Windows 95: the link, then WINWDM.386's gateway (design record
     * 0065, section 3). Asked again with an access mask where the system
     * wants one (tr_door_next); the IOCTLs stay FILE_ANY_ACCESS and
     * nothing is written. */
    do {
        h = tr_door_open(path, access, FILE_SHARE_READ | FILE_SHARE_WRITE);
        if (h != INVALID_HANDLE_VALUE) {
            return h;
        }
        access = tr_door_next(envNt, envMajor, access, GetLastError());
    } while (access != 0);
    return INVALID_HANDLE_VALUE;
}

/* The query of one NHI into *buf (allocated, the caller frees), parsed
 * into q, and only when the answer names the NHI the caller expects.
 * 1 when it did. */
static int query_read(const char *qname, const char *expectId,
                      unsigned char **buf, TR_QUERY *q, int nameUnique,
                      int *byName)
{
    HANDLE h;
    DWORD size = CM_Q_ASK_BYTES;
    DWORD got = 0;
    int tries;
    int r = 0;

    *buf = NULL;
    if (qname[0] == '\0') {
        return 0;
    }
    h = open_device(qname);
    if (h == INVALID_HANDLE_VALUE) {
        return 0;
    }
    for (tries = 0; tries < 3; tries++) {
        unsigned char *b = (unsigned char *)realloc(*buf, size);
        if (b == NULL) {
            break;
        }
        *buf = b;
        got = 0;
        if (!DeviceIoControl(h, CM_Q_IOCTL, NULL, 0, b, size, &got, NULL) ||
            got > size) {
            break;
        }
        r = tr_query_parse(b, got, q);
        if (r == -1 && q->Bytes > size && q->Bytes <= CM_Q_MAX_BYTES) {
            size = q->Bytes;
            r = 0;
            continue;
        }
        break;
    }
    CloseHandle(h);
    if (r == 1 && (expectId == NULL ||
                   !tr_query_matches(q, expectId, nameUnique, byName))) {
        r = 0;
    }
    if (r != 1) {
        free(*buf);
        *buf = NULL;
        memset(q, 0, sizeof(*q));
        return 0;
    }
    return 1;
}

static void nhi_hw_key(const char *id, char *path, size_t cap)
{
    char base[INST_ID_CHARS + 64];

    if (envNt) {
        join(base, sizeof(base), "SYSTEM\\CurrentControlSet\\Enum", id);
        join(path, cap, base, "Device Parameters");
    } else {
        join(path, cap, "Enum", id);
    }
}

static void nhi_free(void)
{
    int k;

    for (k = 0; k < nhiCount; k++) {
        free(nhi[k].QBuf);
        nhi[k].QBuf = NULL;
        free(nhi[k].M);
        nhi[k].M = NULL;
        free(nhi[k].NBuf);
        nhi[k].NBuf = NULL;
    }
    nhiCount = 0;
}

/* The marks answer of query device qname (cm_query.h CM_QM_*; record 21
 * section 7.4, revision 3): 1 read into m, 0 not served (a driver from
 * before 42-A.5 answers STATUS_INVALID_DEVICE_REQUEST), -1 failed. */
static int marks_read(const char *qname, MK_MARKS *m)
{
    static unsigned char b[CM_QM_MAX_BYTES];
    HANDLE h;
    DWORD got = 0;
    INST_U32 need = 0;
    int r;

    memset(m, 0, sizeof(*m));
    if (qname[0] == '\0') {
        return -1;
    }
    h = open_device(qname);
    if (h == INVALID_HANDLE_VALUE) {
        return -1;
    }
    if (!DeviceIoControl(h, CM_QM_IOCTL, NULL, 0, b, sizeof(b), &got, NULL)) {
        DWORD e = GetLastError();
        CloseHandle(h);
        return e == ERROR_INVALID_FUNCTION ? 0 : -1;
    }
    CloseHandle(h);
    if (got > sizeof(b)) {
        return -1;
    }
    r = mk_marks_parse(b, got, m, &need);
    return r == 1 ? 1 : -1;
}

typedef SC_HANDLE (WINAPI *PFN_OPENSCM)(LPCSTR, LPCSTR, DWORD);
typedef SC_HANDLE (WINAPI *PFN_OPENSVC)(SC_HANDLE, LPCSTR, DWORD);
typedef BOOL (WINAPI *PFN_QSVC)(SC_HANDLE, LPSERVICE_STATUS);
typedef BOOL (WINAPI *PFN_CLOSESVC)(SC_HANDLE);

/* The mark service's state (TR_SV_*), NT only; the service routines looked
 * up at run time, as 98 SE's ADVAPI32 is not to be relied on for them. */
static int mksvc_state(void)
{
    HMODULE adv = GetModuleHandleA("advapi32.dll");
    PFN_OPENSCM openScm = (PFN_OPENSCM)proc(adv, "OpenSCManagerA");
    PFN_OPENSVC openSvc = (PFN_OPENSVC)proc(adv, "OpenServiceA");
    PFN_QSVC query = (PFN_QSVC)proc(adv, "QueryServiceStatus");
    PFN_CLOSESVC closeSvc = (PFN_CLOSESVC)proc(adv, "CloseServiceHandle");
    SC_HANDLE scm;
    SC_HANDLE svc;
    SERVICE_STATUS st;
    int r = TR_SV_UNREAD;

    if (!envNt || openScm == NULL || openSvc == NULL || query == NULL ||
        closeSvc == NULL) {
        return TR_SV_UNREAD;
    }
    scm = openScm(NULL, NULL, SC_MANAGER_CONNECT);
    if (scm == NULL) {
        return TR_SV_UNREAD;
    }
    svc = openSvc(scm, "rdcumark", SERVICE_QUERY_STATUS);
    if (svc == NULL) {
        r = GetLastError() == ERROR_SERVICE_DOES_NOT_EXIST ? TR_SV_ABSENT
                                                           : TR_SV_UNREAD;
    } else {
        memset(&st, 0, sizeof(st));
        if (query(svc, &st)) {
            r = st.dwCurrentState == SERVICE_RUNNING ? TR_SV_RUNNING
              : st.dwCurrentState == SERVICE_STOPPED ? TR_SV_STOPPED
                                                     : TR_SV_OTHER;
        }
        closeSvc(svc);
    }
    closeSvc(scm);
    return r;
}

/* The NHI's networking answer (record 35 section 17), asked of the query
 * device that answered for it, kept only for the same start. */
static void net_read_nhi(NHI *h)
{
    unsigned long err;

    h->NAnswered = tr_net_read(h->QName, envNt, &h->NBuf, &h->N, &err);
    if (h->NAnswered == 1 &&
        (h->N.EpochLo != h->Q.EpochLo || h->N.EpochHi != h->Q.EpochHi)) {
        free(h->NBuf);
        h->NBuf = NULL;
        h->NAnswered = -1;
    }
}

/* Each NHI's state: its query when the mapping holds, else the registry
 * record, shown only (record 25 section 4.2). */
static void nhi_read(NHI *h)
{
    char path[INST_ID_CHARS + 96];
    HKEY k;
    DWORD type;
    DWORD n = sizeof(h->Rec);

    free(h->QBuf);
    h->QBuf = NULL;
    free(h->NBuf);
    h->NBuf = NULL;
    h->NAnswered = -1;
    h->HaveQ = 0;
    h->HaveRec = 0;
    h->R = NULL;
    h->Why[0] = '\0';
    nhi_hw_key(h->Id, path, sizeof(path));
    if (reg_text(HKEY_LOCAL_MACHINE, path, CM_Q_NAME_VALUE, h->QName,
                 sizeof(h->QName)) <= 0) {
        h->QName[0] = '\0';
    }
    if (h->QName[0] != '\0' &&
        query_read(h->QName, h->Id, &h->QBuf, &h->Q, h->NameUnique, &h->ByName)) {
        h->HaveQ = 1;
        h->R = h->Q.Rec;
        /* The marks answer, on NT, where the mark is (42-A.5). */
        if (envNt) {
            free(h->M);
            h->M = (MK_MARKS *)calloc(1, sizeof(MK_MARKS));
            h->MAnswered = h->M != NULL ? marks_read(h->QName, h->M) : -1;
            if (h->MAnswered == 1 &&
                (h->M->EpochLo != h->Q.EpochLo || h->M->EpochHi != h->Q.EpochHi)) {
                /* Another start between the two answers: not this one's. */
                h->MAnswered = -1;
            }
        }
        net_read_nhi(h);
        return;
    }
    tr_copy(h->Why, h->QName[0] ? "its query device did not answer for it"
                                : "the driver has no query device for it",
            sizeof(h->Why));
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &k) ==
        ERROR_SUCCESS) {
        if (RegQueryValueExA(k, "RdcUsbCmStatus", NULL, &type, h->Rec, &n) ==
                ERROR_SUCCESS &&
            type == REG_BINARY && inst_st_check(h->Rec, n)) {
            h->HaveRec = 1;
            h->R = h->Rec;
        }
        RegCloseKey(k);
    }
}

/* 1 when no NHI devnode of the reading but nhiId carries the query-device
 * name qname: the condition for matching an answer without an instance ID
 * (tr_query_matches). */
static int name_unique(const WALK *w, const char *nhiId, const char *qname)
{
    int i;

    if (qname[0] == '\0') {
        return 0;
    }
    for (i = 0; i < w->Count; i++) {
        char path[INST_ID_CHARS + 96];
        char other[24];
        if (!tr_eq(w->N[i].Service, "rdcucm") || !inst_starts(w->N[i].Id, "PCI\\") ||
            tr_eq(w->N[i].Id, nhiId)) {
            continue;
        }
        nhi_hw_key(w->N[i].Id, path, sizeof(path));
        if (reg_text(HKEY_LOCAL_MACHINE, path, CM_Q_NAME_VALUE, other,
                     sizeof(other)) > 0 &&
            tr_eq(other, qname)) {
            return 0;
        }
    }
    return 1;
}

static void nhi_find(const WALK *w)
{
    int i;

    nhi_free();
    for (i = 0; i < w->Count && nhiCount < TR_SNAP_NHI; i++) {
        if (tr_eq(w->N[i].Service, "rdcucm") && inst_starts(w->N[i].Id, "PCI\\")) {
            NHI *h = &nhi[nhiCount++];
            char path[INST_ID_CHARS + 96];
            memset(h, 0, sizeof(*h));
            h->Node = i;
            tr_copy(h->Id, w->N[i].Id, sizeof(h->Id));
            nhi_hw_key(h->Id, path, sizeof(path));
            if (reg_text(HKEY_LOCAL_MACHINE, path, CM_Q_NAME_VALUE, h->QName,
                         sizeof(h->QName)) <= 0) {
                h->QName[0] = '\0';
            }
            h->NameUnique = name_unique(w, h->Id, h->QName);
            nhi_read(h);
        }
    }
}

/* The tunnel ports by location, the protection and the units (record 24
 * section 4; xhciinst.c's tb_derive). Only an NHI whose query answered
 * verifies a port; the registry record places the devices for display. */
static int derive(WALK *w, NHI *list, int count)
{
    int *buf;
    int *parent;
    int *isNhi;
    int *isHc;
    int *verified;
    int *prot;
    int *units;
    int i;
    int k;
    TR_U32 j;

    for (i = 0; i < w->Count; i++) {
        w->N[i].PortNhi = -1;
        w->N[i].Verified = 0;
    }
    for (k = 0; k < count; k++) {
        const unsigned char *rec = list[k].R;
        TR_U32 ports;
        TR_U32 active;
        if (rec == NULL) {
            continue;
        }
        ports = inst_get32(rec, CM_ST_O_PORT_COUNT);
        active = inst_get32(rec, CM_ST_O_PORT_ACTIVE);
        for (j = 0; j < ports && j < CM_ST_MAX_PORTS; j++) {
            TR_U32 bdf = inst_get32(rec, CM_ST_O_PORTS + 4 * j);
            const unsigned char *path = rec + CM_ST_O_PATHS + CM_ST_PATH_BYTES * j;
            for (i = 0; i < w->Count; i++) {
                int match;
                if (!inst_starts(w->N[i].Id, "PCI\\")) {
                    continue;
                }
                if (envNt) {
                    match = w->N[i].HasLoc &&
                            w->N[i].Bus == CM_ST_BDF_BUS(bdf) &&
                            w->N[i].Addr == ((CM_ST_BDF_DEV(bdf) << 16) |
                                             CM_ST_BDF_FN(bdf));
                } else {
                    match = inst_tb_loc_match(w->N[i].Id, bdf, path + 1,
                                              (int)path[0]);
                }
                if (match) {
                    w->N[i].PortNhi = k;
                    w->N[i].PortIdx = (int)j;
                    /* Display units come from any record; only a query
                     * makes them ejectable (record 25 section 7.1). */
                    w->N[i].Verified = (active & (1UL << j)) != 0;
                }
            }
        }
    }
    buf = (int *)calloc((size_t)(w->Count + 1) * 6, sizeof(int));
    if (buf == NULL) {
        return 0;
    }
    parent = buf;
    isNhi = parent + w->Count + 1;
    isHc = isNhi + w->Count + 1;
    verified = isHc + w->Count + 1;
    prot = verified + w->Count + 1;
    units = prot + w->Count + 1;
    for (i = 0; i < w->Count; i++) {
        parent[i] = w->N[i].Parent;
        isNhi[i] = w->N[i].IsNhi;
        isHc[i] = w->N[i].IsUsbHc;
        verified[i] = w->N[i].Verified;
    }
    inst_tb_protect(parent, isNhi, isHc, w->Count, prot);
    inst_tb_units(parent, verified, w->Count, units);
    for (i = 0; i < w->Count; i++) {
        w->N[i].Prot = prot[i];
        w->N[i].UnitOf = units[i];
        w->N[i].Ejectable = units[i] == i &&
                            !inst_tb_unit_blocked(units, prot, w->Count, i) &&
                            w->N[i].Parent >= 0 &&
                            w->N[w->N[i].Parent].PortNhi >= 0 &&
                            list[w->N[w->N[i].Parent].PortNhi].HaveQ;
    }
    free(buf);
    return 1;
}

/* The NHI a port node belongs to, and the record word of its bus,
 * device and function. */
static TR_U32 port_bdf(const WALK *w, const NHI *list, int port)
{
    const DNODE *p = &w->N[port];

    if (p->PortNhi < 0 || list[p->PortNhi].R == NULL) {
        return CM_ST_UNKNOWN;
    }
    return inst_get32(list[p->PortNhi].R, CM_ST_O_PORTS + 4 * p->PortIdx);
}

/* ======================================================================== */
/* What a unit is called: its disks and their letters (owner)                */
/* ======================================================================== */

typedef struct _TR_DEVNUM {
    DWORD DeviceType;
    DWORD DeviceNumber;
    DWORD PartitionNumber;
} TR_DEVNUM;

static int dev_number(const char *path, TR_DEVNUM *n)
{
    HANDLE h = open_device(path);
    DWORD got = 0;
    int ok;

    if (h == INVALID_HANDLE_VALUE) {
        return 0;
    }
    memset(n, 0, sizeof(*n));
    ok = DeviceIoControl(h, TR_IOCTL_STORAGE_GET_DEVICE_NUMBER, NULL, 0, n,
                         sizeof(*n), &got, NULL) && got >= 8;
    CloseHandle(h);
    return ok;
}

/* 1 when devnode i of w lies below devnode top. */
static int walk_below(const WALK *w, int i, int top)
{
    int p;
    int guard = 0;

    for (p = w->N[i].Parent; p >= 0 && guard < 64; p = w->N[p].Parent) {
        if (p == top) {
            return 1;
        }
        guard++;
    }
    return 0;
}

/* 1 when disk_letters_nt reads devnode i's letters: a disk inside a unit
 * or a USB device's set, or, where top is a devnode, any disk below it
 * (the restart's fresh walk, task 50.32). */
static int disk_letters_want(const WALK *w, int i, int top)
{
    if (!w->N[i].IsDisk) {
        return 0;
    }
    if (top >= 0) {
        return walk_below(w, i, top);
    }
    return w->N[i].UnitOf >= 0 || w->N[i].UsbOf >= 0;
}

/* NT: each disk inside a unit gets the letters of the volumes on it, by
 * the storage device number of the disk's interface and of each \\.\X:.
 * Read only, every device opened with no access rights; whatever cannot be
 * read just leaves a letter out. top -1: the model's units; else the
 * disks below devnode top. */
static void disk_letters_nt(WALK *w, int top)
{
    TR_DEVNUM vol[26];
    int have[26];
    DWORD drives;
    int i;
    int any = 0;

    for (i = 0; i < w->Count; i++) {
        if (disk_letters_want(w, i, top)) {
            any = 1;
        }
    }
    if (!any || api.GetClassDevs == NULL || api.EnumIface == NULL ||
        api.IfaceDetail == NULL || api.Destroy == NULL) {
        return;
    }
    drives = GetLogicalDrives();
    for (i = 2; i < 26; i++) {      /* never the floppy letters */
        char root[4];
        char dev[8];
        UINT type;
        have[i] = 0;
        if (!(drives & (1UL << i))) {
            continue;
        }
        tr_sprintf(root, sizeof(root), "%c:\\", 'A' + i);
        type = GetDriveTypeA(root);
        if (type != DRIVE_FIXED && type != DRIVE_REMOVABLE) {
            continue;
        }
        tr_sprintf(dev, sizeof(dev), "%c:", 'A' + i);
        have[i] = dev_number(dev, &vol[i]);
    }
    have[0] = have[1] = 0;
    for (i = 0; i < w->Count; i++) {
        HDEVINFO set;
        SP_DEVICE_INTERFACE_DATA ifd;
        union {
            SP_DEVICE_INTERFACE_DETAIL_DATA_A d;
            char raw[TR_NAME_LEN + 16];
        } det;
        DWORD need = 0;
        TR_DEVNUM dn;
        int l;
        if (!disk_letters_want(w, i, top)) {
            continue;
        }
        set = api.GetClassDevs(&trGuidDisk, w->N[i].Id, NULL,
                               DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
        if (set == INVALID_HANDLE_VALUE) {
            continue;
        }
        memset(&ifd, 0, sizeof(ifd));
        ifd.cbSize = sizeof(ifd);
        memset(&det, 0, sizeof(det));
        det.d.cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_A);
        if (api.EnumIface(set, NULL, &trGuidDisk, 0, &ifd) &&
            api.IfaceDetail(set, &ifd, &det.d, sizeof(det), &need, NULL) &&
            dev_number(det.d.DevicePath, &dn)) {
            char add[2];
            for (l = 2; l < 26; l++) {
                if (have[l] && vol[l].DeviceType == dn.DeviceType &&
                    vol[l].DeviceNumber == dn.DeviceNumber) {
                    add[0] = (char)('A' + l);
                    add[1] = '\0';
                    tr_letters_add(w->N[i].Letters, add);
                }
            }
        }
        api.Destroy(set);
    }
}

/* A label's cut never splits a character of a double-byte code page
 * (record 25 section 28 items 5 and 9). */
static int label_lead(unsigned char c)
{
    return IsDBCSLeadByte((BYTE)c) != 0;
}

/* What the user sees for unit u: its disks and their letters, else its
 * own name (tr_unit_label); with tray above 0, the tray menu's cut to that
 * many characters (tr_tray_label, task 50.39). */
static void unit_label_n(int u, int tray, char *out, size_t cap)
{
    char names[512];
    char letters[TR_LETTERS_BYTES];
    TR_TEXT t;
    int i;

    tr_text_init(&t, names, sizeof(names));
    letters[0] = '\0';
    for (i = u; i < gw.Count; i++) {
        if (gw.N[i].UnitOf == u && gw.N[i].IsDisk) {
            tr_printf(&t, "%s%s", t.Len ? ", " : "",
                      gw.N[i].Friendly[0] ? gw.N[i].Friendly : dn_name(&gw.N[i]));
            tr_letters_add(letters, gw.N[i].Letters);
        }
    }
    if (tray > 0) {
        tr_tray_label(dn_name(&gw.N[u]), names, letters, tray, label_lead,
                      out, cap);
    } else {
        tr_unit_label(dn_name(&gw.N[u]), names, letters, label_lead, out,
                      cap);
    }
}

static void unit_label(int u, char *out, size_t cap)
{
    unit_label_n(u, 0, out, cap);
}

/* ======================================================================== */
/* The USB branch (record 25 section 5)                                      */
/* ======================================================================== */

static int usb_ioctl(HANDLE h, DWORD code, void *in, DWORD inN, void *out,
                     DWORD outN, DWORD *got)
{
    DWORD n = 0;
    BOOL ok = DeviceIoControl(h, code, in, inN, out, outN, &n, NULL);

    if (got != NULL) {
        *got = n;
    }
    return ok && n <= outN;
}

/* A name answer (driver key, root hub, connection name). */
static int usb_name(HANDLE h, DWORD code, TR_U32 port, char *out, size_t cap)
{
    unsigned char buf[1024];
    DWORD got;
    size_t off = port != 0 ? 8 : 4;

    memset(buf, 0, sizeof(buf));
    buf[0] = (unsigned char)(port & 0xFF);
    buf[1] = (unsigned char)((port >> 8) & 0xFF);
    out[0] = '\0';
    if (!usb_ioctl(h, code, buf, port != 0 ? (DWORD)sizeof(buf) : 0, buf,
                   sizeof(buf), &got)) {
        return 0;
    }
    return tr_wide_name(buf, got, off, out, cap);
}

/* A descriptor through the hub; returns the bytes read (0 none) into a
 * new buffer. */
static DWORD usb_desc(const char *hub, TR_U32 port, unsigned int type,
                      unsigned int index, unsigned int lang, unsigned int len,
                      unsigned char **outBuf, int *busy)
{
    HANDLE h;
    unsigned char *b;
    TR_USB_DESC_REQ rq;
    DWORD got = 0;
    DWORD n = 0;

    *outBuf = NULL;
    if (busy != NULL && *busy) {
        return 0;
    }
    h = open_device(hub);
    if (h == INVALID_HANDLE_VALUE) {
        return 0;
    }
    b = (unsigned char *)calloc(1, TR_DR_BYTES + len);
    if (b != NULL) {
        BOOL ok;
        DWORD start;
        DWORD error;

        memset(&rq, 0, sizeof(rq));
        rq.ConnectionIndex = port;
        rq.bmRequest = 0x80;
        rq.bRequest = 6;
        rq.wValue = (unsigned short)((type << 8) | index);
        rq.wIndex = (unsigned short)lang;
        rq.wLength = (unsigned short)len;
        memcpy(b, &rq, sizeof(rq));
        start = GetTickCount();
        ok = DeviceIoControl(h, TR_IOCTL_USB_GET_DESCRIPTOR_FROM_NODE_CONNECTION,
                                  b, TR_DR_BYTES + len, b, TR_DR_BYTES + len,
                                  &got, NULL);
        error = ok ? ERROR_SUCCESS : GetLastError();
        if (ok && got > TR_DR_BYTES && got <= TR_DR_BYTES + len) {
            n = got - TR_DR_BYTES;
            memmove(b, b + TR_DR_BYTES, n);
            *outBuf = b;
        } else {
            /* NTKERN may surface STATUS_DEVICE_BUSY as an empty success. */
            if (busy != NULL &&
                (error == ERROR_BUSY ||
                 ((!ok || got <= TR_DR_BYTES) && GetTickCount() - start >= 400UL))) {
                *busy = 1;
            }
            free(b);
        }
    }
    CloseHandle(h);
    return n;
}

/* The configuration descriptor, whole. */
static void usb_config(UPORT *p)
{
    unsigned char *b;
    DWORD n;
    unsigned int total;

    p->CfgTried = 1;
    n = usb_desc(p->Hub, p->Conn.Port, 2, 0, 0, 9, &b, &p->DescBusy);
    if (n < 9) {
        free(b);
        return;
    }
    total = (unsigned int)b[2] | ((unsigned int)b[3] << 8);
    free(b);
    if (total < 9 || total > 4096) {
        return;
    }
    p->CfgN = usb_desc(p->Hub, p->Conn.Port, 2, 0, 0, total, &p->Cfg, &p->DescBusy);
}

/* The configuration, string and BOS descriptors: only for the selected
 * node with Descriptors on, and for a report (record 25 section 3.4): a
 * refresh reads the connection information alone, since Windows' own
 * stacks may ask the device for them. */
static void usb_fetch(UPORT *p)
{
    unsigned char *b;
    DWORD n;
    unsigned int lang = 0x0409;
    int i;

    if (p->Fetched || !p->HaveConn || p->Conn.Status != TR_CS_CONNECTED) {
        return;
    }
    p->Fetched = 1;
    if (!p->CfgTried) {
        usb_config(p);
    }
    n = usb_desc(p->Hub, p->Conn.Port, 3, 0, 0, 255, &b, &p->DescBusy);
    if (n >= 4) {
        lang = (unsigned int)b[2] | ((unsigned int)b[3] << 8);
    }
    free(b);
    for (i = 0; i < 3; i++) {
        unsigned int idx = p->Conn.Dev[14 + i];
        if (idx == 0) {
            continue;
        }
        n = usb_desc(p->Hub, p->Conn.Port, 3, idx, lang, 255, &b, &p->DescBusy);
        p->HaveStr[i] = tr_dec_string(b, n, p->Str[i], sizeof(p->Str[i]));
        if (b != NULL && n <= sizeof(p->StrRaw[i])) {
            memcpy(p->StrRaw[i], b, n);
            p->StrN[i] = n;
        }
        free(b);
    }
    if (((unsigned int)p->Conn.Dev[2] | ((unsigned int)p->Conn.Dev[3] << 8)) >=
        0x0201) {
        n = usb_desc(p->Hub, p->Conn.Port, 0x0F, 0, 0, 5, &b, &p->DescBusy);
        if (n >= 5) {
            unsigned int total = (unsigned int)b[2] | ((unsigned int)b[3] << 8);
            free(b);
            if (total >= 5 && total <= 4096) {
                p->BosN = usb_desc(p->Hub, p->Conn.Port, 0x0F, 0, 0, total,
                                   &p->Bos, &p->DescBusy);
            }
        } else {
            free(b);
        }
    }
}

static int add_tnode(int parent, int kind, int a, int b, int c, int dn,
                     const char *label, const char *key)
{
    TNODE *t;

    if (tnCount >= TR_MAX_TNODES) {
        return -1;
    }
    t = &tn[tnCount];
    memset(t, 0, sizeof(*t));
    t->Parent = parent;
    t->Kind = kind;
    t->A = a;
    t->B = b;
    t->C = c;
    t->Dn = dn;
    tr_copy(t->Label, label, sizeof(t->Label));
    tr_copy(t->Key, key, sizeof(t->Key));
    return tnCount++;
}

static const char *speed_short(int speed)
{
    switch (speed) {
    case TR_SPEED_LOW:
        return "Low Speed";
    case TR_SPEED_FULL:
        return "Full Speed";
    case TR_SPEED_HIGH:
        return "High Speed";
    case TR_SPEED_SUPER:
        return "SuperSpeed";
    case TR_SPEED_SUPERPLUS:
        return "SuperSpeedPlus";
    default:
        return "speed unknown";
    }
}

static int uport_speed(const UPORT *p)
{
    return tr_speed(p->Conn.Speed, p->HaveV2, p->V2Flags);
}

/* Every port of one hub into up[] (record 25 section 5): the scan runs on
 * every refresh, the tray's too, whatever the View check boxes show, so
 * that the USB devices of section 6.5 are the same in the window, the tray
 * and /eject. The tree is built from up[] afterwards (usb_add_ports). */
static void usb_scan_hub(int ctrl, const char *hubName, const char *path,
                         int depth, int parentUp)
{
    HANDLE h;
    unsigned char ni[TR_NI_BYTES];
    DWORD got = 0;
    unsigned int ports = 0;
    int bus;
    unsigned int i;

    h = open_device(hubName);
    if (h == INVALID_HANDLE_VALUE) {
        if (parentUp < 0) {
            uc[ctrl].RootErr = 1;
        } else {
            up[parentUp].HubErr = 1;
        }
        return;
    }
    memset(ni, 0, sizeof(ni));
    if (!usb_ioctl(h, TR_IOCTL_USB_GET_NODE_INFORMATION, ni, sizeof(ni), ni,
                   sizeof(ni), &got) ||
        !tr_node_parse(ni, got, &ports, &bus)) {
        CloseHandle(h);
        if (parentUp < 0) {
            uc[ctrl].RootErr = 2;
        } else {
            up[parentUp].HubErr = 2;
        }
        return;
    }
    if (depth == 0) {
        memcpy(uc[ctrl].Node, ni, sizeof(ni));
        uc[ctrl].HaveNode = 1;
    }
    for (i = 1; i <= ports && i <= 255; i++) {
        unsigned char buf[TR_CI_BYTES + TR_MAX_PIPES * TR_CI_PIPE_BYTES];
        TR_USB_CONN_V2 v2;
        UPORT *p;
        int me;

        if (upCount >= TR_MAX_UPORTS) {
            break;
        }
        me = upCount++;
        p = &up[me];
        memset(p, 0, sizeof(*p));
        p->Ctrl = ctrl;
        p->Dn = -1;
        p->ParentUp = parentUp;
        tr_copy(p->Hub, hubName, sizeof(p->Hub));
        tr_port_path(p->Path, sizeof(p->Path), path, i);
        memset(buf, 0, sizeof(buf));
        buf[0] = (unsigned char)i;
        if (usb_ioctl(h, TR_IOCTL_USB_GET_NODE_CONNECTION_INFORMATION_EX, buf,
                      sizeof(buf), buf, sizeof(buf), &got) &&
            tr_conn_parse(buf, got, 1, &p->Conn)) {
            p->Ex = 1;
            p->HaveConn = 1;
        } else {
            /* Refused, or a short answer: the original request. */
            memset(buf, 0, sizeof(buf));
            buf[0] = (unsigned char)i;
            if (usb_ioctl(h, TR_IOCTL_USB_GET_NODE_CONNECTION_INFORMATION, buf,
                          sizeof(buf), buf, sizeof(buf), &got)) {
                p->HaveConn = tr_conn_parse(buf, got, 0, &p->Conn);
            }
        }
        p->Conn.Port = i;
        memset(&v2, 0, sizeof(v2));
        v2.ConnectionIndex = i;
        v2.Length = sizeof(v2);
        v2.SupportedUsbProtocols = 0x07UL;
        if (p->Ex && usb_ioctl(h, TR_IOCTL_USB_GET_NODE_CONNECTION_INFORMATION_EX_V2,
                               &v2, sizeof(v2), &v2, sizeof(v2), &got) &&
            got >= TR_V2_BYTES) {
            p->HaveV2 = 1;
            p->V2Proto = v2.SupportedUsbProtocols;
            p->V2Flags = v2.Flags;
        }
        if (!p->HaveConn || p->Conn.Status == TR_CS_NONE) {
            continue;
        }
        usb_name(h, TR_IOCTL_USB_GET_NODE_CONNECTION_DRIVERKEY_NAME, i,
                 p->DrvKey, sizeof(p->DrvKey));
        p->Dn = walk_find_driver(&gw, p->DrvKey);
        if (p->Conn.Status == TR_CS_CONNECTED) {
            usbDevices++;
        }
        if (p->Conn.IsHub && p->Conn.Status == TR_CS_CONNECTED && depth < 6 &&
            usb_name(h, TR_IOCTL_USB_GET_NODE_CONNECTION_NAME, i, p->HubName,
                     sizeof(p->HubName))) {
            HANDLE hh = open_device(p->HubName);
            if (hh != INVALID_HANDLE_VALUE) {
                memset(p->HubNode, 0, sizeof(p->HubNode));
                p->HaveHubNode = usb_ioctl(hh, TR_IOCTL_USB_GET_NODE_INFORMATION,
                                           p->HubNode, sizeof(p->HubNode),
                                           p->HubNode, sizeof(p->HubNode), &got) &&
                                 got >= TR_NI_BYTES;
                CloseHandle(hh);
            }
            usb_scan_hub(ctrl, p->HubName, p->Path, depth + 1, me);
        }
    }
    CloseHandle(h);
}

/* The tree's nodes for the ports of one hub (parentUp -1: the root hub's). */
static void usb_add_ports(int parentT, int ctrl, int parentUp)
{
    int k;

    for (k = 0; k < upCount; k++) {
        UPORT *p = &up[k];
        char label[200];
        char key[280];
        int dn = p->Dn;
        int t;
        int held;

        if (p->Ctrl != ctrl || p->ParentUp != parentUp) {
            continue;
        }
        tr_key(key, sizeof(key), "U", uc[ctrl].DrvKey, p->Path);
        /* Task 49.43: a held root port is shown even when empty. */
        held = (parentUp < 0 && p->HaveConn)
                   ? hold_root(ctrl, p->Conn.Port) > 0 : 0;
        if (!p->HaveConn || p->Conn.Status == TR_CS_NONE) {
            if ((viewFlags & TR_V_EMPTY) || held) {
                tr_sprintf(label, sizeof(label), "[Port %lu%s] (empty)%s",
                           (unsigned long)p->Conn.Port,
                           tr_port_tag(p->HaveV2, p->V2Proto),
                           held ? tr_hold_tag : "");
                add_tnode(parentT, K_UPORT, k, 0, 0, -1, label, key);
            }
            continue;
        }
        if (p->Conn.Status != TR_CS_CONNECTED) {
            tr_sprintf(label, sizeof(label), "[Port %lu%s] %s%s",
                       (unsigned long)p->Conn.Port,
                       tr_port_tag(p->HaveV2, p->V2Proto),
                       tr_conn_status_text(p->Conn.Status),
                       held ? tr_hold_tag : "");
        } else {
            char name[160];
            fast_name(k, name, sizeof(name));
            tr_sprintf(label, sizeof(label), "[Port %lu%s] %s  %s%s",
                       (unsigned long)p->Conn.Port,
                       tr_port_tag(p->HaveV2, p->V2Proto), name,
                       speed_short(uport_speed(p)), usb_suffix(dn));
        }
        t = add_tnode(parentT, K_UPORT, k, 0, 0, dn, label, key);
        if (t >= 0 && p->Conn.IsHub && p->Conn.Status == TR_CS_CONNECTED) {
            if (p->HubErr == 1) {
                add_tnode(t, K_NOTE, 0, 0, 0, -1, "(the hub could not be opened)",
                          "N:hub");
            } else if (p->HubErr == 2) {
                add_tnode(t, K_NOTE, 0, 0, 0, -1,
                          "(the hub did not report its ports)", "N:hub");
            } else {
                usb_add_ports(t, ctrl, k);
            }
        }
    }
}

static int ctrl_add(const char *path, const char *hcd)
{
    HANDLE h;
    char key[128];
    int i;
    UCTRL *c;

    if (ucCount >= TR_MAX_CTRL) {
        return -1;
    }
    h = open_device(path);
    if (h == INVALID_HANDLE_VALUE) {
        if (hcd != NULL && strncmp(hcd, tr_door_stem(), strlen(tr_door_stem()))
                               == 0 &&
            strcmp(hcd + strlen(tr_door_stem()), "0") == 0) {
            hcdOpenError = GetLastError();
        }
        return -1;
    }
    if (!usb_name(h, TR_IOCTL_GET_HCD_DRIVERKEY_NAME, 0, key, sizeof(key))) {
        key[0] = '\0';
        hcdNameRefused++;
    }
    for (i = 0; i < ucCount; i++) {
        if (key[0] != '\0' && tr_eq(uc[i].DrvKey, key)) {
            if (hcd != NULL && uc[i].Hcd[0] == '\0') {
                tr_copy(uc[i].Hcd, hcd, sizeof(uc[i].Hcd));
            }
            CloseHandle(h);
            return -1;
        }
    }
    c = &uc[ucCount];
    memset(c, 0, sizeof(*c));
    tr_copy(c->Path, path, sizeof(c->Path));
    if (hcd != NULL) {
        tr_copy(c->Hcd, hcd, sizeof(c->Hcd));
    }
    tr_copy(c->DrvKey, key, sizeof(c->DrvKey));
    c->Dn = walk_find_driver(&gw, key);
    c->Ours = c->Dn >= 0 && tr_eq(gw.N[c->Dn].Service, "rdcuxhci");
    c->Drv = c->Ours ? TR_DRV_XHCI
             : c->Dn >= 0 && tr_eq(gw.N[c->Dn].Service, "rdcuehci") ? TR_DRV_EHCI
             : TR_DRV_OTHER;
    /* A controller not started has no root hub to name (design record
     * 0261; rdcuxhci refuses the request after a failed start). */
    if (!(c->Dn >= 0 && gw.N[c->Dn].HasStatus && !dn_started(&gw.N[c->Dn]))) {
        usb_name(h, TR_IOCTL_USB_GET_ROOT_HUB_NAME, 0, c->RootHub, sizeof(c->RootHub));
    }
    CloseHandle(h);
    return ucCount++;
}

/* xhci98.sys's door name: XHCI98HC<k> on NT, HCD<n> on 98 SE and ME, where
 * Windows' own USB stack names its controllers HCD<n> too (roadmap-usb4
 * 44.81; design record 13 section 8.8). On 2000, XP and XP x64 the driver
 * also makes an HCD<m> alias of its door, which the HCD scan finds and
 * ctrl_add folds into the same controller by its driver key. */
static const char *tr_door_stem(void)
{
    return envNt ? "RDCUXHC" : "HCD";
}

/* 1 when controller 0's door failing is worth saying: the device tree
 * holds a PCI function on xhci98 and no door of one opened. On a machine
 * with no such controller the name is simply absent, which is no
 * failure. */
static int usb_door_missed(void)
{
    int i;

    for (i = 0; i < ucCount; i++) {
        if (uc[i].Ours) {
            return 0;
        }
    }
    for (i = 0; i < gw.Count; i++) {
        /* A controller not started has no door (design record 0261). */
        if (tr_eq(gw.N[i].Service, "rdcuxhci") && !dn_known_down(&gw.N[i]) &&
            strncmp(gw.N[i].Id, "PCI\\", 4) == 0) {
            return 1;
        }
    }
    return 0;
}

/* Design record 0261: the controllers of this project's two drivers that
 * are not started. A door that opened for a controller whose devnode is
 * not started (Code 10 after a failed start, or Code 22 disabled: 98 SE
 * and ME keep the device and its door) is marked down; and a devnode on
 * either driver, not
 * started, whose door did not open (NT removes the driver's device after
 * a failed start, and a disabled controller has none) is added with no
 * door, so that the tree lists it and its record can be read. */
static void usb_down_controllers(void)
{
    UCTRL *c;
    int i;
    int k;

    for (i = 0; i < ucCount; i++) {
        c = &uc[i];
        if (c->Drv != TR_DRV_OTHER && c->Dn >= 0 && dn_known_down(&gw.N[c->Dn])) {
            c->Down = 1;
            c->DownDrv = c->Drv;
            c->Ours = 0;
            c->Drv = TR_DRV_OTHER;
        }
    }
    for (i = 0; i < gw.Count && ucCount < TR_MAX_CTRL; i++) {
        const DNODE *d = &gw.N[i];
        int drv = tr_eq(d->Service, "rdcuxhci")   ? TR_DRV_XHCI
                  : tr_eq(d->Service, "rdcuehci") ? TR_DRV_EHCI
                                                  : TR_DRV_OTHER;
        if (drv == TR_DRV_OTHER || !dn_known_down(d) || d->Driver[0] == '\0' ||
            strncmp(d->Id, "PCI\\", 4) != 0) {
            continue;
        }
        for (k = 0; k < ucCount; k++) {
            if (tr_down_controller_match(uc[k].Dn, uc[k].DrvKey, i, d->Driver)) {
                break;
            }
        }
        if (k < ucCount) {
            continue;
        }
        c = &uc[ucCount];
        memset(c, 0, sizeof(*c));
        tr_copy(c->DrvKey, d->Driver, sizeof(c->DrvKey));
        c->Dn = i;
        c->Down = 1;
        c->DownDrv = drv;
        c->Drv = TR_DRV_OTHER;
        ucCount++;
    }
}

static void usb_controllers(void)
{
    int n;
    char name[16];

    hcdOpenError = 0;
    hcdNameRefused = 0;
    if (envNt) {
        for (n = 0; n < 64; n++) {
            tr_sprintf(name, sizeof(name), "RDCUXHC%d", n);
            ctrl_add(name, name);
        }
    }
    if (envNt && envMajor < 5) {
        /* rdcuehci.sys under rdc-winwdm: its own name, past the ten HCD
         * aliases it makes (design record 0065, section 3). */
        for (n = 0; n < 64; n++) {
            tr_sprintf(name, sizeof(name), "RDCUEHC%d", n);
            ctrl_add(name, name);
        }
    }
    for (n = 0; n < 64; n++) {
        tr_sprintf(name, sizeof(name), "HCD%d", n);
        ctrl_add(name, name);
    }
    if (envNt && api.GetClassDevs != NULL && api.EnumIface != NULL &&
        api.IfaceDetail != NULL && api.Destroy != NULL) {
        HDEVINFO set = api.GetClassDevs(&trGuidHc, NULL, NULL,
                                        DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
        if (set != INVALID_HANDLE_VALUE) {
            DWORD i;
            for (i = 0; i < 64; i++) {
                SP_DEVICE_INTERFACE_DATA ifd;
                union {
                    SP_DEVICE_INTERFACE_DETAIL_DATA_A d;
                    char raw[TR_NAME_LEN + 16];
                } det;
                DWORD need = 0;
                memset(&ifd, 0, sizeof(ifd));
                ifd.cbSize = sizeof(ifd);
                if (!api.EnumIface(set, NULL, &trGuidHc, i, &ifd)) {
                    break;
                }
                memset(&det, 0, sizeof(det));
                det.d.cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_A);
                if (api.IfaceDetail(set, &ifd, &det.d, sizeof(det), &need, NULL)) {
                    ctrl_add(det.d.DevicePath, NULL);
                }
            }
            api.Destroy(set);
        }
    }
    usb_down_controllers();
}

/* Every controller's ports, whatever the view shows (section 6.5). */
static void usb_scan_ports(void)
{
    int i;

    for (i = 0; i < ucCount; i++) {
        /* A controller not started has no ports to read (record 0261). */
        if (uc[i].RootHub[0] != '\0' && !uc[i].Down) {
            usb_scan_hub(i, uc[i].RootHub, "", 0, -1);
        }
    }
}

/* 1 when devnode i is a PCI-to-PCI bridge (class 0604). */
static int dn_is_bridge(int i)
{
    return i >= 0 && (inst_msz_has_class(gw.N[i].Hw, gw.N[i].HwBytes, "0604") ||
                      inst_msz_has_class(gw.N[i].Compat, gw.N[i].CompatBytes, "0604"));
}

/* The bus and device of devnode i: CM_DRP_BUSNUMBER and _ADDRESS on NT, the
 * instance id on 98 SE and ME (root-bus functions only). */
static int dn_busdev(int i, unsigned int *bus, unsigned int *dev)
{
    if (envNt) {
        if (!gw.N[i].HasLoc) {
            return 0;
        }
        *bus = (unsigned int)gw.N[i].Bus;
        *dev = (unsigned int)(gw.N[i].Addr >> 16);
        return 1;
    }
    return tr_pci_loc9x(gw.N[i].Id, bus, dev);
}

/* Whether USB controller devnode dn is a Thunderbolt chip's own xHCI: a
 * function on the same bus and device as an NHI (an integrated
 * controller), or a function behind a bridge of the switch an NHI is
 * behind (a discrete one, as Alpine Ridge's xHCI on the downstream port
 * beside the NHI's). Never by a guess: an NHI must be in the walk. The
 * generation is the NHI's published connection manager. */
static int ctrl_tb_kind(int dn)
{
    int i;
    int k;
    unsigned int bus;
    unsigned int dev;
    int haveLoc;

    if (dn < 0) {
        return TR_TB_NOT;
    }
    haveLoc = dn_busdev(dn, &bus, &dev);
    for (i = 0; i < gw.Count; i++) {
        int match = 0;
        unsigned int b2;
        unsigned int d2;
        if (!gw.N[i].IsNhi || i == dn) {
            continue;
        }
        if (haveLoc && dn_busdev(i, &b2, &d2) && b2 == bus && d2 == dev &&
            gw.N[i].Parent == gw.N[dn].Parent) {
            match = 1;
        } else if (gw.N[dn].Parent >= 0 && gw.N[i].Parent >= 0 &&
                   dn_is_bridge(gw.N[dn].Parent) && dn_is_bridge(gw.N[i].Parent) &&
                   gw.N[gw.N[dn].Parent].Parent >= 0 &&
                   gw.N[gw.N[dn].Parent].Parent == gw.N[gw.N[i].Parent].Parent &&
                   dn_is_bridge(gw.N[gw.N[dn].Parent].Parent)) {
            match = 1;
        }
        if (!match) {
            continue;
        }
        for (k = 0; k < nhiCount; k++) {
            if (nhi[k].Node == i && nhi[k].R != NULL) {
                TR_U32 cm = inst_get32(nhi[k].R, CM_ST_O_CM);
                return cm == CM_ST_CM_ICM ? TR_TB_TB3
                       : cm == CM_ST_CM_USB4 ? TR_TB_USB4 : TR_TB_UNKNOWN;
            }
        }
        return TR_TB_UNKNOWN;
    }
    return TR_TB_NOT;
}

/* The router name of a tunnel port that is an ancestor of devnode dn. */
static void behind_name(int dn, char *out, size_t cap)
{
    int i = dn;

    out[0] = '\0';
    while (i >= 0) {
        if (gw.N[i].PortNhi >= 0) {
            const NHI *h = &nhi[gw.N[i].PortNhi];
            TR_U32 bdf = port_bdf(&gw, nhi, i);
            TR_U32 n = inst_get32(h->R, CM_ST_O_ROUTER_COUNT);
            TR_U32 r;
            for (r = 0; r < n; r++) {
                const unsigned char *e = h->R + CM_ST_HDR_BYTES + r * CM_ST_ENTRY_BYTES;
                if (inst_get32(e, CM_ST_E_BRIDGE) == bdf) {
                    char name[TR_NAME_CHARS];
                    tr_router_name(e, name, sizeof(name));
                    tr_sprintf(out, cap, "behind %s", name);
                    return;
                }
            }
            tr_copy(out, "behind a Thunderbolt port", cap);
            return;
        }
        i = gw.N[i].Parent;
    }
}

/* Design record 0261: a controller that is not started, its label saying
 * so with the problem code Device Manager shows, and its Driver log item. */
static void down_node_add(int u, int i)
{
    const UCTRL *c = &uc[i];
    const DNODE *d = &gw.N[c->Dn];
    char label[200];
    char state[40];
    char key[280];
    int t;

    if (d->Problem != 0) {
        tr_sprintf(state, sizeof(state), "not started (Code %lu)",
                   (unsigned long)d->Problem);
    } else {
        tr_copy(state, "not started", sizeof(state));
    }
    tr_sprintf(label, sizeof(label), "%s  (%s)  %s", dn_name(d),
               c->DownDrv == TR_DRV_XHCI ? "rdcuxhci" : "rdcuehci", state);
    tr_key(key, sizeof(key), "C", c->DrvKey, c->Path);
    t = add_tnode(u, K_CTRL, i, 0, 0, c->Dn, label, key);
    if (t >= 0) {
        log_node_add(t, c->DownDrv == TR_DRV_XHCI ? LOG_HCD : LOG_EHCI, i,
                     c->DrvKey);
    }
}

static void build_usb(int root)
{
    int u = add_tnode(root, K_USBROOT, 0, 0, 0, -1, "USB", "R:usb");
    int i;

    if (u < 0) {
        return;
    }
    for (i = 0; i < ucCount; i++) {
        UCTRL *c = &uc[i];
        char label[200];
        char key[280];
        char suffix[96];
        char rhLabel[80];
        unsigned int ports = 0;
        unsigned int n2 = 0;
        unsigned int n3 = 0;
        int known = 1;
        int k;
        int t;
        int rh;
        if (c->Down) {
            /* Design record 0261: not started, so no root hub; its Driver
             * log item shows the start-failure record. */
            down_node_add(u, i);
            continue;
        }
        if (!c->Ours && !(viewFlags & TR_V_WINUSB)) {
            continue;
        }
        if (c->Dn >= 0) {
            behind_name(c->Dn, c->Behind, sizeof(c->Behind));
        }
        {
            unsigned int ven = 0;
            unsigned int dev = 0;
            int ids = c->Dn >= 0 && tr_pci_ids(gw.N[c->Dn].Id, &ven, &dev);
            char canon[64];
            tr_ctrl_suffix(suffix, sizeof(suffix), ids, ven, dev,
                           ctrl_tb_kind(c->Dn),
                           c->Ours && ids &&
                               inst_xhci_name(ven, dev, canon, sizeof(canon)) == 1);
        }
        tr_sprintf(label, sizeof(label), "%s  (%s)%s%s%s%s%s",
                   c->Dn >= 0 ? dn_name(&gw.N[c->Dn]) : "USB host controller",
                   tr_ctrl_driver(c->Ours, c->Dn >= 0 ? gw.N[c->Dn].Service : NULL),
                   suffix, c->Behind[0] ? " (" : "",
                   c->Behind, c->Behind[0] ? ")" : "",
                   !c->Ours ? ""
                   : c->RecState == 1 ? tr_xhr_tag(c->Rec.Terminal)
                   : c->RecFailed ? " (stopped after a failure)" : "");
        tr_key(key, sizeof(key), "C", c->DrvKey, c->Path);
        t = add_tnode(u, K_CTRL, i, 0, 0, c->Dn, label, key);
        if (t < 0) {
            return;
        }
        if (c->Ours) {
            log_node_add(t, LOG_HCD, i, c->DrvKey[0] ? c->DrvKey : c->Path);
            pci_node_add(t, LOG_HCD, i, c->DrvKey[0] ? c->DrvKey : c->Path);
        } else if (c->Drv == TR_DRV_EHCI) {
            log_node_add(t, LOG_EHCI, i, c->DrvKey[0] ? c->DrvKey : c->Path);
        }
        for (k = 0; k < upCount; k++) {
            if (up[k].Ctrl == i && up[k].ParentUp == -1) {
                ports++;
                if (!up[k].HaveV2 || (up[k].V2Proto & 0x07UL) == 0) {
                    known = 0;
                } else if (up[k].V2Proto & 0x04UL) {
                    n3++;
                } else {
                    n2++;
                }
            }
        }
        {
            /* The total from the hub descriptor; the split only when every
             * advertised port was scanned (the scan has a budget). */
            unsigned int adv = 0;
            int busPow;
            if (c->HaveNode && tr_node_parse(c->Node, sizeof(c->Node), &adv, &busPow)) {
                if (adv != ports) {
                    known = 0;
                }
                ports = adv;
            }
        }
        tr_roothub_label(rhLabel, sizeof(rhLabel), ports, known, n2, n3);
        tr_key(key, sizeof(key), "H", c->DrvKey, "root");
        rh = add_tnode(t, K_ROOTHUB, i, 0, 0, -1, rhLabel, key);
        if (rh >= 0 && c->RootErr == 1) {
            add_tnode(rh, K_NOTE, 0, 0, 0, -1, "(the hub could not be opened)",
                      "N:hub");
        } else if (rh >= 0 && c->RootErr == 2) {
            add_tnode(rh, K_NOTE, 0, 0, 0, -1, "(the hub did not report its ports)",
                      "N:hub");
        } else if (rh >= 0) {
            usb_add_ports(rh, i, -1);
        }
    }
}

/* ======================================================================== */
/* The Thunderbolt branch (record 25 section 3.2)                            */
/* ======================================================================== */

/* A router entry of the model's record for NHI k, or NULL when k or r is
 * outside it. */
static const unsigned char *router_entry(int k, int r)
{
    if (k < 0 || k >= nhiCount || nhi[k].R == NULL || r < 0 ||
        (TR_U32)r >= inst_get32(nhi[k].R, CM_ST_O_ROUTER_COUNT) ||
        (TR_U32)r >= CM_ST_MAX_ROUTERS) {
        return NULL;
    }
    return nhi[k].R + CM_ST_HDR_BYTES + (TR_U32)r * CM_ST_ENTRY_BYTES;
}

static void router_key(const NHI *h, const unsigned char *e, char *out,
                       size_t cap)
{
    TR_U32 kind = inst_get32(e, CM_ST_E_KIND);
    TR_U32 lo = h->HaveQ ? h->Q.EpochLo : 0;

    if (kind == CM_ST_KIND_ICM) {
        tr_sprintf(out, cap, "T:%s:%08lX:i%08lX.%08lX.%08lX", h->Id,
                   (unsigned long)lo,
                   (unsigned long)inst_get32(e, CM_ST_E_PLACE),
                   (unsigned long)inst_get32(e, CM_ST_E_IDS),
                   (unsigned long)inst_get32(e, CM_ST_E_SHORT_ID));
    } else {
        tr_sprintf(out, cap, "T:%s:%08lX:r%08lX%08lX", h->Id, (unsigned long)lo,
                   (unsigned long)inst_get32(e, CM_ST_E_ROUTE_HI),
                   (unsigned long)inst_get32(e, CM_ST_E_ROUTE_LO));
    }
}

static void add_devs_below(int parentT, int dn, int depth)
{
    int i;

    for (i = dn + 1; i < gw.Count; i++) {
        if (gw.N[i].Parent == dn) {
            char label[200];
            char key[280];
            int t;
            char name[160];
            if (gw.N[i].UnitOf == i) {
                unit_label(i, name, sizeof(name));
            } else {
                tr_copy(name, dn_name(&gw.N[i]), sizeof(name));
            }
            if (gw.N[i].UnitOf == i && !dn_started(&gw.N[i])) {
                char tag[64];
                char sen[8];
                tr_stopped_text(gw.N[i].Problem, w2k_code24(&gw.N[i]), tag,
                                sizeof(tag), sen, sizeof(sen));
                tr_sprintf(label, sizeof(label), "%s  [%s]", name, tag);
            } else if (usb_listed(i)) {
                usb_label(i, name, sizeof(name));
                tr_sprintf(label, sizeof(label), "%s%s", name, usb_suffix(i));
            } else {
                tr_sprintf(label, sizeof(label), "%s%s", name,
                           gw.N[i].UnitOf == i && ej_why_not(i) == NULL
                               ? "  [can be stopped]" : "");
            }
            tr_key(key, sizeof(key), "D", gw.N[i].Id, NULL);
            t = add_tnode(parentT, K_DEV, 0, 0, 0, i, label, key);
            if (t >= 0 && depth < 12) {
                add_devs_below(t, i, depth + 1);
            }
        }
    }
}

static void add_router(int parentT, int k, TR_U32 r, int portNode,
                       int *unitsShown)
{
    const NHI *h = &nhi[k];
    const unsigned char *e = h->R + CM_ST_HDR_BYTES + r * CM_ST_ENTRY_BYTES;
    TR_U32 tun = inst_get32(e, CM_ST_E_TUNNELS);
    char name[TR_NAME_CHARS];
    char gen[32];
    char label[200];
    char key[280];
    char tkey[300];
    int t;
    int c;
    int i;
    int unit = -1;

    tr_router_name(e, name, sizeof(name));
    tr_gen_text(inst_get32(e, CM_ST_E_GEN), gen, sizeof(gen));
    tr_sprintf(label, sizeof(label), "%s  (%s), %s", name, gen,
               tr_appr_text(inst_get32(e, CM_ST_E_APPROVAL)));
    router_key(h, e, key, sizeof(key));
    t = add_tnode(parentT, K_ROUTER, k, (int)r, 0, -1, label, key);
    if (t < 0) {
        return;
    }
    if (portNode >= 0) {
        for (i = portNode + 1; i < gw.Count; i++) {
            if (gw.N[i].Parent == portNode) {
                unit = i;
                break;
            }
        }
    }
    for (c = 0; c < 3; c++) {
        TR_U32 v = (tun >> (4 * c)) & 0xFUL;
        static const char *const names[3] = { "PCIe tunnel", "USB3 tunnel",
                                              "DisplayPort tunnel" };
        int tt;
        if (c == 0 && unit >= 0) {
            char shown[160];
            if (gw.N[unit].UnitOf == unit) {
                unit_label(unit, shown, sizeof(shown));
            } else {
                tr_copy(shown, dn_name(&gw.N[unit]), sizeof(shown));
            }
            tr_sprintf(label, sizeof(label), "%s: %s  - %s", names[c],
                       tr_tun_text(v), shown);
        } else {
            tr_sprintf(label, sizeof(label), "%s: %s", names[c], tr_tun_text(v));
        }
        tr_sprintf(tkey, sizeof(tkey), "%s:t%d", key, c);
        tt = add_tnode(t, K_TUNNEL, k, (int)r, c, -1, label, tkey);
        if (c == 0 && tt >= 0 && portNode >= 0 && !*unitsShown &&
            (viewFlags & TR_V_BEHIND)) {
            add_devs_below(tt, portNode, 0);
            *unitsShown = 1;
        }
    }
}

static void build_tb(int root)
{
    int tb = add_tnode(root, K_TBROOT, 0, 0, 0, -1, "Thunderbolt and USB4", "R:tb");
    int k;

    if (tb < 0) {
        return;
    }
    if (nhiCount == 0) {
        add_tnode(tb, K_NOTE, 0, 0, 0, -1,
                  "(no Thunderbolt or USB4 controller driven by rdcucm)", "N:tb");
    }
    for (k = 0; k < nhiCount; k++) {
        NHI *h = &nhi[k];
        const DNODE *d = &gw.N[h->Node];
        char label[200];
        char key[280];
        int t;
        TR_U32 ports;
        TR_U32 active;
        TR_U32 n;
        TR_U32 j;
        TR_U32 r;
        int *placed;

        if (h->R == NULL) {
            tr_sprintf(label, sizeof(label),
                       "%s  (the driver has not published its device list)",
                       dn_name(d));
        } else {
            tr_sprintf(label, sizeof(label), "%s  [%s], %s%s", dn_name(d),
                       tr_cm_text(inst_get32(h->R, CM_ST_O_CM)),
                       tr_stage_text(inst_get32(h->R, CM_ST_O_STAGE)),
                       !h->HaveQ ? "  (not confirmed: eject unavailable)"
                       : !tr_query_current(&h->Q) ? "  (not current)" : "");
        }
        tr_key(key, sizeof(key), "N", h->Id, NULL);
        t = add_tnode(tb, K_NHI, k, 0, 0, h->Node, label, key);
        if (t >= 0) {
            log_node_add(t, LOG_CM, k, h->Id);
            pci_node_add(t, LOG_CM, k, h->Id);
            net_node_add(t, k, h->Id);
        }
        if (t < 0 || h->R == NULL) {
            continue;
        }
        ports = inst_get32(h->R, CM_ST_O_PORT_COUNT);
        active = inst_get32(h->R, CM_ST_O_PORT_ACTIVE);
        n = inst_get32(h->R, CM_ST_O_ROUTER_COUNT);
        placed = (int *)calloc(n + 1, sizeof(int));
        if (placed == NULL) {
            continue;
        }
        for (j = 0; j < ports && j < CM_ST_MAX_PORTS; j++) {
            TR_U32 bdf = inst_get32(h->R, CM_ST_O_PORTS + 4 * j);
            int portNode = -1;
            int pt;
            int any = 0;
            int unitsShown = 0;
            int i;
            for (i = 0; i < gw.Count; i++) {
                if (gw.N[i].PortNhi == k && gw.N[i].PortIdx == (int)j) {
                    portNode = i;
                }
            }
            tr_sprintf(label, sizeof(label), "Port %lu (bridge %02lX:%02lX.%lu): %s",
                       (unsigned long)(j + 1), (unsigned long)CM_ST_BDF_BUS(bdf),
                       (unsigned long)CM_ST_BDF_DEV(bdf),
                       (unsigned long)CM_ST_BDF_FN(bdf),
                       (active & (1UL << j)) ? "active" : "not active");
            tr_sprintf(key, sizeof(key), "P:%s:%08lX", h->Id, (unsigned long)bdf);
            pt = add_tnode(t, K_PORT, k, (int)j, 0, portNode, label, key);
            if (pt < 0) {
                break;
            }
            for (r = 0; r < n; r++) {
                const unsigned char *e = h->R + CM_ST_HDR_BYTES + r * CM_ST_ENTRY_BYTES;
                if (inst_get32(e, CM_ST_E_BRIDGE) == bdf) {
                    add_router(pt, k, r, portNode, &unitsShown);
                    placed[r] = 1;
                    any = 1;
                }
            }
            if (!any) {
                if (portNode >= 0 && (viewFlags & TR_V_BEHIND)) {
                    add_devs_below(pt, portNode, 0);
                }
                tr_copy(tn[pt].Label + strlen(tn[pt].Label), ", no device",
                        sizeof(tn[pt].Label) - strlen(tn[pt].Label));
            }
        }
        for (r = 0; r < n; r++) {
            if (!placed[r]) {
                int none = 1;
                add_router(t, k, r, -1, &none);
            }
        }
        free(placed);
    }
}

/* ======================================================================== */
/* Refresh                                                                   */
/* ======================================================================== */

static void model_free_usb(void)
{
    int i;

    for (i = 0; i < upCount; i++) {
        free(up[i].Cfg);
        free(up[i].Bos);
    }
    for (i = 0; i < ucCount; i++) {
        free(uc[i].Xq);
        uc[i].Xq = NULL;
        uc[i].XqState = 0;
    }
    upCount = 0;
    ucCount = 0;
}

/* ---- the running drivers' versions (record 25 section 18) --------------- */

static int hcd_query(int c, unsigned char **buf, TR_XHQ *x, DWORD *err);

typedef DWORD (WINAPI *PFN_TRGFVIS)(LPCSTR, LPDWORD);
typedef BOOL (WINAPI *PFN_TRGFVI)(LPCSTR, DWORD, DWORD, LPVOID);
typedef BOOL (WINAPI *PFN_TRVQV)(LPCVOID, LPCSTR, LPVOID *, PUINT);
typedef BOOL (WINAPI *PFN_TRW64DIS)(PVOID *);
typedef BOOL (WINAPI *PFN_TRW64REV)(PVOID);

/* A file's VS_FIXEDFILEINFO file version, read with WOW64's redirection
 * off around the reads alone (version.dll loaded before, with it on). */
static int file_version_of(const char *path, TR_U32 v[4])
{
    HMODULE ver;
    HMODULE k32;
    PFN_TRGFVIS gfvis;
    PFN_TRGFVI gfvi;
    PFN_TRVQV vqv;
    PFN_TRW64DIS dis = NULL;
    PFN_TRW64REV rev = NULL;
    PVOID redir = NULL;
    BOOL off = FALSE;
    DWORD size = 0;
    DWORD dummy;
    void *block = NULL;
    VS_FIXEDFILEINFO *ffi;
    UINT len;
    int ok = 0;

    ver = inst_sys_load("version.dll");
    if (ver == NULL) {
        return 0;
    }
    gfvis = (PFN_TRGFVIS)GetProcAddress(ver, "GetFileVersionInfoSizeA");
    gfvi = (PFN_TRGFVI)GetProcAddress(ver, "GetFileVersionInfoA");
    vqv = (PFN_TRVQV)GetProcAddress(ver, "VerQueryValueA");
    k32 = GetModuleHandleA("kernel32.dll");
    if (k32 != NULL) {
        dis = (PFN_TRW64DIS)GetProcAddress(k32, "Wow64DisableWow64FsRedirection");
        rev = (PFN_TRW64REV)GetProcAddress(k32, "Wow64RevertWow64FsRedirection");
    }
    if (gfvis != NULL && gfvi != NULL && vqv != NULL) {
        if (dis != NULL && rev != NULL) {
            off = dis(&redir);
        }
        size = gfvis(path, &dummy);
        block = size != 0 ? malloc(size) : NULL;
        if (block != NULL && gfvi(path, 0, size, block) &&
            vqv(block, "\\", (LPVOID *)&ffi, &len) &&
            len >= sizeof(VS_FIXEDFILEINFO)) {
            v[0] = HIWORD(ffi->dwFileVersionMS);
            v[1] = LOWORD(ffi->dwFileVersionMS);
            v[2] = HIWORD(ffi->dwFileVersionLS);
            v[3] = LOWORD(ffi->dwFileVersionLS);
            ok = 1;
        }
        if (off) {
            rev(redir);
        }
        free(block);
    }
    FreeLibrary(ver);
    return ok;
}

typedef struct _TRPEND {
    const char *Target;
    char Short[MAX_PATH];
    char *Out;
    size_t Cap;
    int Hit;
} TRPEND;

static int pending_9x_line(void *ctx, const char *key, const char *value)
{
    TRPEND *p = (TRPEND *)ctx;
    char sk[MAX_PATH];
    DWORD n;

    if (key[0] == '\0' || inst_eq(key, "NUL")) {
        return 1;
    }
    n = GetShortPathNameA(key, sk, sizeof(sk));
    if (n == 0 || n >= sizeof(sk)) {
        tr_copy(sk, key, sizeof(sk));
    }
    if (inst_eq(key, p->Target) || inst_eq(sk, p->Short)) {
        tr_copy(p->Out, value, p->Cap);
        p->Hit = 1;
    }
    return 1;
}

/* The source of a replacement of `target` pending for the next start:
 * WININIT.INI's [rename] on 98 SE and ME, PendingFileRenameOperations on
 * NT. 1 and out; 0 none. */
static int pending_source(const char *target, char *out, size_t cap)
{
    char win[MAX_PATH];
    char ini[MAX_PATH + 16];
    char *text;
    HANDLE f;
    DWORD size;
    DWORD got = 0;
    TRPEND p;
    DWORD n;
    HKEY k;
    DWORD type;

    out[0] = '\0';
    if (!envNt) {
        if (GetWindowsDirectoryA(win, sizeof(win)) == 0) {
            return 0;
        }
        tr_sprintf(ini, sizeof(ini), "%s\\WININIT.INI", win);
        f = CreateFileA(ini, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                        NULL, OPEN_EXISTING, 0, NULL);
        if (f == INVALID_HANDLE_VALUE) {
            return 0;
        }
        size = GetFileSize(f, NULL);
        text = (size != 0xFFFFFFFFUL && size < 262144UL)
                   ? (char *)malloc(size + 1) : NULL;
        if (text != NULL && !ReadFile(f, text, size, &got, NULL)) {
            got = 0;
        }
        CloseHandle(f);
        if (text == NULL) {
            return 0;
        }
        text[got] = '\0';
        memset(&p, 0, sizeof(p));
        p.Target = target;
        n = GetShortPathNameA(target, p.Short, sizeof(p.Short));
        if (n == 0 || n >= sizeof(p.Short)) {
            tr_copy(p.Short, target, sizeof(p.Short));
        }
        p.Out = out;
        p.Cap = cap;
        (void)inst_rename_scan(text, pending_9x_line, &p);
        free(text);
        return p.Hit;
    }
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE,
                      "SYSTEM\\CurrentControlSet\\Control\\Session Manager", 0,
                      KEY_QUERY_VALUE, &k) != ERROR_SUCCESS) {
        return 0;
    }
    size = 0;
    n = 0;
    text = NULL;
    if (RegQueryValueExA(k, "PendingFileRenameOperations", NULL, &type, NULL,
                         &size) == ERROR_SUCCESS && type == REG_MULTI_SZ &&
        size != 0 && size < 262144UL) {
        text = (char *)malloc(size + 2);
        if (text != NULL &&
            RegQueryValueExA(k, "PendingFileRenameOperations", NULL, &type,
                             (LPBYTE)text, &size) == ERROR_SUCCESS) {
            text[size] = '\0';
            text[size + 1] = '\0';
            n = tr_pfro_find(text, size + 2, target, out, cap) ? 1UL : 0UL;
        }
        free(text);
    }
    RegCloseKey(k);
    return n != 0;
}

/* The version of the driver file the next start loads (section 18 item
 * 2): a pending replacement's source, else system32\drivers\<sys>. */
static int installed_version(const char *sys, TR_U32 v[4])
{
    char win[MAX_PATH];
    char drv[MAX_PATH + 32];
    char src[MAX_PATH + 32];

    if (GetWindowsDirectoryA(win, sizeof(win)) == 0) {
        return 0;
    }
    tr_sprintf(drv, sizeof(drv), "%s\\system32\\drivers\\%s", win, sys);
    if (pending_source(drv, src, sizeof(src))) {
        return file_version_of(src, v);
    }
    return file_version_of(drv, v);
}

/* Each xhci98 controller's running version: the query's header alone. */
static void hc_ver_read(void)
{
    int c;

    for (c = 0; c < ucCount; c++) {
        unsigned char b[XHQ_HDR_BYTES];
        DWORD got = 0;
        HANDLE h;
        uc[c].VerHave = 0;
        uc[c].VerRunning = 0;
        if (!uc[c].Ours) {
            continue;
        }
        h = open_device(uc[c].Path);
        if (h == INVALID_HANDLE_VALUE) {
            continue;
        }
        memset(b, 0, sizeof(b));
        if (DeviceIoControl(h, XHQ_IOCTL, NULL, 0, b, sizeof(b), &got, NULL) &&
            tr_xhq_driver(b, got, &uc[c].VerRunning) >= 0) {
            uc[c].VerHave = 1;
        }
        CloseHandle(h);
    }
}

static void ver_refresh(void)
{
    int c;

    verWarn = 0;
    verFileHcdOk = installed_version("rdcuxhci.sys", verFileHcd);
    verFileCmOk = installed_version("rdcucm.sys", verFileCm);
    hc_ver_read();
    for (c = 0; c < ucCount; c++) {
        if (uc[c].Ours &&
            tr_ver_state(uc[c].VerHave, uc[c].VerRunning,
                         verFileHcdOk ? verFileHcd : NULL) == TR_VER_DIFFERS) {
            verWarn = 1;
        }
    }
    for (c = 0; c < nhiCount; c++) {
        if (nhi[c].HaveQ &&
            tr_ver_state(1, nhi[c].Q.Version == CM_Q_VERSION_1
                                ? 0 : nhi[c].Q.RmDriver,
                         verFileCmOk ? verFileCm : NULL) == TR_VER_DIFFERS) {
            verWarn = 1;
        }
    }
}

/* The "Driver version:" line (section 18 item 4), when it says anything. */
static void ver_details(TR_TEXT *t, int have, TR_U32 running,
                        const TR_U32 *file)
{
    char line[200];
    int st = tr_ver_state(have, running, file);

    if (st == TR_VER_UNKNOWN) {
        return;
    }
    tr_ver_line(st, running, file, line, sizeof(line));
    tr_printf(t, "  Driver version: %s\n", line);
}

/* The device record of controller c's port path, reading the query once
 * a refresh (record 25 section 19 items 2 and 5): 1 and *r; 0 no record;
 * -1 the driver serves none. */
static int uport_xport(const UPORT *p, TR_XPORT *r)
{
    UCTRL *c = &uc[p->Ctrl];
    TR_U32 root;
    TR_U32 route;
    DWORD err;

    if (c->XqState == 0) {
        c->XqState = hcd_query(p->Ctrl, &c->Xq, &c->X, &err) == 1 ? 1 : -1;
    }
    if (c->XqState != 1 || c->X.Version < XHQ_VERSION_2) {
        return -1;
    }
    if (!tr_path_route(p->Path, &root, &route)) {
        return 0;
    }
    return tr_xhq_xport_find(&c->X, root, route, r);
}

/* 1 when the port's device is mass storage by what the tool read: its
 * class, or an interface of class 08 in its configuration. */
static int uport_is_storage(const UPORT *p)
{
    DWORD at = 0;

    if (p->Conn.Dev[4] == 0x08) {
        return 1;
    }
    while (p->Cfg != NULL && at + 2 <= p->CfgN && p->Cfg[at] >= 2) {
        if (p->Cfg[at + 1] == 4 && p->Cfg[at] >= 9 && at + 9 <= p->CfgN &&
            p->Cfg[at + 5] == 0x08) {
            return 1;
        }
        at += p->Cfg[at];
    }
    return 0;
}

/* The service of the devnode the record's interface is: the device's own
 * for a device PDO, else its child with that interface's &MI_. */
static const char *uport_xport_service(const UPORT *p, const TR_XPORT *r)
{
    char mi[8];
    int i;

    if (p->Dn < 0) {
        return NULL;
    }
    if (r->Iface == 0xFFUL) {
        return gw.N[p->Dn].Service;
    }
    tr_sprintf(mi, sizeof(mi), "&MI_%02lX", (unsigned long)(r->Iface & 0xFFUL));
    for (i = 0; i < gw.Count; i++) {
        if (gw.N[i].Parent == p->Dn && strstr(gw.N[i].Id, mi) != NULL) {
            return gw.N[i].Service;
        }
    }
    return NULL;
}

static void model_from_walk(int withUsb, int haveControllers);

/* The device tree, the NHIs and their units; the USB branch too when
 * withUsb. */
static void refresh_model(int withUsb)
{
    /* The Settings window holds indexes into gw: no new walk until it
     * closes (refresh_window after it runs this again). */
    if (setOpen) {
        setMissed = 1;
        return;
    }
    if (usbJob != NULL) {
        return;
    }
    if (rstBusy) {
        /* A restart's settle: no reading of its controller until it ends
         * (record 25 section 27 item 4); the restart reads the model again
         * when it has answered. */
        return;
    }
    model_free_usb();
    if (!walk(&gw)) {
        gw.Count = 0;
    }
    model_from_walk(withUsb, 0);
}

/* Collection may have already used these controllers to write their logs.
 * Only the port scan is still needed in that case. */
static void model_from_walk(int withUsb, int haveControllers)
{
    int root;
    int s;

    tnCount = 0;
    usbDevices = 0;
    tbDevices = 0;
    /* A new model: the poll compares against it again, not against an
     * answer the model may not hold. */
    for (root = 0; root < TR_SNAP_NHI; root++) {
        free(pollBuf[root]);
        pollBuf[root] = NULL;
        pollId[root][0] = '\0';
    }
    for (s = w2kStoppedN - 1; s >= 0; s--) {
        int k = walk_find_id(&gw, w2kStopped[s]);
        if ((k >= 0 && dn_started(&gw.N[k])) ||
            (k < 0 && gw.Count > 0 && gw.Bad == 0)) {
            memmove(w2kStopped[s], w2kStopped[s + 1],
                    (w2kStoppedN - s - 1) * sizeof(w2kStopped[0]));
            w2kStoppedN--;
        }
    }
    nhi_find(&gw);
    derive(&gw, nhi, nhiCount);
    if (!haveControllers) {
        usb_controllers();
    }
    usb_scan_ports();
    usb_derive();
    ver_refresh();
    /* The window's and the report's reading; the tray alone reads the
     * holds on its job thread instead (hold_poll), so that its timer and
     * menus never wait on a controller's door. */
    if (hTray == NULL || hMain != NULL) {
        hold_read_all();
    } else {
        for (s = 0; s < ucCount; s++) {
            uc[s].HoldState = 0;
        }
    }
    if (envNt) {
        disk_letters_nt(&gw, -1);
    }
    for (root = 0; root < nhiCount; root++) {
        if (nhi[root].R != NULL) {
            tbDevices += (int)inst_get32(nhi[root].R, CM_ST_O_ROUTER_COUNT);
        }
    }
    fast_scan();
    stor_scan();
    if (hTray != NULL) {
        /* Every model refresh, by whichever path: the controllers listed
         * may have changed (record 25 section 7.2.1 items 3 and 5). */
        red_hc_read();
        tray_red();
    }
    if (!withUsb) {
        return;
    }
    root = add_tnode(-1, K_ROOT, 0, 0, 0, -1, "My Computer", "R:root");
    if (viewFlags & TR_V_TB) {
        build_tb(root);
    }
    if (viewFlags & TR_V_USB) {
        build_usb(root);
    }
    if (gw.Bad) {
        add_tnode(root, K_NOTE, gw.Bad, 0, 0, -1,
                  "(some device entries could not be read whole)", "N:bad");
    }
    add_tnode(root, K_DIAG, 0, 0, 0, -1, "PCI and bridge diagnostics",
              "R:diag");
}

/* ======================================================================== */
/* The details                                                               */
/* ======================================================================== */

/* One logical configuration of devnode dn (kind TR_LC_*), each descriptor
 * a line; 1 when it had one. 0 otherwise, with the configuration manager's
 * answer in *answer (TR_CR_NO_MORE_LOG_CONF: it has none). Read only, no
 * rights needed. claimed: the IRQ XhciInterruptMode 4 claimed (task
 * 50.18), said beside the first IRQ, or at the end where there is none; 0
 * none. */
static int res_conf(TR_TEXT *t, DWORD dn, ULONG kind, const char *title,
                    ULONG *answer, TR_U32 claimed)
{
    TR_CMH lc = 0;
    TR_CMH rd;
    TR_CMH next;
    ULONG rid = 0;
    ULONG cr;
    int any = 0;
    int guard = 0;

    *answer = TR_CR_CALL_NOT_IMPLEMENTED;
    if (api.FirstLogConf == NULL || api.NextResDes == NULL ||
        api.ResDesSize == NULL || api.ResDesData == NULL) {
        return 0;
    }
    cr = api.FirstLogConf(&lc, dn, kind);
    *answer = cr;
    if (cr != TR_CR_SUCCESS) {
        return 0;
    }
    tr_printf(t, "  %s:\n", title);
    rd = lc;
    while (guard++ < 64 &&
           api.NextResDes(&next, rd, 0UL, &rid, 0) == TR_CR_SUCCESS) {
        ULONG size = 0;
        unsigned char buf[512];
        if (rd != lc && api.FreeResDes != NULL) {
            api.FreeResDes(rd);
        }
        rd = next;
        any = 1;
        if (api.ResDesSize(&size, rd, 0) == TR_CR_SUCCESS && size == 0) {
            /* 98 SE: a type only a private arbitrator knows (67 on a PCI
             * bridge); CONFIGMG arbitrates memory, I/O, DMA and IRQ alone. */
            tr_printf(t, "    Resource type %lu (no data)\n", (unsigned long)rid);
            continue;
        }
        if (api.ResDesSize(&size, rd, 0) != TR_CR_SUCCESS || size > sizeof(buf) ||
            api.ResDesData(rd, buf, size, 0) != TR_CR_SUCCESS) {
            tr_printf(t, "    (a resource of type %lu, %lu bytes, that could not be "
                         "read)\n", (unsigned long)rid, (unsigned long)size);
            continue;
        }
        {
            TR_U32 m4 = rid == TR_RES_IRQ ? claimed : 0;
#ifdef _WIN64
            tr_res_text_m4(t, rid, buf, size,
                           kind == TR_LC_ALLOC || kind == TR_LC_BOOT, 1, m4);
#else
            tr_res_text_m4(t, rid, buf, size,
                           kind == TR_LC_ALLOC || kind == TR_LC_BOOT, 0, m4);
#endif
            if (m4 != 0) {
                tr_res_claimed_text(t, m4);
                claimed = 0;
            }
        }
    }
    if (rd != lc && api.FreeResDes != NULL) {
        api.FreeResDes(rd);
    }
    if (api.FreeLogConf != NULL) {
        api.FreeLogConf(lc);
    }
    if (!any && claimed == 0) {
        tr_put(t, "    none\n");
    }
    if (claimed != 0) {
        tr_res_claimed_text(t, claimed);
    }
    return 1;
}

/* Task 50.18: the IRQ xhci98 claimed for devnode d's message under
 * XhciInterruptMode 4 (tr_log.h tr_msg4_claimed_irq), from its
 * controller's query, read once a refresh; 0 for any other devnode, mode
 * or answer. */
static TR_U32 res_msg4_irq(const DNODE *d)
{
    int c;
    DWORD err;

    for (c = 0; c < ucCount; c++) {
        if (!uc[c].Ours || uc[c].Dn < 0 || &gw.N[uc[c].Dn] != d) {
            continue;
        }
        if (uc[c].XqState == 0) {
            uc[c].XqState = hcd_query(c, &uc[c].Xq, &uc[c].X, &err) == 1
                                ? 1 : -1;
        }
        return uc[c].XqState == 1
                   ? tr_msg4_claimed_irq(uc[c].X.Ctr, uc[c].X.CtrBytes) : 0;
    }
    return 0;
}

/* The resources of devnode dn (record 25 revision 10, addendum): what is
 * allocated, and, with a problem code, what it asked for. */
static void details_resources(TR_TEXT *t, const DNODE *d)
{
    ULONG answer;
    TR_U32 claimed;

    if (api.FirstLogConf == NULL || api.NextResDes == NULL) {
        return;     /* this Windows does not offer the calls */
    }
    claimed = res_msg4_irq(d);
    if (!res_conf(t, d->Dn, TR_LC_ALLOC, "Resources", &answer, claimed)) {
        if (answer == TR_CR_NO_MORE_LOG_CONF) {
            tr_put(t, "  Resources:     none allocated\n");
        } else {
            tr_printf(t, "  Resources:     not read (answer %lu)\n",
                      (unsigned long)answer);
        }
        if (claimed != 0) {
            tr_res_claimed_text(t, claimed);
        }
    }
    if (d->Problem != 0) {
        res_conf(t, d->Dn, TR_LC_BOOT, "Asked for (boot configuration)",
                 &answer, 0);
        if (!res_conf(t, d->Dn, TR_LC_FILTERED, "Asked for (filtered list)",
                      &answer, 0)) {
            res_conf(t, d->Dn, TR_LC_BASIC, "Asked for (first of the lists)",
                     &answer, 0);
        }
    }
}

/* The details pane's wrapped text: lead (17 columns) and the text, broken
 * at spaces to 62 columns, each further line under the first. */
static void details_lead(TR_TEXT *t, const char *lead, const char *s)
{
    char line[80];
    size_t n;
    size_t cut;

    while (*s != '\0') {
        n = strlen(s);
        cut = n;
        if (n > 62) {
            cut = 62;
            while (cut > 0 && s[cut] != ' ') {
                cut--;
            }
            if (cut == 0) {
                cut = 62;
            }
        }
        memcpy(line, s, cut);
        line[cut] = '\0';
        tr_printf(t, "%s%s\n", lead, line);
        lead = "                 ";
        s += cut;
        while (*s == ' ') {
            s++;
        }
    }
}

/* A note in the details pane's style: "  Note:          " and the text. */
static void details_note(TR_TEXT *t, const char *s)
{
    details_lead(t, "  Note:          ", s);
}

/* Device Manager's entry for devnode dn; haveRunning and running the
 * version its driver said (tr_ver_state's form), for the mixed-install
 * note (owner): haveRunning 0 where no running version is
 * known (xhciuas, a device). */
static void details_devnode(TR_TEXT *t, int dn, int haveRunning,
                            TR_U32 running)
{
    const DNODE *d;
    char path[300];
    char ver[64];
    char note[200];
    TR_U32 installed;

    if (dn < 0) {
        return;
    }
    d = &gw.N[dn];
    /* Task 50.39: a value read as it is is written whole (TR_FIT_WHOLE). */
    tr_printf(t, "\nDevice Manager entry\n");
    tr_printf(t, "\001  Description:   %s\n", d->Desc[0] ? d->Desc : "(none)");
    tr_printf(t, "\001  Instance ID:   %s\n", d->Id);
    tr_printf(t, "\001  Hardware ID:   %s\n", d->Hw[0] ? d->Hw : "(none)");
    tr_printf(t, "\001  Driver:        %s\n",
              d->Service[0] ? d->Service : "(none)");
    if (d->Driver[0] != '\0') {
        tr_printf(t, "\001  Driver key:    %s\n", d->Driver);
        driver_key_path(d, path, sizeof(path));
        if (reg_text(HKEY_LOCAL_MACHINE, path, "DriverVersion", ver,
                     sizeof(ver)) > 0) {
            tr_printf(t, "\001  Version:       %s\n", ver);
            if (tr_ver_parse(ver, &installed) &&
                tr_ver_mixed(installed, haveRunning, running, note,
                             sizeof(note))) {
                details_note(t, note);
            }
        }
        /* Where the entry came from (owner): each line only
         * where Windows recorded the value. */
        if (reg_text(HKEY_LOCAL_MACHINE, path, "InfPath", ver,
                     sizeof(ver)) > 0 && ver[0] != '\0') {
            tr_printf(t, "\001  INF file:      %s\n", ver);
        }
        if (reg_text(HKEY_LOCAL_MACHINE, path, "MatchingDeviceId", note,
                     sizeof(note)) > 0 && note[0] != '\0') {
            tr_printf(t, "\001  Matching ID:   %s\n", note);
        }
        if (reg_text(HKEY_LOCAL_MACHINE, path, "ProviderName", note,
                     sizeof(note)) > 0 && note[0] != '\0') {
            tr_printf(t, "\001  Provider:      %s\n", note);
        }
    }
    tr_printf(t, "  Status:        0x%08lX (%s)\n", (unsigned long)d->Status,
              dn_started(d) ? "started" : "not started");
    tr_printf(t, "  Problem code:  %lu\n", (unsigned long)d->Problem);
    if (envNt && d->HasCaps) {
        tr_printf(t, "  Removable:     %s; surprise removal OK: %s\n",
                  (d->Caps & TR_CM_DEVCAP_REMOVABLE) ? "yes" : "no",
                  (d->Caps & TR_CM_DEVCAP_SURPRISEOK) ? "yes" : "no");
    }
    if (inst_starts(d->Id, "PCI\\")) {
        unsigned int bus;
        unsigned int dev;
        if (envNt && d->HasLoc) {
            tr_printf(t, "  PCI location:  %02lX:%02lX.%lu\n", (unsigned long)d->Bus,
                      (unsigned long)(d->Addr >> 16), (unsigned long)(d->Addr & 0xFFFFUL));
        } else if (!envNt && tr_pci_loc9x(d->Id, &bus, &dev)) {
            const char *fn = strstr(d->Id, "&FUNC_");
            tr_printf(t, "  PCI location:  %02X:%02X.%lu\n", bus, dev,
                      fn != NULL ? strtoul(fn + 6, NULL, 16) : 0UL);
        }
    }
    details_resources(t, d);
}

/* The NHI index and member location of unit u (its parent, the tunnel
 * port), or -1. */
static int unit_member(const WALK *w, int u, INST_U32 *member)
{
    int p = w->N[u].Parent;

    if (p < 0 || !w->N[p].HasLoc || !w->N[u].HasLoc) {
        return -1;
    }
    *member = tr_mark_member(w->N[p].Bus, w->N[p].Addr);
    return w->N[p].PortNhi;
}

/* Unit u's mark state (TR_MK_*), from its NHI's marks answer and its
 * devnode's LowerFilters (record 21 section 7.4, revision 3). */
static int unit_mark(int u)
{
    static char lf[1024];
    INST_U32 member = 0;
    DWORD n = 0;
    int k = unit_member(&gw, u, &member);
    int entry;

    if (k < 0 || k >= nhiCount || !nhi[k].HaveQ) {
        return TR_MK_FAILED;
    }
    if (nhi[k].MAnswered != 1) {
        return tr_mark_state(nhi[k].MAnswered, NULL, -1, 0);
    }
    entry = tr_mark_find(nhi[k].M, member, gw.N[u].Bus, gw.N[u].Addr, 0);
    if (!prop_ok(cm_prop(gw.N[u].Dn, TR_CM_DRP_LOWERFILTERS, lf, sizeof(lf),
                         &n))) {
        return TR_MK_FAILED;
    }
    return tr_mark_state(1, nhi[k].M, entry, tr_msz_has(lf, n, "rdcucm"));
}

static void details_unit(TR_TEXT *t, int dn)
{
    const DNODE *d = &gw.N[dn];
    int u = d->UnitOf;
    int i;

    if (u < 0) {
        return;
    }
    {
        char name[160];
        unit_label(u, name, sizeof(name));
        tr_printf(t, "\n\001Unit behind a Thunderbolt port: %s\n", name);
        if (strcmp(name, dn_name(&gw.N[u])) != 0) {
            tr_printf(t, "  What stops: %s and everything on it.\n",
                      dn_name(&gw.N[u]));
        }
    }
    if (ej_why_not(u) == NULL) {
        tr_put(t, "  It can be stopped here (Action > Safely Remove).\n");
    } else if (!dn_started(&gw.N[u])) {
        char tag[64];
        char sen[96];
        tr_stopped_text(gw.N[u].Problem, w2k_code24(&gw.N[u]), tag,
                        sizeof(tag), sen, sizeof(sen));
        tr_printf(t, "  %s\n", sen);
    } else {
        tr_printf(t, "  It cannot be stopped here now: %s.\n", ej_why_not(u));
    }
    if (envNt && gw.N[u].HasCaps) {
        if ((gw.N[u].Caps & TR_CM_DEVCAP_REMOVABLE) &&
            !(gw.N[u].Caps & TR_CM_DEVCAP_SURPRISEOK)) {
            tr_put(t, "  Windows lists it in Safely Remove Hardware too.\n");
        } else if (inst_unit_not_marked(1, gw.N[u].Caps)) {
            /* Whatever the cause (the first plug, a rebuilt stack:
             * EJRB.1). */
            tr_put(t, "  Not marked removable: Windows may not list it in "
                      "Safely Remove Hardware.\n  Safely Remove here stops "
                      "it with administrator rights, asking for them\n  when "
                      "needed.\n");
        } else {
            tr_put(t, "  Windows does not list it in Safely Remove Hardware; "
                      "stop it from here.\n");
        }
    }
    if (envNt) {
        int mk = unit_mark(u);
        const char *clause = tr_mark_clause(mk, gw.N[u].HasCaps,
                                            (INST_U32)gw.N[u].Caps);
        tr_printf(t, "  Safe-removal mark: %s.\n", tr_mark_text(mk));
        if (clause[0] != '\0') {
            tr_printf(t, "  %s\n", clause);
        }
    } else if (!envNt) {
        tr_printf(t, "  %s\n",
                  inst_removable_9x_text((INST_U32)gw.N[u].Status, 1));
    }
    tr_put(t, "  Devices that stop with it:\n");
    for (i = u; i < gw.Count; i++) {
        if (gw.N[i].UnitOf == u) {
            tr_printf(t, "\001    %s\n", dn_name(&gw.N[i]));
        }
    }
}

static void details_nhi(TR_TEXT *t, int k)
{
    const NHI *h = &nhi[k];
    const unsigned char *R = h->R;
    TR_U32 j;
    TR_U32 ports;

    tr_printf(t, "Thunderbolt / USB4 host interface\n");
    lv_details(t, h->Node, TR_LV_XHCICM);
    ver_details(t, h->HaveQ,
                h->Q.Version == CM_Q_VERSION_1 ? 0 : h->Q.RmDriver,
                verFileCmOk ? verFileCm : NULL);
    if (R == NULL) {
        tr_printf(t, "  The Thunderbolt driver has not published its device "
                     "list (%s).\n", h->Why);
        return;
    }
    tr_printf(t, "  Source:              %s\n",
              h->HaveQ ? "the driver's query device" : "the registry record (shown only)");
    if (h->HaveQ) {
        tr_printf(t, "  Query device:        %s%s\n", h->QName,
                  h->ByName ? " (matched by name; this system gives no "
                              "instance ID)" : "");
        tr_printf(t, "  Last pass:           %lu, %lu ms ago%s\n",
                  (unsigned long)h->Q.Pass, (unsigned long)h->Q.AgeMs,
                  tr_query_current(&h->Q) ? "" : " (not current)");
        tr_printf(t, "  Liveness:            %s\n", tr_live_text(h->Q.Live));
        if (envNt) {
            tr_printf(t, "  Mark service:        %s (rdcumark)\n",
                      tr_mksvc_text(mksvc_state()));
        }
        tr_printf(t, "  Start epoch:         %08lX%08lX\n",
                  (unsigned long)h->Q.EpochHi, (unsigned long)h->Q.EpochLo);
        {
            char rmText[160];
            tr_removal_text(&h->Q, rmText, sizeof(rmText));
            tr_printf(t, "  Unexpected removals: %s\n", rmText);
            /* Record 21 section 4.5.17: networking or not. */
            if (tr_ring_irq_text(h->Q.RmIrq, envNt, rmText,
                                 sizeof(rmText))) {
                tr_printf(t, "  Ring interrupt:      %s\n", rmText);
            }
        }
        if (h->Q.Flags & CM_Q_F_STOPPING) {
            tr_put(t, "  The controller is stopping.\n");
        }
    } else {
        tr_printf(t, "  Not confirmed: eject unavailable (%s).\n", h->Why);
    }
    tr_printf(t, "  NHI PCI ID:          %04lX:%04lX\n",
              (unsigned long)(inst_get32(R, CM_ST_O_NHI_ID) & 0xFFFFUL),
              (unsigned long)(inst_get32(R, CM_ST_O_NHI_ID) >> 16));
    tr_printf(t, "  Connection manager:  %s\n", tr_cm_text(inst_get32(R, CM_ST_O_CM)));
    tr_printf(t, "  Profile:             %lu\n",
              (unsigned long)inst_get32(R, CM_ST_O_PROFILE));
    tr_printf(t, "  Stage:               %s",
              tr_stage_text(inst_get32(R, CM_ST_O_STAGE)));
    if (inst_get32(R, CM_ST_O_STAGE) == CM_ST_STAGE_INERT) {
        tr_printf(t, " (reason %lu)", (unsigned long)inst_get32(R, CM_ST_O_INERT));
    }
    tr_put(t, "\n");
    if ((inst_get32(R, CM_ST_O_FLAGS) & CM_ST_F_HO_UNKNOWN) != 0) {
        /* Record 32 section 12.8.15.12: an ASM4242 board no profile knows,
         * left at XhciCmAsm4242Reads 0. */
        tr_put(t, "  Handover not sent: this board is not recognised. To try "
                  "it, set the\n  Thunderbolt setting for unknown ASM4242 "
                  "boards to yes.\n");
    }
    if ((inst_get32(R, CM_ST_O_FLAGS) & CM_ST_F_HO_NOROUTE) != 0) {
        /* Record 32 section 12.8.15.15: the 32-bit driver's routines come
         * through the xHCI98 USB driver's helper. */
        tr_put(t, "  Handover not sent: this needs the RDC USB driver on "
                  "one of this\n  computer's controllers.\n");
    }
    if ((inst_get32(R, CM_ST_O_FLAGS) & CM_ST_F_HO_EXPIRED) != 0) {
        /* Record 32 section 12.8.15.16: the start's wait ended at its
         * bound. */
        tr_put(t, "  Handover not sent: Windows took too long to start. "
                  "Restart Windows to\n  try again.\n");
    }
    if ((inst_get32(R, CM_ST_O_FLAGS) & CM_ST_F_HO_ECAMOFF) != 0) {
        /* Record 32 section 12.8.15.18: a known board on 2000, XP or XP
         * x64, whose mailbox only ECAM reaches, left at
         * XhciCmAsm4242Reads 0. */
        tr_put(t, "  Handover not sent: on this Windows it needs the "
                  "firmware reads setting\n  set to yes.\n");
    }
    if (tr_ho_same_text(inst_get32(R, CM_ST_O_FLAGS)) != NULL) {
        /* Record 32 section 12.8.11 (task 47.29): tier 3 refused at
         * XhciCmAsm4242Structural 0, on 2000 to 10 only a row under the
         * installer's Advanced settings. */
        tr_put(t, tr_ho_same_text(inst_get32(R, CM_ST_O_FLAGS)));
    }
    if (inst_get32(R, CM_ST_O_SECURITY) != CM_ST_UNKNOWN) {
        tr_printf(t, "  Security level:      %lu\n",
                  (unsigned long)inst_get32(R, CM_ST_O_SECURITY));
    }
    if (inst_get32(R, CM_ST_O_FW_VERSION) != CM_ST_UNKNOWN) {
        tr_printf(t, "  Firmware version:    0x%08lX\n",
                  (unsigned long)inst_get32(R, CM_ST_O_FW_VERSION));
    }
    if (h->HaveQ && h->NAnswered == 1 && !tr_qnet_show(&h->N)) {
        tr_put(t, "  Thunderbolt networking: off\n");
    }
    if (h->HaveQ) {
        /* The embedded record's own generation is stamped only by the
         * registry write; the query carries its own (cm_query.h). */
        tr_printf(t, "  Content generation:  %lu (pass %lu)\n",
                  (unsigned long)h->Q.ContentGen, (unsigned long)h->Q.Pass);
    } else {
        tr_printf(t, "  Record generation:   %lu\n",
                  (unsigned long)inst_get32(R, CM_ST_O_GENERATION));
    }
    ports = inst_get32(R, CM_ST_O_PORT_COUNT);
    for (j = 0; j < ports && j < CM_ST_MAX_PORTS; j++) {
        TR_U32 bdf = inst_get32(R, CM_ST_O_PORTS + 4 * j);
        tr_printf(t, "  Tunnel port %lu:       PCI %02lX:%02lX.%lu%s\n",
                  (unsigned long)(j + 1), (unsigned long)CM_ST_BDF_BUS(bdf),
                  (unsigned long)CM_ST_BDF_DEV(bdf), (unsigned long)CM_ST_BDF_FN(bdf),
                  (inst_get32(R, CM_ST_O_PORT_ACTIVE) & (1UL << j)) ? ", active" : "");
    }
    details_devnode(t, h->Node, h->HaveQ && h->Q.Version != CM_Q_VERSION_1,
                    h->Q.Version == CM_Q_VERSION_1 ? 0 : h->Q.RmDriver);
}

/* The upstream side of router r's link (record 25 section 17 item 2):
 * the host's class by the NHI's profile, and each router between found
 * by route, its depth from the route (the software connection manager's
 * entries behind a router carry depth 0 in their place). */
static int router_up(int k, int r)
{
    const unsigned char *e = router_entry(k, r);
    const unsigned char *p;
    TR_U32 depth;
    TR_U32 lo;
    TR_U32 hi;
    TR_U32 tbt3 = 0;
    TR_U32 usb4 = 0;
    TR_U32 profile;
    TR_U32 d;
    int host;
    int up;
    int i;

    if (e == NULL) {
        return TR_UP_UNKNOWN;
    }
    profile = inst_get32(nhi[k].R, CM_ST_O_PROFILE);
    if (profile == 0) {
        /* 98 SE and ME: the driver started before it read the NHI's ids. */
        profile = tr_profile_of_nhi(inst_get32(nhi[k].R, CM_ST_O_NHI_ID));
    }
    host = tr_up_of_profile(profile);
    lo = inst_get32(e, CM_ST_E_ROUTE_LO);
    hi = inst_get32(e, CM_ST_E_ROUTE_HI);
    if (lo == CM_ST_UNKNOWN && hi == CM_ST_UNKNOWN) {
        depth = (inst_get32(e, CM_ST_E_PLACE) >> 8) & 0xFFUL;
        return tr_up_of_path(host, depth == 1 ? 0 : 1, 0, 0);
    }
    depth = tr_route_depth(lo, hi);
    if (depth == 0) {
        return TR_UP_UNKNOWN;
    }
    for (d = depth; tr_route_parent(d, lo, hi, &lo, &hi); d--) {
        for (i = 0; (p = router_entry(k, i)) != NULL; i++) {
            if (inst_get32(p, CM_ST_E_ROUTE_LO) == lo &&
                inst_get32(p, CM_ST_E_ROUTE_HI) == hi) {
                up = tr_up_of_gen(inst_get32(p, CM_ST_E_GEN));
                if (up == TR_UP_TBT3) {
                    tbt3++;
                } else if (up == TR_UP_USB4) {
                    usb4++;
                }
                break;
            }
        }
    }
    return tr_up_of_path(host, depth - 1, tbt3, usb4);
}

static void details_router(TR_TEXT *t, int k, int r)
{
    const NHI *h;
    const unsigned char *e = router_entry(k, r);
    TR_U32 kind;
    TR_U32 place;
    TR_U32 ids;
    TR_U32 tun;
    TR_U32 bridge;
    TR_EXT x;
    int haveX;
    char name[TR_NAME_CHARS];
    char gen[64];
    char link[96];
    int up;
    int i;

    if (e == NULL) {
        tr_put(t, "This device is no longer in the list; press F5.\n");
        return;
    }
    h = &nhi[k];
    kind = inst_get32(e, CM_ST_E_KIND);
    place = inst_get32(e, CM_ST_E_PLACE);
    ids = inst_get32(e, CM_ST_E_IDS);
    tun = inst_get32(e, CM_ST_E_TUNNELS);
    bridge = inst_get32(e, CM_ST_E_BRIDGE);
    haveX = h->HaveQ && tr_query_ext(&h->Q, (TR_U32)r, &x);
    tr_router_name(e, name, sizeof(name));
    up = router_up(k, r);
    tr_gen_link_text(inst_get32(e, CM_ST_E_GEN), up, gen, sizeof(gen));
    /* A USB4 router running as Thunderbolt 3 has its link worded as a
     * Thunderbolt 3 router's (section 17 item 4). */
    tr_link_text_gen(tr_runs_as_tbt3(inst_get32(e, CM_ST_E_GEN), up)
                         ? CM_ST_GEN_TBT3 : inst_get32(e, CM_ST_E_GEN),
                     kind, inst_get32(e, CM_ST_E_LANES), haveX ? &x : NULL,
                     link, sizeof(link));
    tr_printf(t, "Thunderbolt / USB4 device\n");
    tr_printf(t, "\001  Name:          %s\n", name);
    tr_printf(t, "  Kind:          %s\n",
              kind == CM_ST_KIND_ICM ? "announced by the controller's firmware"
              : kind == CM_ST_KIND_USB4_PORT ? "router on a host USB4 port"
                                             : "router behind another router");
    tr_printf(t, "  Generation:    %s\n", gen);
    tr_printf(t, "  Position:      %s %lu, depth %lu\n",
              kind == CM_ST_KIND_ICM ? "link" : "port",
              (unsigned long)(place & 0xFFUL), (unsigned long)((place >> 8) & 0xFFUL));
    tr_printf(t, "  Route:         %08lX%08lX\n",
              (unsigned long)inst_get32(e, CM_ST_E_ROUTE_HI),
              (unsigned long)inst_get32(e, CM_ST_E_ROUTE_LO));
    if (ids != CM_ST_UNKNOWN) {
        tr_printf(t, "  IDs:           %04lX:%04lX\n", (unsigned long)(ids & 0xFFFFUL),
                  (unsigned long)(ids >> 16));
    } else if (haveX && x.Ids != 0) {
        tr_printf(t, "  IDs:           %04lX:%04lX\n", (unsigned long)(x.Ids & 0xFFFFUL),
                  (unsigned long)(x.Ids >> 16));
    }
    if (inst_get32(e, CM_ST_E_SHORT_ID) != CM_ST_UNKNOWN) {
        tr_printf(t, "  UUID ends:     %04lX\n",
                  (unsigned long)inst_get32(e, CM_ST_E_SHORT_ID));
    }
    tr_printf(t, "  Approval:      %s\n", tr_appr_text(inst_get32(e, CM_ST_E_APPROVAL)));
    tr_printf(t, "  Link:          %s\n", link);
    if (haveX && x.LinkState != CM_Q_UNKNOWN) {
        tr_printf(t, "  Link state:    %lu (as read)\n", (unsigned long)x.LinkState);
    }
    tr_printf(t, "  Tunnels:       PCIe %s, USB3 %s, DisplayPort %s\n",
              tr_tun_text(tun), tr_tun_text(tun >> 4), tr_tun_text(tun >> 8));
    if (bridge != CM_ST_UNKNOWN) {
        tr_printf(t, "  Tunnel port:   PCI %02lX:%02lX.%lu\n",
                  (unsigned long)CM_ST_BDF_BUS(bridge),
                  (unsigned long)CM_ST_BDF_DEV(bridge),
                  (unsigned long)CM_ST_BDF_FN(bridge));
        for (i = 0; i < gw.Count; i++) {
            if (gw.N[i].PortNhi == k && port_bdf(&gw, nhi, i) == bridge) {
                int c;
                for (c = i + 1; c < gw.Count; c++) {
                    if (gw.N[c].Parent == i) {
                        details_unit(t, c);
                    }
                }
            }
        }
    }
}

static void details_hubnode(TR_TEXT *t, const unsigned char *ni)
{
    tr_printf(t, "  Power:         %s\n", ni[75] ? "bus-powered" : "self-powered");
    tr_dec_hub(t, ni + 4, 71);
}

static void details_uport(TR_TEXT *t, int i, int fetch)
{
    UPORT *p = &up[i];
    const UCTRL *c = &uc[p->Ctrl];
    int speed;
    unsigned int ma;
    int self;

    tr_printf(t, "\001USB port %s on %s\n", p->Path,
              c->Dn >= 0 ? dn_name(&gw.N[c->Dn]) : "a USB host controller");
    if (!p->HaveConn) {
        tr_put(t, "  The hub did not report this port.\n");
        return;
    }
    tr_printf(t, "  Connection:    %s\n", tr_conn_status_text(p->Conn.Status));
    {
        /* Task 49.43: a held root port's note; with no hold shown (none
         * known, or none there: task 50.7), the general advice at a port
         * that failed enumeration. */
        int hold = p->ParentUp < 0 ? hold_root(p->Ctrl, p->Conn.Port) : -1;
        if (hold > 0 && tr_hold_note(hold) != NULL) {
            details_note(t, tr_hold_note(hold));
        } else if ((hold < 0 || hold == TR_HOLD_NONE) && c->Ours &&
                   p->Conn.Status == TR_CS_FAILED) {
            details_note(t, tr_hold_fallback);
        }
    }
    if (p->Conn.Status != TR_CS_CONNECTED) {
        return;
    }
    if (fetch) {
        usb_fetch(p);
    }
    speed = uport_speed(p);
    tr_printf(t, "  Speed:         %s%s\n", tr_speed_name(speed),
              p->Ex ? "" : " (from the original connection request)");
    tr_speed_declare_text(t, speed, p->HaveV2, p->V2Proto, p->V2Flags,
                          p->Bos, p->BosN);
    {
        TR_FAST f;
        if (fast_port(i, &f, 0)) {
            char name[160];
            char port[TR_NAME_CHARS + 96];
            char hub[200];
            TR_TEXT e;
            char eb[1024];
            fast_name(i, name, sizeof(name));
            tr_sprintf(port, sizeof(port), "Port %s of %s", p->Path,
                       c->Dn >= 0 ? dn_name(&gw.N[c->Dn]) : "a USB host controller");
            if (p->ParentUp >= 0) {
                fast_name(p->ParentUp, hub, sizeof(hub));
            }
            tr_text_init(&e, eb, sizeof(eb));
            tr_fast_entry(&e, name, fast_vid(p), fast_pid(p), port,
                          p->ParentUp >= 0 ? hub : NULL, &f, label_lead);
            tr_put(t, "  Can run faster:\n");
            tr_put(t, "  ");
            {
                /* The entry's lines, each indented two more. */
                const char *s = eb;
                char line[2];
                line[1] = '\0';
                for (; *s != '\0'; s++) {
                    if (*s == '\r') {
                        continue;
                    }
                    line[0] = *s;
                    tr_put(t, line);
                    if (*s == '\n' && s[1] != '\0') {
                        tr_put(t, "  ");
                    }
                }
            }
        }
    }
    {
        /* Item 10's note: SuperSpeedPlus declared, not to be had here. */
        TR_FAST_IN fin;
        const char *why;
        fast_in(i, &fin, 0);
        why = tr_fast_note(&fin);
        if (why != NULL) {
            tr_printf(t, "  Note:          This device can run at "
                         "SuperSpeedPlus.\n                 %s\n", why);
        }
    }
    tr_printf(t, "  Address:       %u\n", p->Conn.Address);
    tr_printf(t, "  VID:PID:       %04X:%04X\n",
              (unsigned int)p->Conn.Dev[8] | ((unsigned int)p->Conn.Dev[9] << 8),
              (unsigned int)p->Conn.Dev[10] | ((unsigned int)p->Conn.Dev[11] << 8));
    tr_printf(t, "  Class:         0x%02X (%s)\n", (unsigned int)p->Conn.Dev[4],
              tr_class_name(p->Conn.Dev[4]));
    if (c->Ours) {
        /* The storage transport the bus chose (record 25 section 19). */
        TR_XPORT xr;
        char xt[200];
        const char *svc;
        int unrun;
        int got = uport_xport(p, &xr);
        if (got < 0 && uport_is_storage(p)) {
            tr_put(t, "  Transport:     not reported by this rdcuxhci.sys\n");
        } else if (got > 0) {
            tr_xport_text(&xr, xt, sizeof(xt));
            tr_printf(t, "  Transport:     %s\n", xt);
            if (xr.Why == TR_XPORT_WHY_NO_STREAMS) {
                details_note(t, tr_xport_none_note);
            }
            svc = uport_xport_service(p, &xr);
            if (tr_xport_stale(&xr, svc)) {
                tr_printf(t, "  Note:          Windows bound this drive to %s, not to "
                             "the UAS driver: most\n"
                             "                 likely its Device Manager entry was "
                             "first installed while the\n"
                             "                 drive was offered as Bulk-Only, and "
                             "Windows keeps that driver\n"
                             "                 for it. To run it as UAS, uninstall "
                             "the entry in Device\n"
                             "                 Manager, then unplug the drive and "
                             "plug it in again.\n", svc);
            }
            unrun = tr_xport_unrunnable(&xr, svc);
            if (unrun == TR_XPORT_UNRUN_GATE) {
                tr_printf(t, "  Note:          Windows bound this drive to %s, the UAS "
                             "driver, but\n"
                             "                 this controller cannot stream at "
                             "SuperSpeed, so the UAS\n"
                             "                 driver cannot start the drive here "
                             "(Code 10).\n"
                             "                 RdcUsbBulkOnlyOwnId is 0, so the drive "
                             "has one Device Manager\n"
                             "                 entry on every controller. Set it to "
                             "1 (the default) and\n"
                             "                 plug the drive in again: it then gets "
                             "an entry of its own\n"
                             "                 here, which Windows' Bulk-Only driver "
                             "runs.\n", svc);
            } else if (unrun == TR_XPORT_UNRUN_OLD) {
                tr_printf(t, "  Note:          Windows bound this drive to %s, the UAS "
                             "driver, but\n"
                             "                 this controller cannot stream at "
                             "SuperSpeed, so the UAS\n"
                             "                 driver cannot start the drive here "
                             "(Code 10). Its Device\n"
                             "                 Manager entry was most likely "
                             "installed on a controller\n"
                             "                 that streams, and Windows keeps "
                             "that driver for it on every\n"
                             "                 controller. To use the drive here, "
                             "uninstall the entry in\n"
                             "                 Device Manager, then unplug the "
                             "drive and plug it in again:\n"
                             "                 Windows' Bulk-Only driver then runs "
                             "it on every controller.\n", svc);
            }
        }
    }
    if (p->HaveStr[0]) {
        tr_printf(t, "\001  Manufacturer:  %s\n", p->Str[0]);
    }
    if (p->HaveStr[1]) {
        tr_printf(t, "\001  Product:       %s\n", p->Str[1]);
    }
    if (p->HaveStr[2]) {
        tr_printf(t, "\001  Serial number: %s\n", p->Str[2]);
    }
    if (p->DescBusy) {
        tr_put(t, "  Some descriptors were not read because the controller was busy. "
                  "Press F5 to read them again.\n");
    } else if (!p->Fetched) {
        tr_put(t, "  (strings, configuration and BOS: View > Descriptors "
                  "reads them)\n");
    }
    tr_printf(t, "  Configuration: %u\n", p->Conn.Config);
    if (p->Cfg != NULL && tr_config_power(p->Cfg, p->CfgN, speed, &ma, &self)) {
        tr_printf(t, "  MaxPower:      %u mA (%s)\n", ma,
                  self ? "self-powered" : "bus-powered");
    }
    tr_printf(t, "  Open pipes:    %lu\n", (unsigned long)p->Conn.OpenPipes);
    tr_printf(t, "\001  Driver key:    %s\n",
              p->DrvKey[0] ? p->DrvKey : "(not reported)");
    if (p->Conn.IsHub) {
        tr_printf(t, "\001  Hub:           %s\n",
                  p->HubName[0] ? p->HubName : "(no name)");
        if (p->HaveHubNode) {
            details_hubnode(t, p->HubNode);
        }
    }
    if (p->Dn >= 0) {
        int d = p->Dn;
        details_eject(t, tr_eject_target(d, usb_port_device(d), usb_listed(d),
                                         gw.N[d].UsbOf, gw.N[d].UnitOf));
    }
    details_devnode(t, p->Dn, 0, 0);
    if ((viewFlags & TR_V_DESC) || reportMode) {
        int k;
        tr_put(t, "\n");
        tr_dec_device(t, p->Conn.Dev, 18);
        if (p->Cfg != NULL) {
            tr_dec_config(t, p->Cfg, p->CfgN);
        }
        if (p->Bos != NULL) {
            tr_dec_bos(t, p->Bos, p->BosN);
        }
        for (k = 0; k < 3; k++) {
            if (p->StrN[k] != 0) {
                tr_printf(t, "String descriptor %u (%s)\n",
                          (unsigned int)p->Conn.Dev[14 + k],
                          k == 0 ? "manufacturer" : k == 1 ? "product"
                                                         : "serial number");
                tr_printf(t, "\001  \"%s\"\n",
                          p->HaveStr[k] ? p->Str[k] : "(malformed)");
                tr_hex(t, p->StrRaw[k], p->StrN[k], 2);
            }
        }
        for (k = 0; k < p->Conn.PipeCount; k++) {
            tr_printf(t, "Open pipe: endpoint 0x%02X\n", (unsigned int)p->Conn.Pipe[k][2]);
        }
    }
}

/* ======================================================================== */
/* Driver logs (record 25 sections 3.5, 4.5 and 4.6)                         */
/* ======================================================================== */

/* The "Driver log" node, the first child of an xhci98 controller or an
 * NHI. A refresh reads nothing for it; selecting it, Save Report and
 * /report read the log (details_log). */
static void log_node_add(int parentT, int which, int index, const char *id)
{
    char key[280];

    tr_key(key, sizeof(key),
           which == LOG_CM ? "LC" : which == LOG_EHCI ? "LE" : "LH", id, NULL);
    add_tnode(parentT, K_LOG, index, which, 0, -1,
              which == LOG_CM     ? "Driver log (rdcucm)"
              : which == LOG_EHCI ? "Driver log (rdcuehci)"
                                  : "Driver log (rdcuxhci)",
              key);
}

/* One window of xhci98's door into w (tr_log.h); TR_SW_BAD with *err set
 * where the call itself failed. */
static int log_window(HANDLE h, unsigned char *b, TR_U32 region,
                      TR_U32 offset, TR_SNAPW *w, DWORD *err)
{
    DWORD got = 0;

    *err = 0;
    tr_snap_request(b, region, offset);
    if (!DeviceIoControl(h, TR_SNAP_IOCTL, b, TR_SNAP_BUFFER_BYTES, b,
                         TR_SNAP_BUFFER_BYTES, &got, NULL)) {
        *err = GetLastError();
        memset(w, 0, sizeof(*w));
        return TR_SW_BAD;
    }
    if (got > TR_SNAP_BUFFER_BYTES) {
        got = 0;
    }
    return tr_snap_window(b, got, w);
}

/* Task 49.43: controller c's holds, read as the snapshot engine reads the
 * tolerance (tr_snap.c print_tol): the HCD region's first window for the
 * map, then the extension's windows holding the locations' hold bytes, at
 * most five windows in all. The same requests, read only; the door copies
 * memory and reads no register of a controller that is not in D0. Returns
 * the milliseconds it took. */
typedef struct _HOLDRES {
    int State;                  /* UCTRL.HoldState's values                */
    DWORD At;                   /* GetTickCount when the reading returned  */
    TR_U32 Epoch;               /* holdEpoch when the reading began        */
    TR_TOLMAP Map;
    unsigned char Hold[2 * TR_TOL_MAX_LOCS];
} HOLDRES;

/* The reading itself, for the controller opened as `path`, into the
 * caller's TR_SNAP_BUFFER_BYTES buffer b (NULL: nothing read). Any thread:
 * it touches no global and makes no C runtime heap call, because the x86
 * build's runtime is the single-threaded one, whose heap is not
 * serialized. */
static void hold_read_path(const char *path, unsigned char *b, HOLDRES *u)
{
    unsigned char hcd[128];
    TR_U32 hcdN;
    TR_SNAPW w;
    TR_TOLMAP m;
    TR_U32 locs;
    TR_U32 i;
    TR_U32 at;
    DWORD err;
    HANDLE h;
    int windows = 0;
    int got;

    u->State = -1;
    memset(u->Hold, 0xFF, sizeof(u->Hold));
    h = b != NULL ? open_device(path) : INVALID_HANDLE_VALUE;
    if (h == INVALID_HANDLE_VALUE) {
        goto done;
    }
    /* Task 50.7: the holds request first, answered at every logging level
     * from 3.6.0.0's driver; an older driver refuses it, and the windows
     * below are read as before. */
    {
        DWORD hgot = 0;
        if (DeviceIoControl(h, XHH_IOCTL, NULL, 0, b, XHH_MAX_BYTES, &hgot,
                            NULL) &&
            tr_xhh_parse(b, hgot, &m, u->Hold, sizeof(u->Hold)) == 1) {
            u->Map = m;
            u->State = 1;
            goto done;
        }
    }
    if (log_window(h, b, TR_SNAP_REGION_HCD, 0, &w, &err) != TR_SW_OK ||
        w.Region != TR_SNAP_REGION_HCD || w.Offset != 0 ||
        (w.Status & (TR_SNAP_S_BAD_REQUEST | TR_SNAP_S_BAD_EXTENSION |
                     TR_SNAP_S_BAD_REGION)) != 0) {
        goto done;
    }
    hcdN = w.PayloadBytes < sizeof(hcd) ? w.PayloadBytes : sizeof(hcd);
    memcpy(hcd, w.Payload, hcdN);
    /* Where the block is, then checked against the extension's size. */
    if (hcdN < 36) {
        goto done;
    }
    at = inst_get32(hcd, 32);
    if (log_window(h, b, TR_SNAP_REGION_EXT, at, &w, &err) != TR_SW_OK ||
        !tr_tol_map(hcd, hcdN, w.RegionBytes, &m)) {
        goto done;
    }
    windows = 1;
    locs = m.RootLocs + m.HubLocs;
    if (locs > sizeof(u->Hold)) {
        locs = sizeof(u->Hold);
    }
    for (i = 0; i < locs; i++) {
        got = tr_tol_hold(&m, &w, i);
        if (got < 0 && windows < 4) {
            windows++;
            if (log_window(h, b, TR_SNAP_REGION_EXT,
                           tr_tol_hold_offset(&m, i), &w, &err) != TR_SW_OK) {
                goto done;
            }
            got = tr_tol_hold(&m, &w, i);
        }
        if (got < 0) {
            goto done;
        }
        u->Hold[i] = (unsigned char)got;
    }
    u->Map = m;
    u->State = 1;
done:
    if (u->State != 1) {
        memset(u->Hold, 0xFF, sizeof(u->Hold));
    }
    if (h != INVALID_HANDLE_VALUE) {
        CloseHandle(h);
    }
    u->At = GetTickCount();
}

static HOLDRES holdTmp;

/* The name Windows recorded for a device of VID:PID vp (DeviceDesc under
 * Enum\USB\VID_vvvv&PID_pppp\<instance>, read only, both registry
 * layouts), the text after an INF reference's last ';'; "" for none. */
static void rec_name(TR_U32 vp, char *out, size_t cap)
{
    char key[160];
    char sub[128];
    char val[256];
    HKEY h;
    HKEY hi;
    DWORD i;
    DWORD type;
    DWORD n;
    const char *s;
    const char *semi;

    out[0] = '\0';
    if (vp == 0) {
        return;
    }
    tr_sprintf(key, sizeof(key), "%sEnum\\USB\\VID_%04lX&PID_%04lX",
               envNt ? "SYSTEM\\CurrentControlSet\\" : "",
               (unsigned long)(vp >> 16), (unsigned long)(vp & 0xFFFFUL));
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &h) !=
        ERROR_SUCCESS) {
        return;
    }
    for (i = 0; out[0] == '\0'; i++) {
        n = sizeof(sub);
        if (RegEnumKeyExA(h, i, sub, &n, NULL, NULL, NULL, NULL) !=
            ERROR_SUCCESS) {
            break;
        }
        if (RegOpenKeyExA(h, sub, 0, KEY_READ, &hi) != ERROR_SUCCESS) {
            continue;
        }
        n = sizeof(val) - 1;
        if (RegQueryValueExA(hi, "DeviceDesc", NULL, &type, (LPBYTE)val,
                             &n) == ERROR_SUCCESS &&
            type == REG_SZ && n > 0) {
            val[n < sizeof(val) ? n : sizeof(val) - 1] = '\0';
            s = val;
            semi = strrchr(val, ';');
            if (val[0] == '@' && semi != NULL) {
                s = semi + 1;
            }
            tr_copy_lead(out, s, cap, label_lead);
        }
        RegCloseKey(hi);
    }
    RegCloseKey(h);
}

/* Task 50.30 step 1: controller c's recovery status, on the calling
 * thread (the window's refresh). A driver before the request refuses it:
 * the query's header then says only whether the controller is failed. */
static void rec_read(int c)
{
    UCTRL *u = &uc[c];
    unsigned char b[XHR_LIFE_BYTES];
    DWORD got = 0;
    HANDLE h;

    u->RecState = 0;
    u->RecFailed = 0;
    u->RecName[0] = '\0';
    if (!u->Ours) {
        return;
    }
    h = open_device(u->Path);
    if (h == INVALID_HANDLE_VALUE) {
        u->RecState = -1;
        return;
    }
    memset(b, 0, sizeof(b));
    if (DeviceIoControl(h, XHR_IOCTL, NULL, 0, b, sizeof(b), &got, NULL) &&
        tr_xhr_parse(b, got, &u->Rec) == 1) {
        u->RecState = 1;
        if (u->Rec.Records > 0) {
            rec_name(u->Rec.Rec[0][5], u->RecName, sizeof(u->RecName));
        }
    } else {
        memset(b, 0, sizeof(b));
        got = 0;
        if (DeviceIoControl(h, XHQ_IOCTL, NULL, 0, b, XHQ_HDR_BYTES, &got,
                            NULL) &&
            got >= XHQ_HDR_BYTES_V1 &&
            inst_get32(b, XHQ_O_MAGIC) == XHQ_MAGIC) {
            u->RecFailed = (inst_get32(b, XHQ_O_FLAGS) & XHQ_F_FAILED) != 0;
        }
    }
    CloseHandle(h);
}

/* Controller c's holds into its record, on the calling thread (the
 * window's refresh, as its other requests are). */
static void hold_read(int c)
{
    UCTRL *u = &uc[c];
    unsigned char *b;

    u->HoldState = 0;
    if (!u->Ours) {
        return;
    }
    b = (unsigned char *)malloc(TR_SNAP_BUFFER_BYTES);
    hold_read_path(u->Path, b, &holdTmp);
    free(b);
    u->HoldState = holdTmp.State;
    u->HoldMap = holdTmp.Map;
    memcpy(u->Hold, holdTmp.Hold, sizeof(u->Hold));
    rec_read(c);
}

static void hold_read_all(void)
{
    int c;

    for (c = 0; c < ucCount; c++) {
        hold_read(c);
    }
}

/* Root port `port`'s hold on controller c: TR_HOLD_*, or -1 not known. */
static int hold_root(int c, TR_U32 port)
{
    const UCTRL *u = &uc[c];

    if (u->HoldState != 1 || port == 0 || port > u->HoldMap.RootLocs) {
        return -1;
    }
    return u->Hold[port - 1];
}

/* The kinds of hold among controller c's hub locations: bit 1 a powered
 * one, bit 2 an unpowered one. */
static int hold_hub_kinds(int c)
{
    const UCTRL *u = &uc[c];
    TR_U32 i;
    int k = 0;

    if (u->HoldState != 1) {
        return 0;
    }
    for (i = 0; i < u->HoldMap.HubLocs; i++) {
        int h = u->Hold[u->HoldMap.RootLocs + i];
        if (h == TR_HOLD_REENUMS) {
            k |= 1;
        } else if (h == TR_HOLD_REPOWERS || h == TR_HOLD_OC_WAIT) {
            k |= 2;
        }
    }
    return k;
}

/* xhci98's query request (record 13 section 8.12): the answer into a
 * buffer the caller frees. 1 parsed whole; 0 the driver refused the
 * request (older than revision 12: ERROR_INVALID_FUNCTION or
 * ERROR_NOT_SUPPORTED); -1 anything else, *err set where the call failed. */
static int hcd_query(int c, unsigned char **buf, TR_XHQ *x, DWORD *err)
{
    unsigned char *b;
    DWORD got = 0;
    HANDLE h;
    int r = -1;

    *err = 0;
    *buf = NULL;
    b = (unsigned char *)malloc(XHQ_ASK_BYTES);
    h = open_device(uc[c].Path);
    if (b == NULL || h == INVALID_HANDLE_VALUE) {
        *err = h == INVALID_HANDLE_VALUE ? GetLastError() : ERROR_OUTOFMEMORY;
    } else if (DeviceIoControl(h, XHQ_IOCTL, NULL, 0, b, XHQ_ASK_BYTES, &got,
                               NULL) && got <= XHQ_ASK_BYTES) {
        r = tr_xhq_parse(b, got, x) == 1 ? 1 : -1;
    } else {
        *err = GetLastError();
        if (*err == ERROR_INVALID_FUNCTION || *err == ERROR_NOT_SUPPORTED) {
            r = 0;
        }
    }
    if (h != INVALID_HANDLE_VALUE) {
        CloseHandle(h);
    }
    if (r == 1) {
        *buf = b;
    } else {
        free(b);
    }
    return r;
}

/* xhci98's log and counters, read as XHCISNAP reads them (section 4.6):
 * the extension's first window for where the ring is, the HCD region for
 * the counters, the ring's own window. Nothing else of the extension is
 * kept. */
/* Design record 0064, section 9.2: controller c's log export
 * (IOCTL_RDCU_LOGX), asked with the first 64 bytes, then with the size the
 * header gives and room for lines put meanwhile, into a buffer the caller
 * frees (*buf, which x->Img points into). Returns tr_lgx_parse's answer of
 * the last ask, or 0 with *err set where the call itself failed. */
static int lgx_get(int c, unsigned char **buf, TR_LGX *x, DWORD *err)
{
    unsigned char *b = NULL;
    TR_U32 ask = TR_LGX_FIRST_BYTES;
    DWORD got;
    HANDLE h;
    int r = 0;
    int pass;

    *err = 0;
    *buf = NULL;
    memset(x, 0, sizeof(*x));
    h = open_device(uc[c].Path);
    if (h == INVALID_HANDLE_VALUE) {
        *err = GetLastError();
        return 0;
    }
    for (pass = 0; pass < 2; pass++) {
        free(b);
        b = (unsigned char *)malloc(ask);
        if (b == NULL) {
            *err = ERROR_OUTOFMEMORY;
            r = 0;
            break;
        }
        got = 0;
        if (!DeviceIoControl(h, RDCU_LGX_IOCTL, NULL, 0, b, ask, &got, NULL)) {
            *err = GetLastError();
            r = 0;
            break;
        }
        if (got > ask) {
            got = 0;
        }
        r = tr_lgx_parse(b, got, x);
        if (r != -1) {
            break;
        }
        ask = tr_lgx_second_ask(x);
        if (ask == 0) {
            r = 0;
            break;
        }
    }
    CloseHandle(h);
    *buf = b;
    return r;
}

/* What a log export that did not read whole says; the call's error err
 * (0 none) and the parse's answer r. */
static void lgx_failed(TR_TEXT *t, const char *driver, int r, DWORD err)
{
    tr_printf(t, "%s driver log\n", driver);
    if (err == ERROR_INVALID_FUNCTION) {
        tr_printf(t, "  This %s.sys does not serve its log: it is older than "
                     "this tool.\n", driver);
    } else if (err != 0) {
        tr_printf(t, "  The log could not be read (error %lu).\n",
                  (unsigned long)err);
    } else if (r < 0) {
        tr_put(t, "  The log grew while it was read: press F5 to read it "
                  "again.\n");
    } else {
        tr_put(t, "  The driver's answer is not one this tool reads: use the "
                  "RDCUTR32\n  of the same package.\n");
    }
}

static const char *log_ehci_writer_name(int c)
{
    return c >= 0 && uc[c].Dn >= 0 ? dn_name(&gw.N[uc[c].Dn]) : NULL;
}

/* rdcuehci's log (section 9.2) of controller c, whatever its type. The
 * text ring is the driver's, one for all its controllers (question 1636):
 * only one controller's entry shows its lines. A controller whose start
 * failed can still serve the log on 98 SE and ME. The bundle passes the
 * entry that has already written the body, or -1 to try this entry. */
static void log_ehci(TR_TEXT *t, int c, int *sharedAt)
{
    unsigned char *b = NULL;
    TR_LGX x;
    DWORD err;
    int first;
    int r = lgx_get(c, &b, &x, &err);

    if (sharedAt != NULL) {
        const char *name = log_ehci_writer_name(*sharedAt);
        int action = tr_col_shared_log(*sharedAt >= 0, r == 1);
        if (r == 1) {
            /* An export cut by the driver's limit leaves the next door eligible. */
            if (tr_lgx_text(t, &x, "rdcuehci", action == TR_COL_LOG_BODY, name)) {
                *sharedAt = c;
            }
        } else {
            lgx_failed(t, "rdcuehci", r, err);
            if (action == TR_COL_LOG_REFERENCE) {
                tr_lgx_shared_text(t, name);
            }
        }
        free(b);
        return;
    }
    for (first = 0; first < c; first++) {
        if (uc[first].Drv == TR_DRV_EHCI ||
            (uc[first].Down && uc[first].DownDrv == TR_DRV_EHCI &&
             uc[first].Path[0] != '\0')) {
            break;
        }
    }
    if (r == 1) {
        tr_lgx_text(t, &x, "rdcuehci", first >= c,
                    first < c ? log_ehci_writer_name(first) : NULL);
    } else {
        lgx_failed(t, "rdcuehci", r, err);
    }
    free(b);
}

static void log_hcd(TR_TEXT *t, int c)
{
    unsigned char *b;
    unsigned char *img;
    TR_SNAPW w;
    TR_SNAPW x;
    TR_XHQ q;
    TR_LGX lx;
    TR_U32 ringAt;
    TR_U32 off = 0;
    TR_U32 total = 0;
    int whole = 0;
    int r;
    DWORD err;
    HANDLE h;

    /* Design record 0064, section 9.2: the log export first (question
     * 1635); a driver before it, or a core that gives no part, is read as
     * before. */
    r = lgx_get(c, &b, &lx, &err);
    if (r == 1) {
        tr_lgx_text(t, &lx, "rdcuxhci", 1, NULL);
        free(b);
        return;
    }
    free(b);
    if (err != ERROR_INVALID_FUNCTION && err != ERROR_NOT_SUPPORTED) {
        lgx_failed(t, "rdcuxhci", r, err);
        return;
    }
    /* Since revision 12 the query request first; the door for a driver
     * from before it. */
    r = hcd_query(c, &b, &q, &err);
    if (r == 1) {
        tr_xhq_log_text(t, &q, envNt);
        free(b);
        return;
    }
    if (r < 0 && err != 0 && err != ERROR_INVALID_FUNCTION) {
        tr_printf(t, "RDC USB driver log\n  The driver did not answer (error "
                     "%lu).\n", (unsigned long)err);
        return;
    }
    b = (unsigned char *)malloc(TR_SNAP_BUFFER_BYTES);
    img = (unsigned char *)malloc(TR_SNAP_HCD_MAX_BYTES);
    h = open_device(uc[c].Path);
    if (b == NULL || img == NULL || h == INVALID_HANDLE_VALUE) {
        tr_printf(t, "RDC USB driver log\n  The controller could not be "
                     "opened (error %lu).\n",
                  (unsigned long)(h == INVALID_HANDLE_VALUE ? GetLastError()
                                                            : ERROR_OUTOFMEMORY));
        goto done;
    }
    r = log_window(h, b, TR_SNAP_REGION_EXT, 0, &w, &err);
    if (r == TR_SW_OFF) {
        tr_hcd_off_text(t, envNt);
        goto done;
    }
    if (r != TR_SW_OK || (w.Status & (TR_SNAP_S_BAD_REQUEST |
                                      TR_SNAP_S_BAD_EXTENSION)) != 0) {
        tr_put(t, "RDC USB driver log\n");
        if (err != 0) {
            tr_printf(t, "  The driver did not answer (error %lu).\n",
                      (unsigned long)err);
        } else if (r == TR_SW_REFUSED) {
            tr_printf(t, "  The driver refused the request (status %lu).\n",
                      (unsigned long)w.UuStatus);
        } else {
            tr_put(t, "  The driver's answer is not one this tool reads: "
                      "use the RDCUTR32\n  of the same package.\n");
        }
        goto done;
    }
    tr_hcd_head_text(t, &w, envNt);
    ringAt = w.RingOffset;
    for (;;) {
        r = log_window(h, b, TR_SNAP_REGION_HCD, off, &x, &err);
        if (r != TR_SW_OK || (x.Status & (TR_SNAP_S_BAD_REQUEST |
                                          TR_SNAP_S_BAD_EXTENSION |
                                          TR_SNAP_S_BAD_REGION |
                                          TR_SNAP_S_PAST_END)) != 0 ||
            x.Region != TR_SNAP_REGION_HCD || x.Offset != off ||
            x.PayloadBytes > TR_SNAP_HCD_MAX_BYTES - total) {
            break;
        }
        memcpy(img + total, x.Payload, x.PayloadBytes);
        total += x.PayloadBytes;
        off += x.PayloadBytes;
        if ((x.Status & TR_SNAP_S_TRUNCATED) == 0) {
            whole = 1;
            break;
        }
        if (x.PayloadBytes == 0) {
            break;
        }
    }
    tr_hcd_counters_text(t, whole ? img : NULL, whole ? total : 0);
    if (w.VerbosityApplied >= 2 && w.VerbosityApplied <= 4) {
        r = log_window(h, b, TR_SNAP_REGION_EXT, ringAt, &x, &err);
        r = r == TR_SW_OK ? tr_hcd_ring_text(t, &x, ringAt) : TR_RING_BAD;
        if (r == TR_RING_BAD) {
            tr_put(t, "\n  The log could not be read whole: press F5 to "
                      "try again.\n");
        } else if (r == TR_RING_OFF) {
            tr_put(t, "\n  The log's level changed while it was read: "
                      "press F5.\n");
        }
    }
done:
    if (h != INVALID_HANDLE_VALUE) {
        CloseHandle(h);
    }
    free(img);
    free(b);
}

/* xhcicm's log answer for NHI k into a buffer the caller frees (*buf,
 * NULL where it could not be allocated): tr_qlog_parse's result, 0 with
 * *err where the call itself failed. The query must have answered. */
static int cm_log_get(int k, unsigned char **buf, TR_QLOG *l, DWORD *err)
{
    unsigned char *b;
    DWORD got = 0;
    HANDLE h;
    int r = 0;

    *err = 0;
    b = (unsigned char *)malloc(CM_QL_ASK_BYTES);
    h = open_device(nhi[k].QName);
    if (b != NULL && h != INVALID_HANDLE_VALUE) {
        if (DeviceIoControl(h, CM_QL_IOCTL, NULL, 0, b, CM_QL_ASK_BYTES, &got,
                            NULL) && got <= CM_QL_ASK_BYTES) {
            r = tr_qlog_parse(b, got, l);
        } else {
            *err = GetLastError();
        }
    } else {
        *err = h == INVALID_HANDLE_VALUE ? GetLastError() : ERROR_OUTOFMEMORY;
    }
    if (h != INVALID_HANDLE_VALUE) {
        CloseHandle(h);
    }
    *buf = b;
    return r;
}

/* xhcicm's log (section 4.5), asked of the query device the tree's
 * answer came from, kept only for that answer's start. */
static void log_cm(TR_TEXT *t, int k)
{
    const NHI *n = &nhi[k];
    char path[300];
    unsigned char *b;
    DWORD err = 0;
    TR_QLOG l;
    int r = 0;

    if (!n->HaveQ) {
        tr_printf(t, "rdcucm driver log\n  The log cannot be read: %s.\n",
                  n->Why[0] ? n->Why : "the driver did not answer");
        return;
    }
    r = cm_log_get(k, &b, &l, &err);
    if (r == 1 && (l.EpochLo != n->Q.EpochLo || l.EpochHi != n->Q.EpochHi)) {
        tr_put(t, "rdcucm driver log\n  The controller has restarted since "
                  "the tree was read: press F5.\n");
    } else if (r == 1) {
        driver_key_path(&gw.N[n->Node], path, sizeof(path));
        tr_qlog_text(t, &l, gw.N[n->Node].Driver[0] ? path : NULL, envNt);
    } else if (err == ERROR_INVALID_FUNCTION || err == ERROR_NOT_SUPPORTED) {
        tr_put(t, "rdcucm driver log\n  This rdcucm.sys does not serve its "
                  "log: it is older than this tool.\n");
    } else if (err != 0) {
        tr_printf(t, "rdcucm driver log\n  The log could not be read "
                     "(error %lu).\n", (unsigned long)err);
    } else {
        tr_put(t, "rdcucm driver log\n  The driver's answer is not one this "
                  "tool reads.\n");
    }
    free(b);
}

/* Design record 0261: controller c's start-failure record, read from its
 * driver key (it is there whether or not the driver's device is): 1 and
 * *s filled when there is one this tool reads. */
static int sfr_read_dn(int dn, TR_SFR *s);

static int rdc_hc_driver(const DNODE *d)
{
    return tr_eq(d->Service, "rdcuxhci") ? TR_DRV_XHCI
         : tr_eq(d->Service, "rdcuehci") ? TR_DRV_EHCI : TR_DRV_OTHER;
}

static int sfr_read(int c, TR_SFR *s)
{
    if (c < 0 || c >= ucCount) {
        memset(s, 0, sizeof(*s));
        return 0;
    }
    return sfr_read_dn(uc[c].Dn, s);
}

/* The same, for device node dn of the walk (design record 0262). */
static int sfr_read_dn(int dn, TR_SFR *s)
{
    char path[300];
    /* The parser accepts extended records given their full length. */
    unsigned char b[1024];
    DWORD type = 0;
    DWORD n = sizeof(b);
    HKEY key;
    LONG r;

    memset(s, 0, sizeof(*s));
    if (dn < 0 || dn >= gw.Count || gw.N[dn].Driver[0] == '\0' ||
        rdc_hc_driver(&gw.N[dn]) == TR_DRV_OTHER) {
        return 0;
    }
    driver_key_path(&gw.N[dn], path, sizeof(path));
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &key) != ERROR_SUCCESS) {
        return 0;
    }
    r = RegQueryValueExA(key, "RdcUsbStartFailure", NULL, &type, b, &n);
    RegCloseKey(key);
    if (r != ERROR_SUCCESS || type != REG_BINARY || n > sizeof(b)) {
        return 0;
    }
    return tr_sfr_parse(b, (size_t)n, s);
}

static const char sfrEarlier[] = "  This record may be from an earlier start.\n";

/* The Driver log item of a controller that is not started (design record
 * 0261): its start-failure record, then the log where its door still
 * serves it (98 SE and ME after a failed start), else why there is none. */
static void log_down(TR_TEXT *t, int c, int *sharedAt)
{
    const char *driver = uc[c].DownDrv == TR_DRV_XHCI ? "rdcuxhci" : "rdcuehci";
    unsigned char *b;
    TR_SFR s;
    TR_LGX x;
    DWORD err;
    int r;
    int dn = uc[c].Dn;
    int disabled = dn >= 0 && dn < gw.Count && gw.N[dn].HasStatus &&
                   gw.N[dn].Problem == TR_COL_PROBLEM_DISABLED;

    if (disabled) {
        tr_put(t, "This controller is disabled (Code 22).\n");
    } else {
        tr_printf(t, "%s has not started this controller.\n", driver);
    }
    if (sfr_read(c, &s)) {
        tr_sfr_text(t, &s);
        tr_put(t, sfrEarlier);
    } else if (!disabled) {
        tr_put(t, "  Start failure: not recorded (a driver from before the "
                  "record, or no start\n                 reached the driver).\n");
    }
    tr_put(t, "\n");
    if (uc[c].Path[0] != '\0') {
        if (uc[c].DownDrv == TR_DRV_EHCI) {
            log_ehci(t, c, sharedAt);
            return;
        }
        r = lgx_get(c, &b, &x, &err);
        if (r == 1) {
            tr_lgx_text(t, &x, driver, 1, NULL);
        } else {
            lgx_failed(t, driver, r, err);
        }
        free(b);
        return;
    }
    tr_printf(t, "%s driver log\n", driver);
    if (disabled) {
        tr_put(t, "  The log cannot be read while the controller is disabled.\n");
    } else if (envNt && envMajor < 5) {
        tr_put(t, "  The log cannot be read while the controller is not started: "
                  "the rdc-winwdm host removes the device from a controller "
                  "whose start failed.\n");
    } else if (envNt) {
        tr_put(t, "  The log cannot be read while the controller is not started: on "
                  "Windows 2000\n  and later, Windows removes the driver from a "
                  "controller whose start failed.\n");
    } else {
        tr_put(t, "  No door was found for this controller (an older driver,\n"
                  "  or it did not make its names).\n");
    }
    if (!disabled) {
        tr_put(t, "  The record above is kept in the controller's driver key.\n");
    }
    if (uc[c].DownDrv == TR_DRV_EHCI && sharedAt != NULL && *sharedAt >= 0) {
        tr_lgx_shared_text(t, log_ehci_writer_name(*sharedAt));
    }
}

static void details_log(TR_TEXT *t, int index, int which, int *sharedAt)
{
    if (collectMode && which != LOG_CM) {
        /* The report (design record 0262, section 2):
         * logs for matched nodes are in its controllers part, read once. */
        tr_printf(t, "\001%s\n\n", uc[index].Dn >= 0 ? dn_name(&gw.N[uc[index].Dn])
                                                    : "USB host controller");
        tr_put(t, uc[index].Dn >= 0
                  ? "The driver log is in the USB host controllers part above.\n"
                  : "The driver log is not in the USB host controllers part above.\n");
        return;
    }
    if (which != LOG_CM && uc[index].Down) {
        tr_printf(t, "\001%s\n\n", uc[index].Dn >= 0 ? dn_name(&gw.N[uc[index].Dn])
                                                    : "USB host controller");
        log_down(t, index, sharedAt);
        return;
    }
    if (which == LOG_CM) {
        tr_printf(t, "\001%s\n\n", dn_name(&gw.N[nhi[index].Node]));
        log_cm(t, index);
    } else if (which == LOG_EHCI) {
        tr_printf(t, "\001%s (%s)\n\n",
                  uc[index].Dn >= 0 ? dn_name(&gw.N[uc[index].Dn])
                                    : "USB host controller",
                  uc[index].Hcd[0] ? uc[index].Hcd : uc[index].Path);
        log_ehci(t, index, sharedAt);
    } else {
        tr_printf(t, "\001%s (%s)\n\n",
                  uc[index].Dn >= 0 ? dn_name(&gw.N[uc[index].Dn])
                                    : "USB host controller",
                  uc[index].Hcd[0] ? uc[index].Hcd : uc[index].Path);
        log_hcd(t, index);
    }
}

/* ======================================================================== */
/* Thunderbolt networking (record 35 section 17, task 48.18)                 */
/* ======================================================================== */

/* The node, and one child a link, under NHI k when its answer at this
 * refresh has networking on or a link listed; labelled with the state. */
static void net_node_add(int parentT, int k, const char *id)
{
    const NHI *h = &nhi[k];
    char label[200];
    char key[280];
    char sub[16];
    int t;
    int i;

    if (!h->HaveQ || h->NAnswered != 1 || !tr_qnet_show(&h->N)) {
        return;
    }
    tr_qnet_label(&h->N, label, sizeof(label));
    tr_key(key, sizeof(key), "TN", id, NULL);
    t = add_tnode(parentT, K_NET, k, -1, 0, -1, label, key);
    if (t < 0) {
        return;
    }
    for (i = 0; i < h->N.LinkCount; i++) {
        tr_qnet_link_label(&h->N, i, label, sizeof(label));
        tr_sprintf(sub, sizeof(sub), "%d", i);
        tr_key(key, sizeof(key), "TL", id, sub);
        add_tnode(t, K_NET, k, i, 0, -1, label, key);
    }
}

/* Read again when shown (as the PCI answer is), for the start the tree's
 * answer came from; the IP address asked of Windows by the MAC. */
static void details_net(TR_TEXT *t, int k, int link)
{
    const NHI *n = &nhi[k];
    unsigned char *b = NULL;
    unsigned long err = 0;
    char ip[400];
    TR_QNET q;
    int r;

    tr_printf(t, "\001%s\n\n", dn_name(&gw.N[n->Node]));
    if (!n->HaveQ) {
        tr_printf(t, "Thunderbolt networking\n  It cannot be read: %s.\n",
                  n->Why[0] ? n->Why : "the driver did not answer");
        return;
    }
    r = tr_net_read(n->QName, envNt, &b, &q, &err);
    if (r == 1 && (q.EpochLo != n->Q.EpochLo || q.EpochHi != n->Q.EpochHi)) {
        tr_put(t, "Thunderbolt networking\n  The controller has restarted "
                  "since the tree was read: press F5.\n");
    } else if (r == 1) {
        int now = -1;

        if (link >= 0 && n->NAnswered == 1 && link < n->N.LinkCount) {
            /* The same link and peer as the tree's entry, wherever the
             * new answer lists it. */
            now = tr_qnet_link_match(&q, n->N.Link[link]);
        }
        if (link < 0 && (q.Flags & CM_QN_F_MAC) && q.Svc != NULL) {
            tr_net_ip(q.Svc + CM_QN_S_MAC, ip, sizeof(ip));
            tr_qnet_text(t, &q, -1, ip, 0);
        } else if (link < 0) {
            tr_qnet_text(t, &q, -1, NULL, 0);
        } else if (now >= 0) {
            tr_qnet_text(t, &q, now, NULL, 0);
        } else {
            tr_put(t, "Thunderbolt networking\n  This link is no longer listed, "
                      "or another computer is on it: press F5.\n");
        }
    } else if (r == 0) {
        tr_put(t, "Thunderbolt networking\n  Not served by this rdcucm.sys: "
                  "it is older than this tool.\n");
    } else if (err != 0) {
        tr_printf(t, "Thunderbolt networking\n  It could not be read (error "
                     "%lu).\n", err);
    } else {
        tr_put(t, "Thunderbolt networking\n  The driver's answer is not one "
                  "this tool reads.\n");
    }
    free(b);
}

/* ======================================================================== */
/* PCI configuration (record 25 sections 3.6 and 4.7, revision 12)           */
/* ======================================================================== */

static void pci_node_add(int parentT, int which, int index, const char *id)
{
    char key[280];

    tr_key(key, sizeof(key), which == LOG_CM ? "PC" : "PH", id, NULL);
    add_tnode(parentT, K_PCI, index, which, 0, -1, "PCI configuration", key);
}

/* xhci98's controller: its query request (record 13 section 8.12), read
 * when the node is shown. */
static void pci_hcd(TR_TEXT *t, int c)
{
    unsigned char *b;
    TR_XHQ q;
    DWORD err;
    int r;

    r = hcd_query(c, &b, &q, &err);
    if (r == 1) {
        (void)tr_xhq_pci_text(t, &q);
        free(b);
    } else if (r == 0) {
        (void)tr_xhq_pci_text(t, NULL);
    } else if (err != 0) {
        tr_printf(t, "PCI configuration\n  The driver did not answer "
                     "(error %lu).\n", (unsigned long)err);
    } else {
        tr_put(t, "PCI configuration\n  The driver's answer is not one this "
                  "tool reads.\n");
    }
}

/* An NHI: xhcicm's PCI answer (section 4.7), asked of the query device the
 * tree's answer came from, kept only for that answer's start. */
static void pci_cm(TR_TEXT *t, int k)
{
    const NHI *n = &nhi[k];
    unsigned char *b;
    DWORD got = 0;
    DWORD err = 0;
    TR_QPCI q;
    HANDLE h;
    int r = 0;

    if (!n->HaveQ) {
        tr_printf(t, "PCI configuration\n  It cannot be read: %s.\n",
                  n->Why[0] ? n->Why : "the driver did not answer");
        return;
    }
    b = (unsigned char *)malloc(CM_QP_ASK_BYTES);
    h = open_device(n->QName);
    if (b != NULL && h != INVALID_HANDLE_VALUE) {
        if (DeviceIoControl(h, CM_QP_IOCTL, NULL, 0, b, CM_QP_ASK_BYTES, &got,
                            NULL) && got <= CM_QP_ASK_BYTES) {
            r = tr_qpci_parse(b, got, &q);
        } else {
            err = GetLastError();
        }
    } else {
        err = h == INVALID_HANDLE_VALUE ? GetLastError() : ERROR_OUTOFMEMORY;
    }
    if (h != INVALID_HANDLE_VALUE) {
        CloseHandle(h);
    }
    if (r == 1 && (q.EpochLo != n->Q.EpochLo || q.EpochHi != n->Q.EpochHi)) {
        tr_put(t, "PCI configuration\n  The controller has restarted since "
                  "the tree was read: press F5.\n");
    } else if (r == 1) {
        tr_qpci_text(t, &q, envNt);
    } else if (err == ERROR_INVALID_FUNCTION || err == ERROR_NOT_SUPPORTED) {
        tr_put(t, "PCI configuration\n  Not served by this rdcucm.sys: it is "
                  "older than this tool.\n");
    } else if (err != 0) {
        tr_printf(t, "PCI configuration\n  It could not be read (error "
                     "%lu).\n", (unsigned long)err);
    } else {
        tr_put(t, "PCI configuration\n  The driver's answer is not one this "
                  "tool reads.\n");
    }
    free(b);
}

static void details_pci(TR_TEXT *t, int index, int which)
{
    if (which == LOG_CM) {
        tr_printf(t, "\001%s\n\n", dn_name(&gw.N[nhi[index].Node]));
        pci_cm(t, index);
    } else {
        tr_printf(t, "\001%s (%s)\n\n",
                  uc[index].Dn >= 0 ? dn_name(&gw.N[uc[index].Dn])
                                    : "USB host controller",
                  uc[index].Hcd[0] ? uc[index].Hcd : uc[index].Path);
        pci_hcd(t, index);
    }
}

/* ======================================================================== */
/* The PCI and bridge diagnostics (record 25 section 20, revision 23)        */
/* ======================================================================== */

/* Value `name` of key k into v; absent where it cannot be read. */
static void diag_value(HKEY k, const char *name, TR_DVAL *v)
{
    DWORD type = 0;
    DWORD n = TR_DV_MAX;
    LONG r;

    memset(v, 0, sizeof(*v));
    r = RegQueryValueExA(k, name, NULL, &type, v->Data, &n);
    if (r == ERROR_SUCCESS && n <= TR_DV_MAX) {
        v->State = TR_DV_OK;
        v->Type = type;
        v->Len = n;
    } else if (r == ERROR_MORE_DATA) {
        v->State = TR_DV_LONG;
        v->Type = type;
    }
}

/* HKEY_LOCAL_MACHINE\path, for reading values: TR_DK_*. */
static int diag_key(const char *path, HKEY *k, DWORD *err)
{
    LONG r = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_QUERY_VALUE, k);

    *err = (DWORD)r;
    if (r == ERROR_SUCCESS) {
        return TR_DK_OPEN;
    }
    /* Windows 98 and ME can answer ERROR_BADKEY for a key not there. */
    return r == ERROR_FILE_NOT_FOUND || r == ERROR_PATH_NOT_FOUND ||
                   r == ERROR_BADKEY
               ? TR_DK_ABSENT : TR_DK_ERROR;
}

/* Task 44.53's records in NHI k's log (section 20 item 5). */
static void diag_irq(TR_TEXT *t, int k)
{
    const NHI *n = &nhi[k];
    unsigned char *b;
    DWORD err = 0;
    TR_QLOG l;
    int r;

    if (!n->HaveQ) {
        tr_printf(t, "    Its log cannot be read: %s.\n",
                  n->Why[0] ? n->Why : "the driver did not answer");
        return;
    }
    r = cm_log_get(k, &b, &l, &err);
    if (r == 1 && (l.EpochLo != n->Q.EpochLo || l.EpochHi != n->Q.EpochHi)) {
        tr_put(t, "    The controller has restarted since the tree was "
                  "read: press F5.\n");
    } else if (r == 1 && (l.Flags & CM_QL_F_RECORDING) == 0) {
        tr_printf(t, "    Its log is not recording (RdcUsbCmLogVerbosity: level "
                     "0), so it holds no such\n    record. To record it, set "
                     "rdcucm's level to 1 in View > Logging level,\n    then "
                     "restart Windows.\n");
    } else if (r == 1) {
        if (tr_irq_lines(t, l.Log, l.LogBytes, 4, TR_IRQ_SHOWN) == 0) {
            tr_put(t, "    None in its log.\n");
        }
    } else if (err == ERROR_INVALID_FUNCTION || err == ERROR_NOT_SUPPORTED) {
        tr_put(t, "    This rdcucm.sys does not serve its log: it is older "
                  "than this tool.\n");
    } else if (err != 0) {
        tr_printf(t, "    Its log could not be read (error %lu).\n",
                  (unsigned long)err);
    } else {
        tr_put(t, "    The driver's answer is not one this tool reads.\n");
    }
    free(b);
}

static void details_diag(TR_TEXT *t)
{
    static TR_DVAL v[TR_PFW_COUNT];
    static TR_DVAL d;
    char path[INST_ID_CHARS + 96];
    HKEY key;
    DWORD err;
    int ks;
    int i;

    tr_diag_head(t);
    memset(v, 0, sizeof(v));
    ks = diag_key(envNt ? TR_PFW_KEY_NT : TR_PFW_KEY_9X, &key, &err);
    if (ks == TR_DK_OPEN) {
        for (i = 0; i < TR_PFW_COUNT; i++) {
            diag_value(key, tr_pfw_name(i), &v[i]);
        }
        RegCloseKey(key);
    }
    tr_pfw_text(t, ks, (TR_U32)err, v, envNt);
    tr_put(t, "\nThunderbolt and USB4: the connection manager's bridge "
              "records\n");
    if (nhiCount == 0) {
        tr_put(t, "  No host interface driven by rdcucm was found.\n");
    }
    for (i = 0; i < nhiCount; i++) {
        tr_diag_nhi(t, dn_name(&gw.N[nhi[i].Node]), nhi[i].Id, label_lead);
        nhi_hw_key(nhi[i].Id, path, sizeof(path));
        ks = diag_key(path, &key, &err);
        if (ks != TR_DK_OPEN) {
            tr_printf(t, "    Its hardware key could not be read (error "
                         "%lu).\n", (unsigned long)err);
            continue;
        }
        diag_value(key, TR_BRDIAG_VALUE, &d);
        tr_brdiag_text(t, &d, envNt);
        diag_value(key, TR_NIDIAG_VALUE, &d);
        tr_nidiag_text(t, &d, envNt);
        RegCloseKey(key);
    }
    tr_put(t, "\nWindows 2000: the interrupt given to a function hot-added "
              "behind a tunnel\n");
    if (!envNt) {
        tr_put(t, "  Not on this system (Windows 2000 on the Standard PC HAL "
                  "only).\n");
        return;
    }
    tr_put(t, "  The connection manager's log records it, on Windows 2000 "
              "with the\n  Standard PC HAL alone.\n");
    if (nhiCount == 0) {
        tr_put(t, "  No host interface driven by rdcucm was found.\n");
    }
    for (i = 0; i < nhiCount; i++) {
        tr_diag_wrap(t, 2, dn_name(&gw.N[nhi[i].Node]), label_lead);
        diag_irq(t, i);
    }
}

/* Task 50.34 (design record 16 section 21.7): the Intel port switchover's
 * words in the snapshot's HCD header (src\xhci.h's
 * XHCI_SNAPSHOT_HCD_PSW_*): the count at word 956, the status of the
 * start's record write at 957, the record's words from 958; a header
 * shorter than 1016 words is a driver's from before them. */
#define TR_PSW_HCD_WORDS        956UL
#define TR_PSW_HCD_WRITE        957UL
#define TR_PSW_HCD_AT           958UL
#define TR_PSW_HCD_HEAD_WORDS   1016UL

/* tr_snap.c: the record XhciIntelPortSwitchResult under a driver key
 * (HKLM-relative), "as recorded at" its time and tr_psw_lines' lines, as
 * the .DEV and /dump give it; 1 when there is one this build reads. */
int tr_snap_pswrec_lines(const char *keyPath, char *out, size_t cap);

/* src\xhci_psw.c's vendor test, the one every path of the switchover
 * uses: inst_pci_vendev gives PCI offset 0's layout, the vendor in the
 * low word. */
unsigned long XhciPswIntel(unsigned long vendorDevice);

/* 1 for a devnode whose first hardware id is an Intel PCI device's. */
static int dn_is_intel(const DNODE *d)
{
    INST_U32 vd;

    return inst_pci_vendev(first_hw(d), &vd) &&
           XhciPswIntel((unsigned long)vd) != 0;
}

/* The switchover's line in an xhci98 controller's details (record 16
 * section 21.7; record 25 section 18): the running controller's latched
 * decision from its snapshot, the words /snapshot prints (tr_snap.c
 * print_psw), so the window, Save Report, /snapshot, the .DEV and /dump
 * say one thing. Where the driver serves no snapshot (its log is off, it
 * is not started, or it is from before these words), the registry record
 * of an Intel controller, said as recorded at its time, never as the
 * current state. A controller that is not Intel's shows nothing, and its
 * key is not read. */
static void psw_details(TR_TEXT *t, const UCTRL *c)
{
    char text[3072];
    char path[300];
    const char *lead;
    char *line;
    char *nl;
    unsigned char *b;
    TR_SNAPW w;
    TR_U32 words;
    DWORD err;
    HANDLE h;
    int served = 0;
    int have = 0;

    b = (unsigned char *)malloc(TR_SNAP_BUFFER_BYTES);
    h = b != NULL ? open_device(c->Path) : INVALID_HANDLE_VALUE;
    if (h != INVALID_HANDLE_VALUE) {
        if (log_window(h, b, TR_SNAP_REGION_HCD, 0, &w, &err) == TR_SW_OK &&
            w.Region == TR_SNAP_REGION_HCD && w.Offset == 0 &&
            (w.Status & (TR_SNAP_S_BAD_REQUEST | TR_SNAP_S_BAD_EXTENSION |
                         TR_SNAP_S_BAD_REGION)) == 0 &&
            w.PayloadBytes >= TR_PSW_HCD_HEAD_WORDS * 4 &&
            inst_get32(w.Payload, 4) >= TR_PSW_HCD_HEAD_WORDS * 4) {
            served = 1;
            words = inst_get32(w.Payload, TR_PSW_HCD_WORDS * 4);
            if (words <= TR_PSW_HCD_HEAD_WORDS - TR_PSW_HCD_AT &&
                tr_psw_lines(w.Payload + TR_PSW_HCD_AT * 4,
                             (unsigned long)words * 4,
                             inst_get32(w.Payload, TR_PSW_HCD_WRITE * 4), 1,
                             text, sizeof(text))) {
                have = 1;
            }
        }
        CloseHandle(h);
    }
    free(b);
    if (!served && c->Dn >= 0 && dn_is_intel(&gw.N[c->Dn])) {
        driver_key_path(&gw.N[c->Dn], path, sizeof(path));
        have = tr_snap_pswrec_lines(path, text, sizeof(text));
    }
    if (!have) {
        return;
    }
    lead = "  Port switch:   ";
    line = text;
    while (line != NULL && *line != '\0') {
        nl = strchr(line, '\n');
        if (nl != NULL) {
            *nl = '\0';
        }
        details_lead(t, lead, line);
        lead = "                 ";
        line = (nl != NULL) ? nl + 1 : NULL;
    }
}

/* Task 12.10 (design record 0256): controller c's xHCI version, from its
 * query's counter block (read once a refresh, as res_msg4_irq reads it)
 * where rdcuxhci runs it. For an xHCI controller another driver runs
 * (PCI class 0C0330 in its ids) the Tree has no read of the register of
 * its own, so the line says the version is not known; for any other
 * controller there is no line. */
static void details_hci_version(TR_TEXT *t, int c)
{
    UCTRL *u = &uc[c];
    char line[200];
    DWORD err;

    if (u->Ours) {
        if (u->XqState == 0) {
            u->XqState = hcd_query(c, &u->Xq, &u->X, &err) == 1 ? 1 : -1;
        }
        tr_hci_version_text(u->XqState == 1,
                            u->XqState == 1 ? u->X.Ctr : NULL,
                            u->XqState == 1 ? u->X.CtrBytes : 0, line,
                            sizeof(line));
    } else if (u->Dn >= 0 &&
               (inst_msz_has_class(gw.N[u->Dn].Hw, gw.N[u->Dn].HwBytes,
                                   "0C0330") ||
                inst_msz_has_class(gw.N[u->Dn].Compat,
                                   gw.N[u->Dn].CompatBytes, "0C0330"))) {
        tr_hci_other_text(tr_ctrl_driver(0, gw.N[u->Dn].Service), line,
                          sizeof(line));
    } else {
        return;
    }
    tr_printf(t, "  Specification: %s\n", line);
}

static void details_of(TR_TEXT *t, int i, int fetch)
{
    const TNODE *n = &tn[i];
    int k;

    switch (n->Kind) {
    case K_ROOT:
        tr_printf(t, "RDC USB Tree %s\n\n%d USB device%s, %d Thunderbolt/USB4 "
                     "device%s.\n", XHCITR_VERSION, usbDevices,
                  tr_plural(usbDevices), tbDevices, tr_plural(tbDevices));
        if (gw.Bad) {
            tr_printf(t, "%d device entries could not be read whole.\n", gw.Bad);
        }
        break;
    case K_TBROOT:
        tr_printf(t, "%d Thunderbolt or USB4 host interface%s driven by rdcucm.\n",
                  nhiCount, tr_plural(nhiCount));
        for (k = 0; k < nhiCount; k++) {
            tr_printf(t, "\001  %s\n", dn_name(&gw.N[nhi[k].Node]));
        }
        break;
    case K_NHI:
        details_nhi(t, n->A);
        break;
    case K_PORT:
        tr_printf(t, "\001Thunderbolt tunnel port %d of %s\n", n->B + 1,
                  dn_name(&gw.N[nhi[n->A].Node]));
        if (nhi[n->A].R != NULL && n->B >= 0 && n->B < 4 &&
            ((inst_get32(nhi[n->A].R, CM_ST_O_FLAGS) >>
              CM_ST_F_BLOCKED_SHIFT) & (1UL << n->B)) != 0) {
            /* Record 21 section 7.2 part 1 (task 43.18): a 98 SE or ME
             * eject on this port left its device stopped and not removed,
             * or its removal keeps failing. */
            tr_put(t, "  Blocked: a device on this port was stopped and not "
                      "removed. Shut down\n  Windows before you unplug it.\n");
        } else if (nhi[n->A].R != NULL && n->B >= 0 && n->B < 4 &&
                   ((inst_get32(nhi[n->A].R, CM_ST_O_FLAGS) >>
                     CM_ST_F_EJECTING_SHIFT) & (1UL << n->B)) != 0) {
            tr_put(t, "  A removal is in progress on this port. Wait for it "
                      "before you unplug\n  its device.\n");
        }
        if (n->Dn >= 0) {
            details_devnode(t, n->Dn, 0, 0);
        } else {
            tr_put(t, "  Its PCI bridge was not found in the device tree.\n");
        }
        break;
    case K_ROUTER:
    case K_TUNNEL:
        details_router(t, n->A, n->B);
        break;
    case K_DEV: {
        int d = n->Dn;
        tr_printf(t, "\001%s\n", dn_name(&gw.N[d]));
        details_eject(t, tr_eject_target(d, usb_port_device(d), usb_listed(d),
                                         gw.N[d].UsbOf, gw.N[d].UnitOf));
        details_devnode(t, d, 0, 0);
        break;
    }
    case K_USBROOT:
        tr_printf(t, "%d USB host controller%s, %d USB device%s.\n", ucCount,
                  tr_plural(ucCount), usbDevices, tr_plural(usbDevices));
        if (hcdOpenError != 0 && usb_door_missed()) {
            tr_printf(t, "\\\\.\\%s0 did not open (error %lu).\n",
                      tr_door_stem(), (unsigned long)hcdOpenError);
        }
        if (hcdNameRefused != 0) {
            tr_printf(t, "%d controllers did not report their driver key.\n",
                      hcdNameRefused);
        }
        break;
    case K_CTRL: {
        const UCTRL *c = &uc[n->A];
        unsigned int ports = 0;
        int bus;
        if (c->Down) {
            /* Design record 0261: not started; its record, then the
             * device node. */
            TR_SFR sfr;
            tr_printf(t, "\001USB host controller (%s), not started\n",
                      c->DownDrv == TR_DRV_XHCI ? "rdcuxhci" : "rdcuehci");
            if (sfr_read(n->A, &sfr)) {
                tr_sfr_text(t, &sfr);
            }
            details_devnode(t, c->Dn, 0, 0);
            break;
        }
        tr_printf(t, "\001USB host controller (%s)\n",
                  tr_ctrl_driver(c->Ours, c->Dn >= 0 ? gw.N[c->Dn].Service : NULL));
        tr_printf(t, "\001  Opened as:     %s\n", c->Hcd[0] ? c->Hcd : c->Path);
        if (c->HaveNode && tr_node_parse(c->Node, sizeof(c->Node), &ports, &bus)) {
            tr_printf(t, "  Root ports:    %u\n", ports);
        }
        tr_printf(t, "\001  Root hub:      %s\n",
                  c->RootHub[0] ? c->RootHub : "(not reported)");
        if (c->Behind[0]) {
            tr_printf(t, "\001  Location:      %s\n", c->Behind);
        }
        if (c->Ours || c->Drv == TR_DRV_EHCI) {
            /* Design record 0261: a failure record left by the last start
             * (rdcuehci's start can fail inside a devnode Windows calls
             * started). */
            TR_SFR sfr;
            if (sfr_read(n->A, &sfr) && tr_sfr_failed(&sfr)) {
                tr_sfr_text(t, &sfr);
            }
        }
        details_hci_version(t, n->A);
        if (c->Ours) {
            int kinds;
            lv_details(t, c->Dn, TR_LV_XHCI98);
            ver_details(t, c->VerHave, c->VerRunning,
                        verFileHcdOk ? verFileHcd : NULL);
            psw_details(t, c);
            /* Task 50.30 step 1 (record 25 section 26 item 2); the restart
             * advice only where a restart is offered (items 5 and 9). */
            if (tr_xhr_details(t, c->RecState == 1 ? &c->Rec : NULL,
                               c->RecFailed, c->RecName, label_lead) > 0 &&
                tr_xhr_restart_ok(c->RecState == 1 ? &c->Rec : NULL)) {
                /* Task 50.32: M3 where the restart is offered and can
                 * be made (record 25 section 27 item 10). */
                if (rst_offered(n->A) && !rst_blocked(n->A)) {
                    details_note(t, TR_RST_M3);
                } else {
                    details_note(t, "Restart it from Device Manager, or "
                                    "restart Windows.");
                }
            }
            if (c->RecState == 1 && c->Rec.Records > 0) {
                tr_printf(t, "  Recovery requests (newest first):\n");
                tr_xhr_report(t, &c->Rec);
            }
            /* Task 49.43: a hub's port on hold, said here, and only while a
             * hub is connected to this controller: a hub's location keeps
             * its hold after the hub is unplugged. */
            kinds = hold_hub_kinds(n->A);
            {
                int k2;
                for (k2 = 0; k2 < upCount; k2++) {
                    if (up[k2].Ctrl == n->A && up[k2].HaveConn &&
                        up[k2].Conn.IsHub &&
                        up[k2].Conn.Status == TR_CS_CONNECTED) {
                        break;
                    }
                }
                if (k2 == upCount) {
                    kinds = 0;
                }
            }
            if (kinds & 1) {
                details_note(t, tr_hold_hub_note(TR_HOLD_REENUMS));
            }
            if (kinds & 2) {
                details_note(t, tr_hold_hub_note(TR_HOLD_REPOWERS));
            }
        }
        details_devnode(t, c->Dn, c->Ours && c->VerHave, c->VerRunning);
        break;
    }
    case K_ROOTHUB:
        tr_printf(t, "\001Root hub of %s\n", uc[n->A].Path);
        if (uc[n->A].HaveNode) {
            details_hubnode(t, uc[n->A].Node);
        }
        break;
    case K_UPORT:
        details_uport(t, n->A, fetch);
        break;
    case K_LOG:
        details_log(t, n->A, n->B, NULL);
        break;
    case K_PCI:
        details_pci(t, n->A, n->B);
        break;
    case K_DIAG:
        details_diag(t);
        break;
    case K_NET:
        details_net(t, n->A, n->B);
        break;
    default:
        tr_printf(t, "%s\n", n->Label);
        break;
    }
}

/* ======================================================================== */
/* The report (record 25 sections 3.1 and 7.3)                               */
/* ======================================================================== */

static int depth_of(int i)
{
    int d = 0;

    while (tn[i].Parent >= 0) {
        i = tn[i].Parent;
        d++;
    }
    return d;
}

/* Lines under a node already written at depth, with its lead. */
static int report_lines_out(HANDLE f, int depth, const char *text)
{
    TR_TEXT o;
    char *out;
    size_t need;
    DWORD w;
    int ok;

    need = tr_report_lines_bytes(depth, text) + 2;
    out = (char *)malloc(need);
    if (out == NULL) {
        return 0;
    }
    tr_text_init(&o, out, need);
    tr_report_lines(&o, depth, text);
    ok = !o.Overflow && WriteFile(f, out, (DWORD)o.Len, &w, NULL) &&
         w == o.Len;
    free(out);
    return ok;
}

/* Task 50.29 (record 25 section 25): one driver key's block under a node
 * already written at depth: head, the key, every value read only. */
static int report_key_block(HANDLE f, int depth, const char *head,
                            const DNODE *d)
{
    static char text[TR_REG_KEY_TEXT + TR_REG_VALUE_MAX + 4096];
    char path[400];
    TR_TEXT t;

    tr_text_init(&t, text, sizeof(text));
    tr_fit_text(&t, head, tr_report_width(depth));
    if (d->Driver[0] == '\0' && envNt && tr_wcm_on()) {
        /* NT before 5.0: rdc-winwdm's host keeps the driver keys in a
         * list of its own, which the Tree does not read (design record
         * 0065, section 4). */
        tr_put(&t, "  Driver key: not read on this version of Windows.\n");
    } else if (d->Driver[0] == '\0') {
        tr_put(&t, "  No driver key: no driver is installed for it.\n");
    } else {
        driver_key_path(d, path, sizeof(path));
        tr_printf(&t, "  Key: HKLM\\%s\n", path);
        tr_regw_key_text(&t, "  ", envNt, d->Driver, NULL, 0, NULL, NULL,
                         tr_report_width(depth));
    }
    tr_text_mark_cut(&t);
    return report_lines_out(f, depth, text);
}

/* tr_reg_tree_walk over the last walk (gw): a devnode's children are the
 * entries whose Parent it is; a devnode whose children were not all read
 * says so after the last that was. */
typedef struct _RKEYS {
    HANDLE F;
    int Depth;
} RKEYS;

static TR_U32 rk_child(void *context, TR_U32 node, TR_U32 *child)
{
    int j;

    (void)context;
    for (j = (int)node + 1; j < gw.Count; j++) {
        if (gw.N[j].Parent == (int)node) {
            *child = (TR_U32)j;
            return TR_REG_REL_OK;
        }
    }
    return gw.N[node].Incomplete ? TR_REG_REL_PARTIAL : TR_REG_REL_NONE;
}

static TR_U32 rk_sibling(void *context, TR_U32 node, TR_U32 *next)
{
    int parent = gw.N[node].Parent;
    int j;

    (void)context;
    for (j = (int)node + 1; j < gw.Count; j++) {
        if (gw.N[j].Parent == parent) {
            *next = (TR_U32)j;
            return TR_REG_REL_OK;
        }
    }
    return parent >= 0 && gw.N[parent].Incomplete ? TR_REG_REL_PARTIAL
                                                   : TR_REG_REL_NONE;
}

static int rk_hub(void *context, TR_U32 node)
{
    (void)context;
    return gw.N[node].IsHubId || tr_reg_hub_id(gw.N[node].Id);
}

static int rk_emit(void *context, TR_U32 node, int level)
{
    const RKEYS *r = (const RKEYS *)context;
    const DNODE *d = &gw.N[node];
    char head[TR_ID_CHARS + 400];
    const char *mi;

    if (level == 0) {
        return report_key_block(r->F, r->Depth,
                                "\nDriver key values (read only)\n", d);
    }
    mi = strstr(d->Id, "&MI_");
    if (mi != NULL) {
        tr_sprintf(head, sizeof(head), "\n\001Interface MI_%c%c",
                   mi[4] != '\0' ? mi[4] : '?',
                   mi[4] != '\0' && mi[5] != '\0' ? mi[5] : '?');
    } else {
        tr_sprintf(head, sizeof(head), "\n\001Devnode below it");
    }
    if (level > 1) {
        tr_sprintf(head + strlen(head), sizeof(head) - strlen(head),
                   ", level %d below the device", level);
    }
    tr_sprintf(head + strlen(head), sizeof(head) - strlen(head),
               ": %s\n\001  Instance ID: %s\n", dn_name(d), d->Id);
    return report_key_block(r->F, r->Depth, head, d);
}

static int rk_note(void *context, int level, const char *line)
{
    const RKEYS *r = (const RKEYS *)context;
    char text[400];
    char fit[600];
    TR_TEXT t;

    (void)level;
    tr_sprintf(text, sizeof(text), "\n%s\n", line);
    tr_text_init(&t, fit, sizeof(fit));
    tr_fit_text(&t, text, tr_report_width(r->Depth));
    return report_lines_out(r->F, r->Depth, fit);
}

/* Under a USB device's node of the report: its driver key's values, then
 * those of the devnodes below it - its functions and interfaces, and the
 * devnodes their drivers made - whatever their enumerator or driver, by
 * tr_reg_tree_walk, the walk the device report's section takes
 * (tr_snap.c). A hub's devnodes are the devices on its ports, each under
 * its own port's node. The window's details pane never shows them. */
static int report_keys(HANDLE f, int i, int depth)
{
    const TNODE *n = &tn[i];
    const UPORT *p;
    TR_REG_TREE w;
    RKEYS r;
    int dn = n->Dn;

    if (n->Kind != K_UPORT || dn < 0 || dn >= gw.Count) {
        return 1;
    }
    p = &up[n->A];
    if (!p->HaveConn || p->Conn.Status != TR_CS_CONNECTED) {
        return 1;
    }
    r.F = f;
    r.Depth = depth;
    w.Child = rk_child;
    w.Sibling = rk_sibling;
    w.IsHub = rk_hub;
    w.Emit = rk_emit;
    w.Note = rk_note;
    w.Context = &r;
    return tr_reg_tree_walk(&w, (TR_U32)dn) >= 0;
}

/* The device tree and snapshots in the open report (design record 0262). */
static int write_report_to(HANDLE f)
{
    static char text[TR_DETAIL_BYTES];
    char *node = NULL;
    size_t nodeCap = 0;
    TR_TEXT t;
    TR_TEXT d;
    DWORD w;
    int i;
    int ok = 1;

    reportMode = 1;
    tr_text_init(&t, text, sizeof(text));
    tr_printf(&t, "%d USB device%s, %d Thunderbolt/USB4 device%s\n\n",
              usbDevices, tr_plural(usbDevices), tbDevices, tr_plural(tbDevices));
    ok = WriteFile(f, text, (DWORD)t.Len, &w, NULL) && w == t.Len;
    /* The drivers' logging levels (section 7.5), before the tree. */
    tr_text_init(&t, text, sizeof(text));
    tr_put(&t, "Logging levels\n");
    lv_block(&t);
    tr_put(&t, "\n");
    ok = ok && WriteFile(f, text, (DWORD)t.Len, &w, NULL) && w == t.Len;
    /* The settings the Settings window shows (section 22). */
    tr_text_init(&t, text, sizeof(text));
    tr_put(&t, "Settings\n");
    ok = ok && WriteFile(f, text, (DWORD)t.Len, &w, NULL) && w == t.Len;
    ok = ok && set_report_block(f) && set_report_inputs(f) &&
         WriteFile(f, "\n", 1, &w, NULL) && w == 1;
    for (i = 0; i < tnCount && ok; i++) {
        size_t need;
        int depth = depth_of(i);
        tr_text_init(&d, detail, sizeof(detail));
        details_of(&d, i, 1);
        tr_text_mark_cut(&d);
        /* Task 50.39: fitted to the node's width, so that with its lead
         * every line stays within TR_TEXT_COLS. */
        tr_text_init(&d, detailFit, sizeof(detailFit));
        tr_fit_text(&d, detail, tr_report_width(depth));
        tr_text_mark_cut(&d);
        /* Sized from the node's own lines and depth, so the indented copy
         * holds every line the details pane has. */
        need = tr_report_node_bytes(depth, tn[i].Label, detailFit) + 2;
        if (need > nodeCap) {
            free(node);
            node = (char *)malloc(need);
            nodeCap = node != NULL ? need : 0;
            if (node == NULL) {
                ok = 0;
                break;
            }
        }
        tr_text_init(&t, node, nodeCap);
        tr_report_node(&t, depth, tn[i].Label, detailFit);
        ok = !t.Overflow && WriteFile(f, node, (DWORD)t.Len, &w, NULL) &&
             w == t.Len;
        /* Task 50.29: a USB device's driver keys, inside its node. */
        ok = ok && report_keys(f, i, depth) &&
             WriteFile(f, "\r\n", 2, &w, NULL) && w == 2;
    }
    free(node);
    ok = FlushFileBuffers(f) && ok;
    /* What XHCISNAP's field report carried (section 15). */
    ok = ok && report_snapshots(f);
    reportMode = 0;
    return ok;
}

/* ======================================================================== */
/* The shared mutex and the quit event (record 25 sections 6.3 and 7.1)      */
/* ======================================================================== */

typedef BOOL (WINAPI *PFN_ALLOCSID)(PSID_IDENTIFIER_AUTHORITY, BYTE, DWORD,
                                    DWORD, DWORD, DWORD, DWORD, DWORD, DWORD,
                                    DWORD, PSID *);
typedef PVOID (WINAPI *PFN_FREESID)(PSID);
typedef DWORD (WINAPI *PFN_SIDLEN)(PSID);
typedef BOOL (WINAPI *PFN_INITSD)(PSECURITY_DESCRIPTOR, DWORD);
typedef BOOL (WINAPI *PFN_INITACL)(PACL, DWORD, DWORD);
typedef BOOL (WINAPI *PFN_ADDACE)(PACL, DWORD, DWORD, PSID);
typedef BOOL (WINAPI *PFN_SETDACL)(PSECURITY_DESCRIPTOR, BOOL, PACL, BOOL);

typedef struct _TR_SA {
    SECURITY_ATTRIBUTES Sa;
    SECURITY_DESCRIPTOR Sd;
    unsigned char Acl[256];
    int Ok;
} TR_SA;

/* NT: everyone gets `world`, SYSTEM and Administrators everything, so an
 * unelevated tray and an elevated XHCIINST can both open the object. */
static void make_sa(TR_SA *s, DWORD world)
{
    HMODULE adv = GetModuleHandleA("advapi32.dll");
    PFN_ALLOCSID allocSid = (PFN_ALLOCSID)proc(adv, "AllocateAndInitializeSid");
    PFN_FREESID freeSid = (PFN_FREESID)proc(adv, "FreeSid");
    PFN_INITSD initSd = (PFN_INITSD)proc(adv, "InitializeSecurityDescriptor");
    PFN_INITACL initAcl = (PFN_INITACL)proc(adv, "InitializeAcl");
    PFN_ADDACE addAce = (PFN_ADDACE)proc(adv, "AddAccessAllowedAce");
    PFN_SETDACL setDacl = (PFN_SETDACL)proc(adv, "SetSecurityDescriptorDacl");
    SID_IDENTIFIER_AUTHORITY worldAuth = SECURITY_WORLD_SID_AUTHORITY;
    SID_IDENTIFIER_AUTHORITY ntAuth = SECURITY_NT_AUTHORITY;
    PSID sWorld = NULL;
    PSID sSystem = NULL;
    PSID sAdmins = NULL;

    memset(s, 0, sizeof(*s));
    if (!envNt || allocSid == NULL || freeSid == NULL || initSd == NULL ||
        initAcl == NULL || addAce == NULL || setDacl == NULL) {
        return;
    }
    if (allocSid(&worldAuth, 1, SECURITY_WORLD_RID, 0, 0, 0, 0, 0, 0, 0, &sWorld) &&
        allocSid(&ntAuth, 1, SECURITY_LOCAL_SYSTEM_RID, 0, 0, 0, 0, 0, 0, 0,
                 &sSystem) &&
        allocSid(&ntAuth, 2, SECURITY_BUILTIN_DOMAIN_RID,
                 DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &sAdmins) &&
        initAcl((PACL)s->Acl, sizeof(s->Acl), ACL_REVISION) &&
        addAce((PACL)s->Acl, ACL_REVISION, world, sWorld) &&
        addAce((PACL)s->Acl, ACL_REVISION, GENERIC_ALL, sSystem) &&
        addAce((PACL)s->Acl, ACL_REVISION, GENERIC_ALL, sAdmins) &&
        initSd(&s->Sd, SECURITY_DESCRIPTOR_REVISION) &&
        setDacl(&s->Sd, TRUE, (PACL)s->Acl, FALSE)) {
        s->Sa.nLength = sizeof(s->Sa);
        s->Sa.lpSecurityDescriptor = &s->Sd;
        s->Sa.bInheritHandle = FALSE;
        s->Ok = 1;
    }
    if (sWorld != NULL) {
        freeSid(sWorld);
    }
    if (sSystem != NULL) {
        freeSid(sSystem);
    }
    if (sAdmins != NULL) {
        freeSid(sAdmins);
    }
}

#define TR_MUTEX_RIGHTS (SYNCHRONIZE | 0x0001)  /* MUTEX_MODIFY_STATE */

/* The eject mutex XHCIINST shares: NULL when another program holds it past
 * 10 s or it cannot be had. */
static HANDLE ej_lock(void)
{
    const char *name = env_ns() ? "Global\\RdcuInstTbAsk" : "RdcuInstTbAsk";
    HANDLE m = NULL;
    DWORD r;

    m = OpenMutexA(TR_MUTEX_RIGHTS, FALSE, name);
    if (m == NULL) {
        TR_SA sa;
        make_sa(&sa, TR_MUTEX_RIGHTS);
        m = CreateMutexA(sa.Ok ? &sa.Sa : NULL, FALSE, name);
        if (m == NULL) {
            /* A lost race to create it opens the winner's. */
            m = OpenMutexA(TR_MUTEX_RIGHTS, FALSE, name);
        }
    }
    if (m == NULL) {
        return NULL;
    }
    r = WaitForSingleObject(m, 10000);
    if (r == WAIT_OBJECT_0 || r == WAIT_ABANDONED) {
        return m;
    }
    CloseHandle(m);
    return NULL;
}

static void ej_unlock(HANDLE m)
{
    if (m != NULL) {
        ReleaseMutex(m);
        CloseHandle(m);
    }
}

/* The installer's quit event (record 25 section 7.1): the tray never
 * creates it; it looks once a second whether it exists and is set. */
static int quit_asked(void)
{
    HANDLE e = OpenEventA(SYNCHRONIZE, FALSE,
                          env_ns() ? "Global\\RdcuTrQuit" : "RdcuTrQuit");
    int set;

    if (e == NULL) {
        return 0;
    }
    set = WaitForSingleObject(e, 0) == WAIT_OBJECT_0;
    CloseHandle(e);
    return set;
}

/* ======================================================================== */
/* Eject (record 25 section 6.2)                                             */
/* ======================================================================== */

typedef struct _EJREQ {
    char UnitId[INST_ID_CHARS];
    char PortId[INST_ID_CHARS];
    char NhiId[INST_ID_CHARS];
    char QName[24];
    int NameUnique;         /* the condition of a match by name           */
    int ByName;
    char Desc[160];         /* what the user sees: disks and letters      */
    char UnitName[128];     /* what stops: the unit's own devnode         */
    TR_U32 EpochLo;
    TR_U32 EpochHi;
    TR_U32 PortBdf;
    int DevCount;
    char Devs[TR_EJ_DEVS][INST_ID_CHARS];
} EJREQ;

/* The request as the tree last showed the unit: 1 when it is one. */
static int ej_prepare(int u, EJREQ *q)
{
    const DNODE *d;
    int i;
    int k;

    memset(q, 0, sizeof(*q));
    if (u < 0 || u >= gw.Count || !gw.N[u].Ejectable || gw.N[u].Parent < 0) {
        return 0;
    }
    d = &gw.N[u];
    k = gw.N[d->Parent].PortNhi;
    if (k < 0 || !nhi[k].HaveQ) {
        return 0;
    }
    tr_copy(q->UnitId, d->Id, sizeof(q->UnitId));
    tr_copy(q->PortId, gw.N[d->Parent].Id, sizeof(q->PortId));
    tr_copy(q->NhiId, nhi[k].Id, sizeof(q->NhiId));
    tr_copy(q->QName, nhi[k].QName, sizeof(q->QName));
    q->NameUnique = nhi[k].NameUnique;
    q->ByName = nhi[k].ByName;
    unit_label(u, q->Desc, sizeof(q->Desc));
    tr_copy(q->UnitName, dn_name(d), sizeof(q->UnitName));
    q->EpochLo = nhi[k].Q.EpochLo;
    q->EpochHi = nhi[k].Q.EpochHi;
    q->PortBdf = port_bdf(&gw, nhi, d->Parent);
    for (i = u; i < gw.Count; i++) {
        if (gw.N[i].UnitOf == u) {
            if (q->DevCount >= TR_EJ_DEVS) {
                return 0;   /* more devices than one confirmation lists */
            }
            tr_copy(q->Devs[q->DevCount++], gw.N[i].Id, sizeof(q->Devs[0]));
        }
    }
    return 1;
}

/* Why a unit cannot be stopped now, or NULL. */
static const char *ej_why_not(int u)
{
    int k;
    const char *why = NULL;

    if (u < 0 || u >= gw.Count || gw.N[u].Parent < 0) {
        return "it is not behind a Thunderbolt port";
    }
    k = gw.N[gw.N[u].Parent].PortNhi;
    if (k < 0) {
        return "it is not behind a Thunderbolt port";
    }
    if (!dn_started(&gw.N[u])) {
        /* Held for the eject (Code 47): the ICM keeps the tunnel until the
         * unplug, so it is still listed. Any other problem is a failed
         * start, never "unplug it" (Code 24 on 2000 is held for eject
         * only for a unit this process stopped). */
        static char tag[64];
        char sen[8];
        tr_stopped_text(gw.N[u].Problem, w2k_code24(&gw.N[u]), tag,
                        sizeof(tag), sen, sizeof(sen));
        return tag;
    }
    if (!nhi[k].HaveQ) {
        return "not confirmed: eject unavailable";
    }
    if (!gw.N[u].Ejectable) {
        return "it holds the Thunderbolt controller's own functions";
    }
    if (!tr_query_eject_ready(&nhi[k].Q, &why)) {
        return why;
    }
    if (envNt ? api.Eject == NULL : (api.QueryRemove == NULL || api.Remove == NULL)) {
        return "this Windows does not offer the call";
    }
    return NULL;
}

static int ej_single(const WALK *w, int u);

/* The first reason unit u cannot be stopped (tr_eject_first): ej_why_not's
 * (*why). The BIOS-held verdict of record 24 section 7.6 was Stor98's and
 * is not carried (design record 0002, section 4.1). */
static int ej_first(int u, const char **why)
{
    int behind = u >= 0 && u < gw.Count && gw.N[u].Parent >= 0 &&
                 gw.N[gw.N[u].Parent].PortNhi >= 0;

    *why = ej_why_not(u);
    return tr_eject_first(behind, 0, *why == NULL);
}

/* Whether Safely Remove is offered for unit u: it can be stopped. */
static int ej_offered(int u)
{
    const char *why;

    return ej_first(u, &why) != TR_EF_WHY;
}

/* Every devnode the request holds is listed; a list that does not fit is
 * refused, never shortened (nothing is stopped that was not shown). */
static int ej_confirm(HWND owner, const EJREQ *q)
{
    static char text[TR_EJ_DEVS * (INST_ID_CHARS + 8) + 512];
    TR_TEXT t;
    int i;

    tr_text_init(&t, text, sizeof(text));
    {
        static char lineBuf[TR_EJ_DEVS][256];
        const char *lines[TR_EJ_DEVS];
        int k;
        int disks = 0;
        int u = walk_find_id(&gw, q->UnitId);
        if (u >= 0) {
            for (k = u; k < gw.Count && disks < TR_EJ_DEVS; k++) {
                if (gw.N[k].UnitOf == u && gw.N[k].IsDisk) {
                    tr_disk_line(gw.N[k].Friendly[0] ? gw.N[k].Friendly
                                                     : dn_name(&gw.N[k]),
                                 gw.N[k].Letters, lineBuf[disks],
                                 sizeof(lineBuf[disks]));
                    lines[disks] = lineBuf[disks];
                    disks++;
                }
            }
        }
        tr_confirm_lead(&t, q->UnitName, q->Desc, lines, disks);
    }
    for (i = 0; i < q->DevCount; i++) {
        int n = walk_find_id(&gw, q->Devs[i]);
        tr_printf(&t, "    %s\n", n >= 0 ? dn_name(&gw.N[n]) : q->Devs[i]);
    }
    tr_put(&t, "\nClose any program that uses them first.");
    {
        /* Roadmap 43.8: the reminder before the stop, not after it. */
        int u = walk_find_id(&gw, q->UnitId);
        int k = u >= 0 && gw.N[u].Parent >= 0 ? gw.N[gw.N[u].Parent].PortNhi
                                              : -1;
        if (inst_eject_remind(u >= 0 && ej_single(&gw, u),
                              k >= 0 && nhi[k].HaveQ
                                  ? inst_port_usb3(nhi[k].Q.Rec, q->PortBdf)
                                  : CM_ST_TUN_UNKNOWN)) {
            /* One paragraph in the box (task 43.63); the console keeps
             * the text's own wrap. */
            tr_put(&t, "\n");
            tr_put_box(&t, inst_eject_remind_text());
        }
    }
    if (t.Overflow) {
        MessageBoxA(owner, "The list of devices to stop is too long to show, so "
                    "nothing is stopped from here.", "Stop a Thunderbolt device",
                    MB_OK | MB_ICONWARNING | MB_SETFOREGROUND);
        return 0;
    }
    return MessageBoxA(owner, text, "Stop a Thunderbolt device",
                       MB_OKCANCEL | MB_ICONQUESTION | MB_SETFOREGROUND) == IDOK;
}

/* The query of the request's NHI: 1 when it answered for that NHI. */
static int ej_query(const EJREQ *q, unsigned char **buf, TR_QUERY *a)
{
    return query_read(q->QName, q->NhiId, buf, a, q->NameUnique, NULL);
}

/* The unit in a fresh walk, checked against what the user confirmed. */
static int ej_find(WALK *w, NHI *one, const EJREQ *q)
{
    int u = walk_find_id(w, q->UnitId);
    int i;
    int n = 0;

    derive(w, one, 1);
    if (u < 0 || !w->N[u].Ejectable || w->N[u].Parent < 0 ||
        !tr_eq(w->N[w->N[u].Parent].Id, q->PortId) ||
        port_bdf(w, one, w->N[u].Parent) != q->PortBdf) {
        return -1;
    }
    for (i = u; i < w->Count; i++) {
        if (w->N[i].UnitOf == u) {
            int k;
            int found = 0;
            for (k = 0; k < q->DevCount; k++) {
                if (tr_eq(q->Devs[k], w->N[i].Id)) {
                    found = 1;
                }
            }
            if (!found) {
                return -1;
            }
            n++;
        }
    }
    return n == q->DevCount ? u : -1;
}

/* A storage function with no PCI function below it, neither a bridge nor
 * a USB controller (record 24 section 5.4; xhciinst.c's tb_single). */
static int ej_single(const WALK *w, int u)
{
    const DNODE *d = &w->N[u];
    int i;

    if (d->IsUsbHc || d->Candidate ||
        inst_msz_has_class(d->Hw, d->HwBytes, "0604") ||
        inst_msz_has_class(d->Compat, d->CompatBytes, "0604")) {
        return 0;
    }
    if (!inst_msz_has_class(d->Hw, d->HwBytes, "01") &&
        !inst_msz_has_class(d->Compat, d->CompatBytes, "01")) {
        return 0;
    }
    for (i = u + 1; i < w->Count; i++) {
        if (w->N[i].UnitOf == u && inst_starts(w->N[i].Id, "PCI\\")) {
            return 0;
        }
    }
    return 1;
}

/* Under the USB4 profile, the query watched for the router's PCIe tunnel
 * closed after the eject (record 24 section 5.2; xhciinst.c), for as long
 * as tr_eject_watch_ms gives the watch's kind (TR_EJW_*). The mark
 * service's watch outlasts the installer's wait for the tool to end
 * (INST_TRAY_CLOSE_MS), so it ends at the installer's quit event and sets
 * *quit; the tool then shows no answer and ends at its next poll. A
 * read counts as the watch's last word on a port the driver does not
 * know only when tr_query_watch_current finds it published by this start
 * after `pre`, the answer read immediately before the call: a cached
 * answer whose publication stalled keeps the plain line. */
static const char *ej_watch_tunnel(const EJREQ *q, int kind, int before,
                                   const TR_QUERY *pre, int *quit)
{
    DWORD start = GetTickCount();
    DWORD bound = (DWORD)tr_eject_watch_ms(kind);
    int named = 0;

    *quit = 0;

    for (;;) {
        unsigned char *b;
        TR_QUERY a;
        int fresh = 0;
        int pcie = INST_PCIE_UNNAMED;
        TR_U32 age = CM_Q_UNKNOWN;
        DWORD readAt = GetTickCount();
        if (ej_query(q, &b, &a)) {
            int usb4 = inst_get32(a.Rec, CM_ST_O_CM) == CM_ST_CM_USB4;
            pcie = inst_port_pcie(a.Rec, q->PortBdf);
            fresh = tr_query_watch_new(pre, &a);
            age = a.AgeMs;
            free(b);
            if (!usb4) {
                return NULL;
            }
            if (pcie == INST_PCIE_CLOSED) {
                return "The PCIe tunnel was closed.";
            }
            if (pcie == INST_PCIE_NAMED) {
                named = 1;
            }
        }
        if (GetTickCount() - start >= bound) {
            /* The age as of the decision: the driver sampled it inside
             * the call, so the time since before the call is added. */
            fresh = fresh && tr_query_age_within(
                                 age, (TR_U32)(GetTickCount() - readAt));
            return tr_eject_end_text(
                kind, inst_pcie_unbound(before, named, fresh, pcie));
        }
        if (kind == TR_EJW_SERVICE && quit_asked()) {
            *quit = 1;
            return NULL;
        }
        Sleep(250);
    }
}

/* After an accepted eject: a steady reading, the port read again, and
 * record 24 section 5.4's advice (xhciinst.c's tb_after). */
static int ej_after(const EJREQ *q, int single)
{
    WALK w;
    unsigned char *b1 = NULL;
    unsigned char *b2 = NULL;
    TR_QUERY a1;
    TR_QUERY a2;
    NHI *one;
    int whole = 0;
    int walked = 0;
    int tries;
    int port;
    int others = 0;
    int i;
    int kind;
    TR_U32 usb3 = CM_ST_TUN_UNKNOWN;

    memset(&w, 0, sizeof(w));
    one = (NHI *)calloc(1, sizeof(NHI));
    if (one == NULL) {
        return INST_UNPLUG_CHECK;
    }
    for (tries = 0; tries < 3 && !whole; tries++) {
        free(b1);
        free(b2);
        b1 = b2 = NULL;
        walked = 0;
        if (!ej_query(q, &b1, &a1) || a1.EpochLo != q->EpochLo ||
            a1.EpochHi != q->EpochHi) {
            break;
        }
        walked = walk(&w);
        if (!walked || !ej_query(q, &b2, &a2)) {
            walked = 0;
            break;
        }
        whole = w.Bad == 0 && tr_query_same_content(&a1, &a2);
    }
    if (!walked) {
        free(b1);
        free(b2);
        free(w.N);
        free(one);
        return INST_UNPLUG_CHECK;
    }
    tr_copy(one->Id, q->NhiId, sizeof(one->Id));
    one->HaveQ = 1;
    one->Q = a2;
    one->R = a2.Rec;
    derive(&w, one, 1);
    port = walk_find_id(&w, q->PortId);
    if (port >= 0) {
        for (i = port + 1; i < w.Count; i++) {
            if (w.N[i].Parent != port || !dn_started(&w.N[i])) {
                continue;
            }
            if (tr_eq(w.N[i].Id, q->UnitId)) {
                kind = INST_UNPLUG_RESTARTED;
                goto done;
            }
            others = 1;
        }
    } else {
        whole = 0;
    }
    if (whole) {
        TR_U32 n = inst_get32(a2.Rec, CM_ST_O_ROUTER_COUNT);
        TR_U32 ports = inst_get32(a2.Rec, CM_ST_O_PORT_COUNT);
        TR_U32 active = inst_get32(a2.Rec, CM_ST_O_PORT_ACTIVE);
        TR_U32 r;
        TR_U32 j;
        int routers = 0;
        int portKnown = 0;
        /* The port must still be an active member of the set, as
         * xhciinst.c's tb_after requires (record 24 section 5.4). */
        for (j = 0; j < ports && j < CM_ST_MAX_PORTS; j++) {
            if ((active & (1UL << j)) != 0 &&
                inst_get32(a2.Rec, CM_ST_O_PORTS + 4 * j) == q->PortBdf) {
                portKnown = 1;
            }
        }
        for (r = 0; portKnown && r < n; r++) {
            const unsigned char *e = a2.Rec + CM_ST_HDR_BYTES + r * CM_ST_ENTRY_BYTES;
            if (inst_get32(e, CM_ST_E_BRIDGE) == q->PortBdf) {
                routers++;
                usb3 = (inst_get32(e, CM_ST_E_TUNNELS) >> 4) & 0xFUL;
            }
        }
        if (routers != 1) {
            usb3 = CM_ST_TUN_UNKNOWN;
        }
    }
    kind = inst_unplug_kind(whole, others, single, usb3);
done:
    free(b1);
    free(b2);
    free(w.N);
    free(one);
    return kind;
}

/* The identity of the incarnation an eject is about to stop (record 21
 * section 7.4, decision M16): its entry's serial in the marks answer of
 * the request's own query device, at the request's epoch. Have 0 when
 * the driver does not serve the answer, or the unit has no single entry. */
typedef struct _EJMARK {
    int Have;
    INST_U32 Serial;
} EJMARK;

static MK_MARKS ejMarks;

static void ej_mark_pre(const EJREQ *q, const WALK *w, int u, EJMARK *pre)
{
    int e;

    pre->Have = 0;
    if (!w->N[u].HasLoc || marks_read(q->QName, &ejMarks) != 1 ||
        ejMarks.EpochLo != q->EpochLo || ejMarks.EpochHi != q->EpochHi) {
        return;
    }
    e = tr_mark_find(&ejMarks, q->PortBdf, w->N[u].Bus, w->N[u].Addr, 0);
    if (e >= 0) {
        pre->Have = 1;
        pre->Serial = ejMarks.E[e].Serial;
    }
}

/* XhciCmEjectConfirm (cm_query.h CM_QC_*) for unit u of walk w, after the
 * tool's own successful CM_Request_Device_EjectA, with the shared eject
 * mutex held: the same incarnation's entry (pre: its serial, the request's
 * epoch) in the request's own NHI's marks answer with a departure pending,
 * waited for up to 3 s; the value written to that NHI's driver key, found
 * by its instance ID, only while absent or empty. Returns a line for the
 * answer, or NULL when there is nothing to say. Only an administrator
 * writes it. */
static const char *ej_mark_confirm(const EJREQ *q, const WALK *w, int u,
                                   const EJMARK *pre)
{
    unsigned char v[MK_QC_BYTES];
    BYTE old[64];
    char path[200];
    DWORD type;
    DWORD n;
    HKEY key;
    LONG r;
    int e = -1;
    int tries;
    int nhiNode = walk_find_id(w, q->NhiId);

    if (!pre->Have || nhiNode < 0 || w->N[nhiNode].Driver[0] == '\0') {
        return NULL;
    }
    for (tries = 0; tries < 30 && e < 0; tries++) {
        int a = marks_read(q->QName, &ejMarks);
        if (a == 1 && (ejMarks.EpochLo != q->EpochLo ||
                       ejMarks.EpochHi != q->EpochHi)) {
            /* The controller started again: not the departure stopped. */
            return "The Thunderbolt controller started again, so the eject "
                   "was not confirmed to it.";
        }
        if (a == 1) {
            e = tr_mark_find(&ejMarks, q->PortBdf, w->N[u].Bus, w->N[u].Addr,
                             1);
            if (e >= 0 && ejMarks.E[e].Serial != pre->Serial) {
                return "The device changed during the eject, so it was not "
                       "confirmed to the Thunderbolt driver.";
            }
        }
        if (e < 0) {
            Sleep(100);
        }
    }
    if (e < 0) {
        return "The Thunderbolt driver did not report the departure, so the "
               "eject was not confirmed to it.";
    }
    mk_confirm_build(v, &ejMarks, &ejMarks.E[e]);
    tr_sprintf(path, sizeof(path), "SYSTEM\\CurrentControlSet\\Control\\Class\\%s",
               w->N[nhiNode].Driver);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ | KEY_SET_VALUE,
                      &key) != ERROR_SUCCESS) {
        return "The eject could not be confirmed to the Thunderbolt driver.";
    }
    n = sizeof(old);
    r = RegQueryValueExA(key, CM_QC_VALUE, NULL, &type, old, &n);
    if (!(r == ERROR_FILE_NOT_FOUND || (r == ERROR_SUCCESS && n == 0))) {
        /* Another confirmation waits for the driver (the mark service's,
         * say): nothing is written over it. */
        RegCloseKey(key);
        return NULL;
    }
    r = RegSetValueExA(key, CM_QC_VALUE, 0, REG_BINARY, v, MK_QC_BYTES);
    RegCloseKey(key);
    return r == ERROR_SUCCESS
               ? "The eject was confirmed to the Thunderbolt driver."
               : "The eject could not be confirmed to the Thunderbolt driver.";
}

/* ---- NT: a unit not marked removable (record 24 section 7.2) ------------- */

typedef BOOL (WINAPI *PFN_OPENTOKEN)(HANDLE, DWORD, PHANDLE);
typedef BOOL (WINAPI *PFN_TOKENINFO)(HANDLE, int, LPVOID, DWORD, PDWORD);
typedef BOOL (WINAPI *PFN_CHECKMEMBER)(HANDLE, PSID, PBOOL);
typedef BOOL (WINAPI *PFN_ALLOCSID2)(PSID_IDENTIFIER_AUTHORITY, BYTE, DWORD,
                                     DWORD, DWORD, DWORD, DWORD, DWORD, DWORD,
                                     DWORD, PSID *);
typedef PVOID (WINAPI *PFN_FREESID2)(PSID);
#define TR_TOKEN_ELEVATION  20      /* TokenElevation (Vista and later) */

/* Vista and later: 1 elevated, 0 not, -1 not read. */
static int ej_elevated_token(void)
{
    HMODULE adv = GetModuleHandleA("advapi32.dll");
    PFN_OPENTOKEN openToken = (PFN_OPENTOKEN)proc(adv, "OpenProcessToken");
    PFN_TOKENINFO tokenInfo = (PFN_TOKENINFO)proc(adv, "GetTokenInformation");
    HANDLE token;
    DWORD elevated = 0;
    DWORD n = 0;
    int r = -1;

    if (openToken == NULL || tokenInfo == NULL ||
        !openToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        return -1;
    }
    if (tokenInfo(token, TR_TOKEN_ELEVATION, &elevated, sizeof(elevated), &n) &&
        n == sizeof(elevated)) {
        r = elevated != 0;
    }
    CloseHandle(token);
    return r;
}

/* 0 on Vista and later when this process's token is not elevated, so the
 * fallback's right is known to be missing; otherwise 1, Windows' answer
 * deciding. */
static int ej_may_remove(void)
{
    return !envNt || envMajor < 6 || ej_elevated_token() != 0;
}

/* NT: 1 when this process runs with an administrator's rights (Vista and
 * 7: elevated; 2000 and XP: a member of Administrators); 1 too when it
 * cannot be read, Windows' answer then deciding. */
static int ej_is_admin(void)
{
    HMODULE adv;
    PFN_CHECKMEMBER check;
    PFN_ALLOCSID2 allocSid;
    PFN_FREESID2 freeSid;
    SID_IDENTIFIER_AUTHORITY ntAuth = SECURITY_NT_AUTHORITY;
    PSID admins = NULL;
    BOOL member = FALSE;
    int r = 1;

    if (!envNt) {
        return 1;
    }
    if (envMajor >= 6) {
        return ej_elevated_token() != 0;
    }
    adv = GetModuleHandleA("advapi32.dll");
    check = (PFN_CHECKMEMBER)proc(adv, "CheckTokenMembership");
    allocSid = (PFN_ALLOCSID2)proc(adv, "AllocateAndInitializeSid");
    freeSid = (PFN_FREESID2)proc(adv, "FreeSid");
    if (check == NULL || allocSid == NULL || freeSid == NULL) {
        return 1;
    }
    if (allocSid(&ntAuth, 2, SECURITY_BUILTIN_DOMAIN_RID,
                 DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &admins)) {
        if (check(NULL, admins, &member)) {
            r = member != FALSE;
        }
        freeSid(admins);
    }
    return r;
}

/* CM_Query_And_Remove_SubTreeW, its veto name in the ANSI code page, the
 * flags as inst_removal_retry says. */
static DWORD ej_query_and_remove(DWORD dn, ULONG *veto, char *name, int cap)
{
    WCHAR wide[MAX_PATH];
    ULONG flags = INST_REMOVE_UI_NOT_OK | INST_REMOVE_NO_RESTART;
    DWORD cr;

    for (;;) {
        /* Zeroed whole, so an answer left unterminated ends at the zeros. */
        *veto = 0;
        memset(wide, 0, sizeof(wide));
        cr = api.QueryAndRemove(dn, veto, wide, MAX_PATH, flags);
        if (!inst_removal_retry(cr, flags)) {
            break;
        }
        flags = INST_REMOVE_UI_NOT_OK;
    }
    wide[MAX_PATH - 1] = 0;
    memset(name, 0, (size_t)cap);
    if (WideCharToMultiByte(CP_ACP, 0, wide, -1, name, cap, NULL, NULL) == 0) {
        name[0] = '\0';
    }
    name[cap - 1] = '\0';
    return cr;
}

/* The outcome of a unit's eject on NT after CM_Request_Device_EjectA
 * answered *cr and *veto (through tr_eject_cr): that answer, or for a unit
 * not marked removable the fallback's (*notRemovable set) or the re-plug
 * refusal. *cr, *veto and vetoName end as the answer read. */
static int ej_nt_answer(DWORD dn, int capsKnown, ULONG caps, DWORD *cr,
                        ULONG *veto, char *vetoName, const char **text,
                        int *withName, int *notRemovable)
{
    int notMarked = inst_unit_not_marked(capsKnown, caps);
    int step = inst_eject_nt_step(*cr, *veto, notMarked,
                                  notMarked ? ej_may_remove() : 1);

    *notRemovable = 0;
    if (step == INST_NT_ADMIN) {
        *withName = 0;
        *text = inst_admin_text();
        return INST_EJ_RIGHTS;
    }
    if (step != INST_NT_FALLBACK) {
        return inst_eject_nt(*cr, *veto, text, withName);
    }
    /* The same query-remove and remove an eject runs, by the routine that
     * makes them for any device; a veto still stops it. */
    *notRemovable = 1;
    if (api.QueryAndRemove == NULL) {
        *cr = INST_CR_CALL_NOT_IMPLEMENTED;
        *veto = 0;
    } else {
        *cr = ej_query_and_remove(dn, veto, vetoName, MAX_PATH);
        *cr = tr_eject_cr(*cr, *veto);
    }
    return inst_eject_nt_removal(*cr, *veto, text, withName);
}

/* ---- NT: the stop with administrator rights (record 25 section 6.6) ---- */

#define TR_ELEV_WAIT_MS     300000UL

static int ejElevBusy;      /* an elevated stop is being waited for      */
static int ejElevQuit;      /* the program was asked to end meanwhile    */

static BOOL CALLBACK elev_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG:
        SetDlgItemTextA(dlg, IDC_ELEV_TEXT, (const char *)lp);
        if (envMajor >= 6) {
            /* BCM_SETSHIELD: the button starts an elevation. */
            SendDlgItemMessageA(dlg, IDOK, 0x160C, 0, 1);
        }
        SetForegroundWindow(dlg);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL) {
            EndDialog(dlg, LOWORD(wp));
            return TRUE;
        }
        break;
    }
    return FALSE;
}

/* 1 when the user asked for the stop with administrator rights. */
static int ej_elev_ask(HWND owner, const EJREQ *q)
{
    char text[512];

    tr_sprintf(text, sizeof(text), "%s\n\n%s", q->Desc, tr_elev_question());
    return DialogBoxParamA(hInst, MAKEINTRESOURCEA(IDD_ELEVATE), owner,
                           (DLGPROC)elev_proc, (LPARAM)text) == IDOK;
}

/* What an elevated run of this program came to (elev_launch). */
typedef struct _ELEVRUN {
    int Launched;
    DWORD Err;
    int Finished;
    DWORD ExitCode;
    int HaveAnswer;
    int AnswerCode;
    char Msg[TR_RES_BYTES + 1];
} ELEVRUN;

/* Starts this program elevated with the arguments pre, /result <section>
 * and post, waits for it with the window answering, and reads its answer
 * from the section this run created. No file is written or read, so the
 * elevated run touches nothing a user could plant. A quit during the wait
 * (Exit, or an installer) ends the wait at once; ejElevQuit is then set
 * and the quit posted again. The stop of section 6.6 and the levels of
 * section 7.5 both start their elevated runs here. */
static void elev_launch_req(HWND owner, const char *pre, const char *post,
                            const char *request, ELEVRUN *r)
{
    static char answer[TR_RES_BYTES + 1];
    SHELLEXECUTEINFOA se;
    TR_SA sa;
    HANDLE sec;
    void *view;
    char name[64];
    char exe[MAX_PATH];
    char args[INST_ID_CHARS + 160];
    int quitCode = 0;
    DWORD sectionBytes = request != NULL ? TRS_REQ_BYTES : TR_RES_BYTES;

    memset(r, 0, sizeof(*r));
    r->ExitCode = INST_EXIT_FAILED;
    ejElevQuit = 0;
    if (GetModuleFileNameA(NULL, exe, sizeof(exe)) == 0) {
        r->Err = GetLastError();
        return;
    }
    tr_sprintf(name, sizeof(name), TR_RES_PREFIX "%lu-%lu",
               (unsigned long)GetCurrentProcessId(),
               (unsigned long)GetTickCount());
    /* The user and SYSTEM and the Administrators, who may be another
     * account under XP's Run As, may write it. */
    make_sa(&sa, 0x0001 /* SECTION_QUERY */);
    SetLastError(0);
    sec = CreateFileMappingA(INVALID_HANDLE_VALUE, sa.Ok ? &sa.Sa : NULL,
                             PAGE_READWRITE, 0, sectionBytes, name);
    if (sec == NULL || GetLastError() == ERROR_ALREADY_EXISTS) {
        r->Err = sec == NULL ? GetLastError() : ERROR_ALREADY_EXISTS;
        if (sec != NULL) {
            CloseHandle(sec);
        }
        return;
    }
    view = MapViewOfFile(sec, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, sectionBytes);
    if (view == NULL) {
        r->Err = GetLastError();
        CloseHandle(sec);
        return;
    }
    memset(view, 0, sectionBytes);
    /* The Settings window's request rides in the section, never on the
     * command line (record 25 section 22): checked to fit by its maker. */
    if (request != NULL && strlen(request) < sectionBytes) {
        memcpy(view, request, strlen(request) + 1);
    }
    tr_sprintf(args, sizeof(args), "%s /result %s%s", pre, name, post);
    memset(&se, 0, sizeof(se));
    se.cbSize = sizeof(se);
    se.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
    se.hwnd = owner;
    se.lpVerb = "runas";
    se.lpFile = exe;
    se.lpParameters = args;
    se.nShow = SW_SHOWNORMAL;
    ejElevBusy = 1;
    if (ShellExecuteExA(&se) && se.hProcess != NULL) {
        DWORD start = GetTickCount();
        r->Launched = 1;
        while (!r->Finished && !ejElevQuit) {
            DWORD w;
            MSG m;
            DWORD spent = GetTickCount() - start;
            if (spent >= TR_ELEV_WAIT_MS) {
                break;
            }
            w = MsgWaitForMultipleObjects(1, &se.hProcess, FALSE,
                                          TR_ELEV_WAIT_MS - spent, QS_ALLINPUT);
            if (w == WAIT_OBJECT_0) {
                r->Finished = 1;
                break;
            }
            if (w != WAIT_OBJECT_0 + 1) {
                break;
            }
            while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) {
                if (m.message == WM_QUIT) {
                    ejElevQuit = 1;
                    quitCode = (int)m.wParam;
                    break;
                }
                TranslateMessage(&m);
                DispatchMessageA(&m);
            }
        }
        if (r->Finished && !GetExitCodeProcess(se.hProcess, &r->ExitCode)) {
            r->ExitCode = INST_EXIT_FAILED;
        }
        CloseHandle(se.hProcess);
    } else {
        r->Err = GetLastError();
    }
    ejElevBusy = 0;
    if (r->Finished) {
        memcpy(answer, view, TR_RES_BYTES);
        answer[TR_RES_BYTES] = '\0';
        r->HaveAnswer = tr_res_read_answer(answer, &r->AnswerCode, r->Msg,
                                           sizeof(r->Msg));
    }
    UnmapViewOfFile(view);
    CloseHandle(sec);
    if (ejElevQuit) {
        PostQuitMessage(quitCode);
    }
}

static void elev_launch(HWND owner, const char *pre, const char *post,
                        ELEVRUN *r)
{
    elev_launch_req(owner, pre, post, NULL, r);
}

/* The stop of section 6.6 with administrator rights: /eject id=, /result
 * and /confirmed. XHCIINST's exit code, the text in msg. */
static int ej_elev_run(HWND owner, const EJREQ *q, char *msg, size_t cap)
{
    static ELEVRUN r;
    char digest[TR_DIGEST_CHARS];
    char pre[INST_ID_CHARS + 32];
    char post[TR_DIGEST_CHARS + 16];

    tr_res_digest((const char (*)[TR_ID_CHARS])q->Devs, q->DevCount, digest);
    tr_sprintf(pre, sizeof(pre), "/eject \"id=%s\"", q->UnitId);
    tr_sprintf(post, sizeof(post), " /confirmed %s", digest);
    elev_launch(owner, pre, post, &r);
    if (ejElevQuit) {
        msg[0] = '\0';
        return INST_EXIT_REFUSED;
    }
    return tr_elev_result(r.Launched, r.Err, r.Finished, r.ExitCode,
                          r.HaveAnswer, r.AnswerCode, r.Msg, msg, cap);
}

/* The elevated run's answer, into the window's section by its name; 0
 * when there is none to write to. */
static int elev_child_answer(int code, const char *text)
{
    static char buf[TR_RES_BYTES];
    HANDLE sec;
    void *view;
    size_t n = tr_res_answer(code, text, buf, sizeof(buf));

    if (n == 0) {
        return 0;
    }
    sec = OpenFileMappingA(FILE_MAP_WRITE, FALSE, opts.ResultName);
    if (sec == NULL) {
        return 0;
    }
    view = MapViewOfFile(sec, FILE_MAP_WRITE, 0, 0, TR_RES_BYTES);
    if (view == NULL) {
        CloseHandle(sec);
        return 0;
    }
    memcpy(view, buf, n + 1);
    UnmapViewOfFile(view);
    CloseHandle(sec);
    return 1;
}

/* ======================================================================== */
/* The logging level dialog (record 25 section 7.5)                         */
/* ======================================================================== */

/* 1 when writing the levels needs this program started with
 * administrator rights: NT, and this process no administrator. 98 SE and
 * ME, and an administrator, write directly. */
static int lv_need_elev(void)
{
    return envNt && !ej_is_admin();
}

typedef BOOL (WINAPI *PFN_LOOKUPPRIV)(LPCSTR, LPCSTR, PLUID);
typedef BOOL (WINAPI *PFN_ADJUSTPRIV)(HANDLE, BOOL, PTOKEN_PRIVILEGES, DWORD,
                                      PTOKEN_PRIVILEGES, PDWORD);

/* Restarts Windows; on NT with the shutdown right enabled first. 0 with
 * the error when Windows refused. */
static int lv_restart(DWORD *err)
{
    *err = 0;
    if (envNt) {
        HMODULE adv = GetModuleHandleA("advapi32.dll");
        PFN_OPENTOKEN openToken = (PFN_OPENTOKEN)proc(adv, "OpenProcessToken");
        PFN_LOOKUPPRIV lookup = (PFN_LOOKUPPRIV)proc(adv, "LookupPrivilegeValueA");
        PFN_ADJUSTPRIV adjust = (PFN_ADJUSTPRIV)proc(adv, "AdjustTokenPrivileges");
        HANDLE token;
        TOKEN_PRIVILEGES tp;
        if (openToken != NULL && lookup != NULL && adjust != NULL &&
            openToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY,
                      &token)) {
            memset(&tp, 0, sizeof(tp));
            tp.PrivilegeCount = 1;
            tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
            if (lookup(NULL, "SeShutdownPrivilege", &tp.Privileges[0].Luid)) {
                adjust(token, FALSE, &tp, 0, NULL, NULL);
            }
            CloseHandle(token);
        }
    }
    /* SHTDN_REASON_MAJOR_APPLICATION | MINOR_RECONFIG | FLAG_PLANNED; 98
     * SE and ME ignore it. */
    if (!ExitWindowsEx(EWX_REBOOT, 0x80040004UL)) {
        *err = GetLastError();
        return 0;
    }
    return 1;
}

/* The driver whose level a tree node belongs to: an xhci98 controller's,
 * an NHI's; -1 for any other node. A Driver log node answers its
 * parent's. */
static int lv_driver_of_node(int i)
{
    if (i < 0 || i >= tnCount) {
        return -1;
    }
    switch (tn[i].Kind) {
    case K_CTRL:
        return uc[tn[i].A].Ours ? TR_LV_XHCI98
               : uc[tn[i].A].Drv == TR_DRV_EHCI ? TR_LV_EHCI : -1;
    case K_NHI:
        return TR_LV_XHCICM;
    case K_LOG:
        /* A Driver log node: its controller's or its NHI's driver. */
        return tn[i].B == LOG_CM     ? TR_LV_XHCICM
               : tn[i].B == LOG_EHCI ? TR_LV_EHCI
                                     : TR_LV_XHCI98;
    }
    return -1;
}

/* A tree node that is a UAS drive (its devnode bound to xhciuas): its
 * right-click opens its two settings (task 49.38). */
static int set_uas_node(int i)
{
    return i >= 0 && i < tnCount && tn[i].Kind == K_DEV && tn[i].Dn >= 0 &&
           tr_eq(gw.N[tn[i].Dn].Service, "rdcuas");
}

static void refresh_window(void);

static int lvFocus = -1;    /* the driver the dialog was opened for, or -1 */
/* NT 3.1 to 4.0, a driver with no hosted device: the level lv_fill
 * checked for it (-1 for none), what Set compares the choice with, not
 * the registry read again (another writer may have changed it since). */
static int lvShown[TR_LV_DRIVERS];

/* The dialog's contents from the registry as it is now. */
static void lv_fill(HWND dlg)
{
    static char text[TR_DETAIL_BYTES];
    TR_TEXT t;
    int d;
    int lv;
    int need = lv_need_elev();

    /* The devices of the model the window shows, their values read now. */
    tr_text_init(&t, text, sizeof(text));
    lv_block(&t);
    SetDlgItemTextA(dlg, IDC_LV_LIST, text);
    for (d = 0; d < TR_LV_DRIVERS; d++) {
        char now[160];
        int common;
        int k;
        TR_LEVEL ls[TR_MAX_CTRL];
        for (k = 0; k < lvCount[d]; k++) {
            ls[k] = lvDev[d][k].L;
        }
        common = tr_level_common(ls, lvCount[d], &lv);
        lvShown[d] = -1;
        if (lvCount[d] == 0 && legacy_nt()) {
            /* NT 3.1 to 4.0: the level is the machine-wide value alone,
             * set with or without a hosted device (design record 0286),
             * read as the drivers read it; another type or a value not
             * read checks no level. */
            TR_RVAL m;
            TR_LEVEL ml;
            char line[96];
            lv_machine(d, &m);
            tr_level_legacy_shown(&m, &ml);
            common = ml.Level >= 0;
            lv = ml.Level;
            lvShown[d] = lv;
            tr_level_line(d, &ml, line, sizeof(line));
            tr_sprintf(now, sizeof(now), "Now: %s", line);
        } else if (lvCount[d] == 0) {
            tr_copy(now, d == TR_LV_XHCI98 ? "No controller is driven by rdcuxhci."
                         : d == TR_LV_EHCI ? "No controller is driven by rdcuehci."
                                           : "No host interface is driven by rdcucm.",
                    sizeof(now));
        } else if (common) {
            tr_sprintf(now, sizeof(now), "Now: %d - %s", lv,
                       tr_level_text((TR_U32)lv));
        } else if (lvCount[d] == 1) {
            char line[96];
            tr_level_line(d, &lvDev[d][0].L, line, sizeof(line));
            tr_sprintf(now, sizeof(now), "Now: %s", line);
        } else {
            tr_copy(now, "Now: not the same on every device (the list above).",
                    sizeof(now));
        }
        SetDlgItemTextA(dlg, IDC_LV_NOW(d), now);
        for (k = 0; k <= TR_LV_MAX; k++) {
            char label[64];
            int id = IDC_LV_R(d) + k;
            tr_sprintf(label, sizeof(label), "%s%d - %s",
                       d == TR_LV_XHCI98 && k == 0 ? "&" : "", k,
                       tr_level_text((TR_U32)k));
            SetDlgItemTextA(dlg, id, label);
            CheckDlgButton(dlg, id, common && lv == k ? BST_CHECKED
                                                      : BST_UNCHECKED);
            EnableWindow(GetDlgItem(dlg, id), lvCount[d] > 0 || legacy_nt());
        }
    }
    SetDlgItemTextA(dlg, IDOK, need ? "Set as administrator..." : "Set");
    if (envMajor >= 6) {
        /* BCM_SETSHIELD: the button starts an elevation. */
        SendDlgItemMessageA(dlg, IDOK, 0x160C, 0, need ? 1 : 0);
    }
}

/* The level checked for driver d, or -1. */
static int lv_checked(HWND dlg, int d)
{
    int k;

    for (k = 0; k <= TR_LV_MAX; k++) {
        if (IsDlgButtonChecked(dlg, IDC_LV_R(d) + k) == BST_CHECKED) {
            return k;
        }
    }
    return -1;
}

/* Set: the levels checked that differ from what every device reads now,
 * written directly or by an elevated run; then the offer of a restart. */
static void lv_apply(HWND dlg)
{
    static ELEVRUN r;
    char msg[TR_RES_BYTES + 256];
    int want[TR_LV_DRIVERS];
    int d;
    int any = 0;
    int code;
    int confirmed = 1;      /* the outcome is the writer's own answer */

    if (ejElevBusy) {
        MessageBoxA(dlg, "Another change with administrator rights is "
                    "running; try again when it has finished.",
                    "Logging level", MB_OK | MB_ICONINFORMATION);
        return;
    }
    for (d = 0; d < TR_LV_DRIVERS; d++) {
        int lv;
        int k;
        TR_LEVEL ls[TR_MAX_CTRL];
        int c = lv_checked(dlg, d);
        for (k = 0; k < lvCount[d]; k++) {
            ls[k] = lvDev[d][k].L;
        }
        want[d] = -1;
        if (c >= 0 && lvCount[d] == 0 && legacy_nt()) {
            /* only a level changed from the one lv_fill showed: a group
             * left as it was is not written, so an untouched rdcuxhci or
             * rdcuehci group never asks a second level of the value the
             * two share */
            want[d] = tr_level_legacy_want(lvShown[d], c);
            any |= want[d] >= 0;
        } else if (c >= 0 && lvCount[d] > 0 &&
            !(tr_level_common(ls, lvCount[d], &lv) && lv == c)) {
            want[d] = c;
            any = 1;
        }
    }
    if (!any) {
        MessageBoxA(dlg, "Every device already has the level chosen; nothing "
                    "was changed.", "Logging level", MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (lv_need_elev()) {
        char pre[64];
        TR_TEXT t;
        tr_text_init(&t, pre, sizeof(pre));
        tr_put(&t, "/setlevel");
        for (d = 0; d < TR_LV_DRIVERS; d++) {
            if (want[d] >= 0) {
                tr_printf(&t, " %s=%d", tr_level_driver(d), want[d]);
            }
        }
        elev_launch(dlg, pre, "", &r);
        if (ejElevQuit) {
            EndDialog(dlg, IDCANCEL);
            return;
        }
        code = tr_level_elev_result(r.Launched, r.Err, r.Finished, r.ExitCode,
                                    r.HaveAnswer, r.AnswerCode, r.Msg, msg,
                                    sizeof(msg));
        confirmed = r.Finished && r.HaveAnswer &&
                    (DWORD)r.AnswerCode == r.ExitCode;
    } else {
        HCURSOR old = SetCursor(LoadCursor(NULL, IDC_WAIT));
        code = lv_set(want, msg, sizeof(msg));
        SetCursor(old);
    }
    lv_fill(dlg);
    /* lv_set answers 2 only when it wrote something and failed elsewhere;
     * an elevated run that did not answer is not known to have written. */
    if (confirmed && (code == INST_EXIT_DONE || code == INST_EXIT_FAILED)) {
        /* Something was written: the drivers take it at their next
         * start. */
        char ask[TR_RES_BYTES + 512];
        if (code == INST_EXIT_DONE) {
            tr_sprintf(ask, sizeof(ask), "%s\n\n%s", msg,
                       tr_level_restart_question());
        } else {
            tr_sprintf(ask, sizeof(ask), "%s\n\nWhat was written takes effect "
                       "after a restart. Restart Windows now?", msg);
        }
        if (MessageBoxA(dlg, ask, "Logging level",
                        MB_YESNO | (code == INST_EXIT_DONE ? MB_ICONQUESTION
                                                           : MB_ICONWARNING)) ==
            IDYES) {
            DWORD err;
            if (!lv_restart(&err)) {
                tr_sprintf(msg, sizeof(msg), "Windows did not restart (error "
                           "%lu). Restart it from the Start menu.",
                           (unsigned long)err);
                MessageBoxA(dlg, msg, "Logging level", MB_OK | MB_ICONWARNING);
            }
        }
        return;
    }
    MessageBoxA(dlg, msg, "Logging level", MB_OK | MB_ICONWARNING);
}

static BOOL CALLBACK level_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)lp;
    switch (msg) {
    case WM_INITDIALOG:
        SendDlgItemMessageA(dlg, IDC_LV_LIST, WM_SETFONT, (WPARAM)hFixed, 0);
        /* The old resource compilers truncate control text at 256. */
        SetDlgItemTextA(dlg, IDC_LV_NOTE,
            "1, normal, keeps the log, the counters and the port status "
            "changes; 2, diagnostic, adds memory addresses, for a maintainer's "
            "report. A machine-wide RdcUsbLogVerbosity sets rdcuxhci and "
            "rdcuehci both. Each driver reads its level when it starts: a new "
            "level takes effect after a restart.");
        lv_fill(dlg);
        if (lvFocus >= 0 && lvCount[lvFocus] > 0) {
            int c = lv_checked(dlg, lvFocus);
            SetFocus(GetDlgItem(dlg, IDC_LV_R(lvFocus) +
                                         (c >= 0 ? c : TR_LV_DEFAULT)));
            return FALSE;
        }
        /* Not the list, which an edit control selects whole on focus. */
        SetFocus(GetDlgItem(dlg, IDOK));
        return FALSE;
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            lv_apply(dlg);
            return TRUE;
        }
        if (LOWORD(wp) == IDCANCEL) {
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

/* The Logging level dialog, opened for driver focus (TR_LV_XHCI98 or
 * TR_LV_XHCICM) or for none (-1): from the View menu, a controller's or
 * an NHI's right-click, and a Driver log node's (lv_driver_of_node). */
static void level_dialog(HWND owner, int focus)
{
    lvFocus = focus;
    DialogBoxA(hInst, MAKEINTRESOURCEA(IDD_LEVEL), owner, (DLGPROC)level_proc);
    /* The tree's details show each device's level. */
    if (hMain != NULL) {
        refresh_window();
        /* The rebuilt tree takes the keyboard again (98 SE left it
         * nowhere after the dialog). */
        if (hTree != NULL) {
            SetFocus(hTree);
        }
    }
}

/* /setlevel xhci98=<n> xhcicm=<n>: the levels written once, then exit; the
 * elevated run the dialog starts, or a command line's. It reads only its
 * own arguments, checked by tr_parse_args, and writes only the two values
 * into the driver keys of the devices its own walk finds. */
static int run_setlevel(void)
{
    char msg[TR_RES_BYTES];
    int d;
    int code;

    for (d = 0; d < TR_LV_DRIVERS; d++) {
        if (opts.Level[d] < -1 || opts.Level[d] > TR_LV_MAX) {
            return INST_EXIT_REFUSED;
        }
    }
    if (!walk(&gw)) {
        gw.Count = 0;
        tr_copy(msg, "The device tree could not be read; nothing was changed.",
                sizeof(msg));
        code = INST_EXIT_REFUSED;
    } else {
        code = lv_set(opts.Level, msg, sizeof(msg));
    }
    if (opts.Result && elev_child_answer(code, msg)) {
        return code;
    }
    say(msg, code != INST_EXIT_DONE);
    return code;
}

/* ======================================================================== */
/* The Settings window and /set (record 25 section 22, task 47.35)          */
/* ======================================================================== */

/* src\xhci_psw.c's and src\xhci_pirq.c's gates, built into this program
 * as Setup builds the first (xhciinst\build.cmd): their own headers carry
 * the driver's compatibility types. */
unsigned long XhciPswGate(unsigned long vendorDevice);
unsigned long XhciPswIntel(unsigned long vendorDevice);
unsigned long XhciPswBoardRefused(unsigned long subsystem);
unsigned long XhciPirqReviewed(unsigned long xhciId);
unsigned long XhciPirqNoRouteListed(unsigned long xhciId,
                                    unsigned long subsystem);

#define SET_PARAM_CHARS     2048
#define SET_PEND_MAX        160     /* every row (task 49.38) */

static TRS_ENV setEnv;

/* The changes written in this run of the program that a restart has not
 * yet applied (record 25 section 22: never claimed in force). */
static const TRS_ROW *setPend[SET_PEND_MAX];
static int setPendN;

/* A driver tab's driver (TR_LV_*): design record 0255 adds rdcuehci's. */
static int set_tab_driver(int tab)
{
    return tab == TRS_TAB_CLASS ? SET_CLASS
         : tab == TRS_TAB_NET ? SET_NET
         : tab == TRS_TAB_CM ? TR_LV_XHCICM
         : tab == TRS_TAB_EHCI ? TR_LV_EHCI : TR_LV_XHCI98;
}

static int set_driver_of(const TRS_ROW *r)
{
    if (trs_drive_row(r)) {
        return SET_UAS;
    }
    return set_tab_driver(r->Tab);
}

static int set_ids_have(const char *multi, DWORD bytes, const char *prefix)
{
    const char *p = multi;

    while (p < multi + bytes && *p != '\0') {
        if (inst_starts(p, prefix)) {
            return 1;
        }
        p += strlen(p) + 1;
    }
    return 0;
}

static int set_key_exists(const char *path)
{
    HKEY k;

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_QUERY_VALUE, &k) !=
        ERROR_SUCCESS) {
        return 0;
    }
    RegCloseKey(k);
    return 1;
}

/* One value as a raw reading. */
static void set_raw_at(HKEY root, const char *path, const char *name,
                        const TRS_ROW *row, TRS_RAW *v)
{
    HKEY k;
    DWORD type = 0;
    BYTE data[INST_TEXT_CHARS + 2];
    DWORD n = sizeof(data) - 1;
    LONG r;

    v->State = TRS_RAW_UNREAD;
    v->Value = 0;
    v->IsText = 0;
    v->Text[0] = '\0';
    memset(data, 0, sizeof(data));
    r = RegOpenKeyExA(root, path, 0, KEY_QUERY_VALUE, &k);
    if (r == ERROR_FILE_NOT_FOUND) {
        v->State = TRS_RAW_ABSENT;
        return;
    }
    if (r != ERROR_SUCCESS) {
        return;
    }
    r = RegQueryValueExA(k, name, NULL, &type, data, &n);
    RegCloseKey(k);
    /* The pure half (tr_set.c): a zero-length REG_NONE is absent; a
     * four-byte REG_BINARY is the number on the rows whose consumers read
     * it so, and another type on the rest (design record 0252). */
    {
        int outcome = r == ERROR_SUCCESS ? TRS_Q_OK
                    : r == ERROR_FILE_NOT_FOUND ? TRS_Q_NOT_FOUND
                    : r == ERROR_MORE_DATA ? TRS_Q_MORE_DATA : TRS_Q_ERROR;
        if (row == NULL) {
            trs_raw_from_query(outcome, type, n, data, v);
        } else {
            trs_raw_from_query_row(row, outcome, type, n, data, v);
        }
    }
}

static void set_raw_row(const char *path, const char *name,
                        const TRS_ROW *row, TRS_RAW *v)
{
    set_raw_at(HKEY_LOCAL_MACHINE, path, name, row, v);
}

static void set_raw(const char *path, const char *name, TRS_RAW *v)
{
    const TRS_ROW *r = trs_row_find(name);
    set_raw_row(path, name, r, v);
}

#define SET_PRINT_KEY "SYSTEM\\CurrentControlSet\\Control\\Print\\Monitors\\USB Printer Port (RDC)"
#define SET_HID_SERVICE "SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Drivers\\rdcuhdu"
#define SET_BOOT_KEY "SYSTEM\\CurrentControlSet\\Services\\rdcuboot\\Parameters"
#define SET_EHCI_KEY "SYSTEM\\CurrentControlSet\\Services\\rdcuehci"
#define SET_HELPER_KEY "SYSTEM\\CurrentControlSet\\Services\\rdcuhlpr\\Parameters"

/* The key a fixed-place row lives in. */
static const char *set_fixed_key(const TRS_ROW *r)
{
    if (trs_loc(r) == TRS_LOC_PRINT) {
        return SET_PRINT_KEY;
    }
    if (trs_loc(r) == TRS_LOC_HID_POLL) {
        return SET_HID_SERVICE;
    }
    if (trs_loc(r) == TRS_LOC_BOOT) {
        return SET_BOOT_KEY;
    }
    if (trs_loc(r) == TRS_LOC_MACHINE || trs_loc(r) == TRS_LOC_CM_MACHINE) {
        return TR_LV_MACHINE_KEY;   /* design record 0249 */
    }
    return trs_loc(r) == TRS_LOC_PFW ? INST_PFW_VXD_KEY : INST_MK_PARAMS_KEY;
}

/* A row read and written per device: a controller's driver key, or since
 * task 49.38 one UAS drive's own key. */
static int set_drvlike(const TRS_ROW *r)
{
    return trs_loc(r) == TRS_LOC_DRIVER || trs_drive_row(r) ||
           trs_loc(r) == TRS_LOC_CTRL || trs_loc(r) == TRS_LOC_ADAPTER ||
           trs_loc(r) == TRS_LOC_CLASS || trs_loc(r) == TRS_LOC_USBSTOR;
}

/* Task 50.34: whether the port switchover can apply to devnode d's
 * controller by its identity (trs_ready_applies): an Intel controller, the
 * board's subsystem in its hardware id and not the excluded one, and
 * listed, or with XhciIntelPortSwitch 2 in force for it - read as the
 * driver reads it, the machine-wide value first in any type, else its own
 * key's. Nothing is read for a controller that is not Intel's. */
static int dn_psw_applies(const DNODE *d)
{
    INST_U32 vd;
    TR_U32 ss = 0;
    TRS_RAW v;
    char path[300];
    int haveSs;
    int listed;
    int override2 = 0;

    if (!inst_pci_vendev(first_hw(d), &vd) ||
        !XhciPswIntel((unsigned long)vd)) {
        return 0;
    }
    haveSs = trs_subsys(first_hw(d), &ss);
    listed = XhciPswGate((unsigned long)vd) != 0;
    if (!listed) {
        set_raw(TR_LV_MACHINE_KEY, "RdcUsbIntelPortSwitch", &v);
        if (v.State != TRS_RAW_DWORD && v.State != TRS_RAW_OTHER) {
            driver_key_path(d, path, sizeof(path));
            set_raw(path, "RdcUsbIntelPortSwitch", &v);
        }
        override2 = v.State == TRS_RAW_DWORD && v.Value == 2UL;
    }
    return trs_ready_applies(1, listed, haveSs,
                             haveSs && XhciPswBoardRefused((unsigned long)ss)
                                           != 0,
                             override2);
}

/* Task 50.34: whether device k of driver d takes row r - every one, but
 * for a controller's own row (XhciIntelPortSwitchReady) only a controller
 * the switchover can apply to (dn_psw_applies), and no other controller's
 * key is read or written for it. */
static int set_native_uas(const DNODE *d);

static int set_usbstor_path(const DNODE *dn, char *path, size_t cap)
{
    const char *id = dn->Hw;
    unsigned i;
    char pair[9];
    const char hex[] = "0123456789abcdefABCDEF";

    if (legacy_nt() || (!envNt && envMinor == 0) || !set_native_uas(dn) ||
        !inst_starts(id, "USB\\VID_") || strlen(id) < 21 ||
        !inst_starts(id + 12, "&PID_") ||
        (id[21] != '\0' && id[21] != '&' && id[21] != '\\')) {
        return 0;
    }
    for (i = 0; i < 8; i++) {
        char c = id[(i < 4 ? 8 : 13) + i];

        if (strchr(hex, c) == NULL) {
            return 0;
        }
        pair[i] = c >= 'a' && c <= 'f' ? (char)(c - 'a' + 'A') : c;
    }
    pair[8] = '\0';
    tr_sprintf(path, cap, "SYSTEM\\CurrentControlSet\\Control\\usbstor\\%s",
               pair);
    return 1;
}

static int set_hid_device_setting(const TRS_ROW *r)
{
    return tr_eq(r->Name, "RdcUsbHidTouchHoldTime") ||
           tr_eq(r->Name, "RdcUsbHidMouseInterval");
}

static int set_class_takes(const TRS_ROW *r, const DNODE *dn)
{
    const char *service = trs_class_service(r);

    if (trs_loc(r) == TRS_LOC_USBSTOR) {
        char path[TRS_DEST_CHARS];
        return set_usbstor_path(dn, path, sizeof(path));
    }
    if (service == NULL || trs_loc(r) == TRS_LOC_PRINT ||
        trs_loc(r) == TRS_LOC_HID_POLL ||
        (tr_eq(r->Name, "RdcUsbSerialVcomm") && envNt) ||
        (set_hid_device_setting(r) && !legacy_nt() &&
         (envNt || envMinor != 0))) {
        return 0;
    }
    if (tr_eq(service, "rdcumsc")) {
        const char *id = first_hw(dn);

        if (inst_starts(id, "USB\\VID_0BDA&PID_0129") ||
            inst_starts(id, "USB\\VID_0BDA&PID_0139") ||
            inst_starts(id, "USB\\VID_0BDA&PID_0140")) {
            return 0;
        }
    }
    return tr_eq(dn->Service, service) ||
           (tr_eq(service, "rdcumidi") && tr_eq(dn->Service, "rdcuaud"));
}

static int set_class_device(const DNODE *dn)
{
    int i;

    if (dn->Driver[0] == '\0' ||
        (!legacy_nt() && !tr_driver_key_ok(dn->Driver))) {
        return 0;
    }
    for (i = 0; i < trs_row_count(); i++) {
        if (set_class_takes(trs_row_at(i), dn)) {
            return 1;
        }
    }
    return 0;
}

static int set_dev_takes(const TRS_ROW *r, int d, int k)
{
    if (d == SET_CLASS) {
        return set_class_takes(r, &gw.N[lvDev[d][k].Dn]);
    }
    if (d == SET_UAS) {
        return set_native_uas(&gw.N[lvDev[d][k].Dn]) ||
               tr_eq(r->Name, "RdcUsbUasNoAtaPassThrough") ||
               tr_eq(r->Name, "RdcUsbUasFastReset");
    }
    if (trs_loc(r) != TRS_LOC_CTRL) {
        return 1;
    }
    return dn_psw_applies(&gw.N[lvDev[d][k].Dn]);
}

/* The machine-wide reading of a driver-key row that wins over the
 * devices' own; a controller's own row has none and the machine-wide key
 * is not read for it (task 50.34), and neither has an rdcuehci row, whose
 * driver reads its driver key first (design record 0255): its
 * machine-wide value is only a fallback, read by set_read_driver. */
static void set_raw_machine(const TRS_ROW *r, TRS_RAW *m)
{
    if (trs_loc(r) != TRS_LOC_DRIVER ||
        (r->Tab == TRS_TAB_EHCI && !trs_legacy_machine(r, &setEnv, 0))) {
        memset(m, 0, sizeof(*m));
        m->State = TRS_RAW_ABSENT;
        return;
    }
    set_raw(TR_LV_MACHINE_KEY, r->Name, m);
}

static int set_native_uas(const DNODE *d)
{
    return tr_eq(d->Service, "rdcuas");
}

static int set_hosted_uas(const DNODE *d)
{
    /* Use only the hosted binding's class driver key that Tree resolves. */
    return !envNt && setEnv.Inst.Minor == 0 && d->Driver[0] != '\0' &&
           tr_eq(d->Service, "rdcumsc") &&
           (trs_hosted_uas_ids(d->Compat) || trs_hosted_uas_ids(d->Hw));
}

static int set_net_device(const DNODE *d)
{
    char path[300];
    char image[32];

    if (d->Driver[0] == '\0') {
        return 0;
    }
    driver_key_path(d, path, sizeof(path));
    if (!set_key_exists(path)) {
        return 0;
    }
    if (envNt) {
        return setEnv.Inst.Major >= 5 && tr_eq(d->Service, "rdcunet");
    }
    return reg_text(HKEY_LOCAL_MACHINE, path, "DeviceVxDs", image, sizeof(image)) &&
           tr_eq(image, setEnv.Inst.Minor == 0 ? "rdcun95.sys" : "rdcunet.sys");
}

static DNODE setLegacyNet[TR_MAX_CTRL];
static int setLegacyNetWhole;

static const DNODE *set_device_at(int driver, int slot)
{
    if (driver == SET_NET && legacy_nt()) {
        return &setLegacyNet[slot];
    }
    return &gw.N[lvDev[driver][slot].Dn];
}

static void set_legacy_net_path(const char *service, char *path, size_t cap)
{
    tr_sprintf(path, cap, "SYSTEM\\CurrentControlSet\\Services\\%s\\Parameters",
               service);
}

/* The legacy INFs record the assigned service on the NetworkCards entry.
 * Keep these bindings in Settings because they have no PnP device node. */
static int set_legacy_net_collect(DNODE *nodes, int *count)
{
    static const char cardsPath[] =
        "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\NetworkCards";
    HKEY cards;
    DWORD i;
    LONG rc;
    int whole = 1;
    char card[64], entry[180], product[INST_TEXT_CHARS], service[64], params[180];

    *count = 0;
    rc = RegOpenKeyExA(HKEY_LOCAL_MACHINE, cardsPath, 0,
                       KEY_ENUMERATE_SUB_KEYS, &cards);
    if (rc != ERROR_SUCCESS) {
        return rc == ERROR_FILE_NOT_FOUND || rc == ERROR_PATH_NOT_FOUND;
    }
    for (i = 0; i < 1024; i++) {
        DNODE *dn;
        const char *p;
        int found;
        HKEY key;
        LONG status;

        rc = RegEnumKeyA(cards, i, card, sizeof(card));
        if (rc != ERROR_SUCCESS) {
            break;
        }
        join(entry, sizeof(entry), cardsPath, card);
        found = reg_text(HKEY_LOCAL_MACHINE, entry, "ProductName", product,
                         sizeof(product));
        if (found < 0) {
            whole = 0;
        }
        if (found != 1 ||
            !tr_eq(product, envMajor == 3 && envMinor == 10 ? "RdcuNet31A" : "RdcuNetA")) {
            continue;
        }
        found = reg_text(HKEY_LOCAL_MACHINE, entry, "ServiceName", service,
                         sizeof(service));
        if (found < 0) {
            whole = 0;
        }
        if (found != 1) {
            continue;
        }
        for (p = service; (*p >= '0' && *p <= '9') || (*p >= 'A' && *p <= 'Z') ||
                          (*p >= 'a' && *p <= 'z'); p++) {
            /* ServiceName must be one key component. */
        }
        if (p == service || *p != '\0') {
            whole = 0;
            continue;
        }
        set_legacy_net_path(service, params, sizeof(params));
        status = RegOpenKeyExA(HKEY_LOCAL_MACHINE, params, 0, KEY_QUERY_VALUE,
                               &key);
        if (status != ERROR_SUCCESS) {
            if (status != ERROR_FILE_NOT_FOUND && status != ERROR_PATH_NOT_FOUND) {
                whole = 0;
            }
            continue;
        }
        RegCloseKey(key);
        if (*count == TR_MAX_CTRL) {
            break;
        }
        dn = &nodes[(*count)++];
        memset(dn, 0, sizeof(*dn));
        tr_copy(dn->Id, entry, sizeof(dn->Id));
        tr_copy(dn->Desc, service, sizeof(dn->Desc));
        tr_copy(dn->Driver, service, sizeof(dn->Driver));
    }
    RegCloseKey(cards);
    return whole && rc == ERROR_NO_MORE_ITEMS;
}

static int set_is_text(const TRS_ROW *r)
{
    const INST_VALUE *v = trs_value(r);

    return v != NULL && v->Kind == INST_VK_TEXT;
}

/* A UAS drive's own key, where xhciuas.sys reads its two values
 * (IoOpenDeviceRegistryKey, PLUGPLAY_REGKEY_DEVICE). */
static void set_dev_key_path(const DNODE *d, char *path, size_t cap)
{
    if (legacy_nt()) {
        tr_sprintf(path, cap, TR_HOST_DEVICES "\\%s\\Device Parameters",
                   d->Driver);
    } else if (envNt) {
        tr_sprintf(path, cap, "SYSTEM\\CurrentControlSet\\Enum\\%s\\"
                   "Device Parameters", d->Id);
    } else {
        tr_sprintf(path, cap, "Enum\\%s", d->Id);
    }
}

/* The hardware key wins only when the reader finds a number there. */
static void set_class_path(const TRS_ROW *r, const DNODE *dn, char *path,
                           size_t cap)
{
    const char *service = trs_class_service(r);
    TRS_RAW raw;

    if (trs_loc(r) == TRS_LOC_USBSTOR) {
        set_usbstor_path(dn, path, cap);
        return;
    }
    if (tr_eq(service, "rdcupad") || set_hid_device_setting(r)) {
        set_dev_key_path(dn, path, cap);
        set_raw_row(path, r->Name, r, &raw);
        if (raw.State == TRS_RAW_DWORD || raw.State == TRS_RAW_UNREAD) {
            return;
        }
    }
    driver_key_path(dn, path, cap);
}

static void set_target_path(const TRS_ROW *r, const DNODE *dn, char *path,
                            size_t cap)
{
    int d = set_driver_of(r);

    if (d == SET_UAS && set_native_uas(dn)) {
        set_dev_key_path(dn, path, cap);
    } else if (d == SET_NET && legacy_nt()) {
        set_legacy_net_path(dn->Driver, path, cap);
    } else if (d == SET_CLASS) {
        set_class_path(r, dn, path, cap);
    } else {
        driver_key_path(dn, path, cap);
    }
}

/* A reading that is the canonical value canon of row r already. */
static int set_raw_is(const TRS_ROW *r, const TRS_RAW *m, const char *canon)
{
    if (set_is_text(r)) {
        return m->State == TRS_RAW_OTHER && m->IsText &&
               (tr_eq(m->Text, canon) ||
                (inst_bdf_auto(m->Text) && inst_bdf_auto(canon)));
    }
    return !tr_eq(canon, "delete") && trs_raw_holds(m, strtoul(canon, NULL, 10));
}

typedef DWORD (WINAPI *PFN_CM_LISTSIZEX)(PULONG, PCSTR, ULONG);
typedef DWORD (WINAPI *PFN_CM_LISTX)(PCSTR, PCHAR, ULONG, ULONG);

/* ---- the system as the rows see it ---------------------------------------- */

/* Design record 0255: the types (1 UHCI, 2 OHCI, 4 EHCI) of the rdcuehci
 * controllers a change addresses: the one with instance id on, or every
 * one where on is empty. lvDev as lv_collect last filled it. */
static unsigned long set_ehci_types(const char *on)
{
    unsigned long m = 0UL;
    int k;

    for (k = 0; k < lvCount[TR_LV_EHCI]; k++) {
        const DNODE *n = &gw.N[lvDev[TR_LV_EHCI][k].Dn];
        if (on != NULL && on[0] != '\0' && !tr_eq(n->Id, on)) {
            continue;
        }
        m |= trs_ehci_type_bits(n->Hw, n->HwBytes, n->Compat,
                                n->CompatBytes);
    }
    return m;
}

static void set_env(TRS_ENV *e)
{
    int k;

    memset(e, 0, sizeof(*e));
    e->Inst.Nt = envNt;
    e->Inst.Major = (INST_U32)envMajor;
    e->Inst.Minor = (INST_U32)envMinor;
#ifdef _WIN64
    e->Inst.Arch = INST_ARCH_AMD64;
#else
    e->Inst.Arch = INST_ARCH_X86;
    if (envNt) {
        /* The system's, not this image's (task 49.38): XHCITR.EXE on XP
         * x64 sets the amd64 driver's values. */
        typedef BOOL (WINAPI *PFN_ISW64)(HANDLE, PBOOL);
        PFN_ISW64 isw = (PFN_ISW64)GetProcAddress(
            GetModuleHandleA("kernel32.dll"), "IsWow64Process");
        BOOL wow = FALSE;
        if (isw != NULL && isw(GetCurrentProcess(), &wow) && wow) {
            e->Inst.Arch = INST_ARCH_AMD64;
        }
    }
#endif
    lv_collect();
    e->Inst.AnyXhci = lvCount[TR_LV_XHCI98] > 0;
    e->Inst.CmNhi = lvCount[TR_LV_XHCICM] > 0;
    e->AnyEhci = lvCount[TR_LV_EHCI] > 0;   /* design record 0255 */
    e->EhciTypes = set_ehci_types(NULL);
    if (legacy_nt()) {
        int count = 0;
        for (k = 0; k < gw.Count; k++) {
            if (lv_is_controller(&gw.N[k], TR_LV_EHCI)) {
                count++;
            }
        }
        e->UnresolvedEhci = count != lvCount[TR_LV_EHCI];
    }
    for (k = 0; k < lvCount[TR_LV_XHCI98]; k++) {
        INST_U32 vd;
        if (dn_psw_applies(&gw.N[lvDev[TR_LV_XHCI98][k].Dn])) {
            e->PswXhci++;       /* task 50.34: XhciIntelPortSwitchReady */
        }
        if (inst_pci_vendev(first_hw(&gw.N[lvDev[TR_LV_XHCI98][k].Dn]), &vd)) {
            if (XhciPswGate((unsigned long)vd)) {
                e->Inst.PswController = 1;
            }
            if (XhciPirqReviewed((unsigned long)vd)) {
                TR_U32 ss;
                e->Inst.PirqController = 1;
                if (trs_subsys(first_hw(&gw.N[lvDev[TR_LV_XHCI98][k].Dn]),
                               &ss) &&
                    XhciPirqNoRouteListed((unsigned long)vd,
                                          (unsigned long)ss)) {
                    e->NoRouteW2kListed = 1;
                }
            }
        }
    }
    /* A walk not read whole may have missed a listed controller: the STOP
     * 0xA5 question is asked then too (fails closed). */
    e->WalkPartial = gw.Bad != 0 || gw.Count == 0;
    e->Pfw = !envNt && set_key_exists(INST_PFW_VXD_KEY);
    e->Mark = envNt && set_key_exists(INST_MK_PARAMS_KEY);
    /* Task 49.38: the present UAS drives, for their two rows. */
    lvCount[SET_UAS] = 0;
    for (k = 0; k < gw.Count && lvCount[SET_UAS] < TR_MAX_CTRL; k++) {
        if (set_native_uas(&gw.N[k]) || set_hosted_uas(&gw.N[k])) {
            if (set_native_uas(&gw.N[k])) {
                e->UasDrives++;
            } else {
                e->HostedUas++;
            }
            memset(&lvDev[SET_UAS][lvCount[SET_UAS]], 0, sizeof(LVDEV));
            lvDev[SET_UAS][lvCount[SET_UAS]++].Dn = k;
        }
    }
    lvCount[SET_NET] = 0;
    if (legacy_nt()) {
        setLegacyNetWhole = set_legacy_net_collect(setLegacyNet, &lvCount[SET_NET]);
    } else {
        for (k = 0; k < gw.Count && lvCount[SET_NET] < TR_MAX_CTRL; k++) {
            if (set_net_device(&gw.N[k])) {
                lvDev[SET_NET][lvCount[SET_NET]++].Dn = k;
            }
        }
    }
    e->Adapters = lvCount[SET_NET];
    lvCount[SET_CLASS] = 0;
    for (k = 0; k < gw.Count && lvCount[SET_CLASS] < TR_MAX_CTRL; k++) {
        int i;

        if (!set_class_device(&gw.N[k])) {
            continue;
        }
        lvDev[SET_CLASS][lvCount[SET_CLASS]++].Dn = k;
        for (i = 0; i < trs_row_count(); i++) {
            const TRS_ROW *row = trs_row_at(i);

            if (set_class_takes(row, &gw.N[k])) {
                trs_class_show(e, row);
            }
        }
    }
    if (set_key_exists(SET_PRINT_KEY)) {
        trs_class_show(e, trs_row_find("RdcUsbPrinterResetOnCancel"));
    }
    e->Boot = envNt && set_key_exists(SET_BOOT_KEY);
    trs_set_system(&e->Inst);   /* XhciResumeKeepBot's default (M18) */
}

/* ---- Setup running (owner's choice K-2)
 * ------------------------------------ */

/* tlhelp32.h's PROCESSENTRY32 (WDK 7.1's WNET headers lack the header),
 * the layout kernel32 exports on 98 SE and every NT. */
typedef struct _TR_PE32 {
    DWORD dwSize;
    DWORD cntUsage;
    DWORD th32ProcessID;
#ifdef _WIN64
    unsigned __int64 th32DefaultHeapID;
#else
    DWORD th32DefaultHeapID;
#endif
    DWORD th32ModuleID;
    DWORD cntThreads;
    DWORD th32ParentProcessID;
    LONG pcPriClassBase;
    DWORD dwFlags;
    CHAR szExeFile[MAX_PATH];
} TR_PE32;
#define TR_TH32CS_SNAPPROCESS   0x00000002UL

typedef HANDLE (WINAPI *PFN_TH32SNAP)(DWORD, DWORD);
typedef BOOL (WINAPI *PFN_TH32PROC)(HANDLE, TR_PE32 *);

/* 1 when Setup is running: its maintenance lock held, or one of its
 * programs among the processes (Toolhelp, looked up at run time). Setup
 * takes no lock over its settings writes, so this is asked just before
 * this tool writes. */
static int set_setup_running(void)
{
    static const char *names[] = { "RDCUINST.EXE", "RDCUIN64.EXE",
                                   "RDCUWIZ.EXE", "RDCUWZ64.EXE" };
    HMODULE k32 = GetModuleHandleA("kernel32.dll");
    PFN_TH32SNAP snap = (PFN_TH32SNAP)proc(k32, "CreateToolhelp32Snapshot");
    PFN_TH32PROC first = (PFN_TH32PROC)proc(k32, "Process32First");
    PFN_TH32PROC next = (PFN_TH32PROC)proc(k32, "Process32Next");
    TR_PE32 pe;
    HANDLE h;
    HANDLE m;
    int found = 0;
    size_t i;

    m = OpenMutexA(SYNCHRONIZE | MUTEX_MODIFY_STATE, FALSE,
                   env_ns() ? "Global\\RdcuInstMaint" : "RdcuInstMaint");
    if (m != NULL) {
        DWORD w = WaitForSingleObject(m, 0);
        if (w == WAIT_OBJECT_0 || w == WAIT_ABANDONED) {
            ReleaseMutex(m);
        } else {
            found = 1;
        }
        CloseHandle(m);
    }
    if (found || snap == NULL || first == NULL || next == NULL) {
        return found;
    }
    h = snap(TR_TH32CS_SNAPPROCESS, 0);
    if (h == INVALID_HANDLE_VALUE) {
        return 0;
    }
    memset(&pe, 0, sizeof(pe));
    pe.dwSize = sizeof(pe);
    if (first(h, &pe)) {
        do {
            const char *base = strrchr(pe.szExeFile, '\\');
            base = base != NULL ? base + 1 : pe.szExeFile;
            for (i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
                if (tr_eq(base, names[i])) {
                    found = 1;
                }
            }
            pe.dwSize = sizeof(pe);
        } while (!found && next(h, &pe));
    }
    CloseHandle(h);
    return found;
}

/* ---- the silent install's list (task 47.35: Setup's own merge) ----------- */

typedef HRSRC (WINAPI *PFN_FINDRES)(HMODULE, LPCSTR, LPCSTR);
typedef HGLOBAL (WINAPI *PFN_LOADRES)(HMODULE, HRSRC);
typedef LPVOID (WINAPI *PFN_LOCKRES)(HGLOBAL);
typedef DWORD (WINAPI *PFN_SIZERES)(HMODULE, HRSRC);

/* src\silent.reg, the package's tools\silent\SILENT.REG, as this program
 * carries it (xhcitr.rc): a copy to merge, NUL ended; NULL when absent. */
static char *set_silent_text(void)
{
    HMODULE k32 = GetModuleHandleA("kernel32.dll");
    PFN_FINDRES findRes = (PFN_FINDRES)proc(k32, "FindResourceA");
    PFN_LOADRES loadRes = (PFN_LOADRES)proc(k32, "LoadResource");
    PFN_LOCKRES lockRes = (PFN_LOCKRES)proc(k32, "LockResource");
    PFN_SIZERES sizeRes = (PFN_SIZERES)proc(k32, "SizeofResource");
    HRSRC r;
    HGLOBAL g;
    const void *data;
    DWORD n;
    char *copy;

    if (findRes == NULL || loadRes == NULL || lockRes == NULL ||
        sizeRes == NULL) {
        return NULL;
    }
    r = findRes(hInst, MAKEINTRESOURCEA(IDR_SILENT), RT_RCDATA);
    if (r == NULL || (g = loadRes(hInst, r)) == NULL ||
        (data = lockRes(g)) == NULL || (n = sizeRes(hInst, r)) == 0) {
        return NULL;
    }
    copy = (char *)malloc(n + 1);
    if (copy == NULL) {
        return NULL;
    }
    memcpy(copy, data, n);
    copy[n] = '\0';
    return copy;
}

/* ---- reading a row ------------------------------------------------------- */

/* The device a scope names (an index into lvDev[driver]), or -1 for every
 * device; from an instance id ("" every device). -2: not one of them. */
static int set_scope_of(int driver, const char *on)
{
    int k;

    if (on == NULL || on[0] == '\0') {
        return -1;
    }
    for (k = 0; k < lvCount[driver]; k++) {
        if (tr_eq(set_device_at(driver, k)->Id, on)) {
            return k;
        }
    }
    return -2;
}

/* A driver-key row's readings for a scope: the machine-wide one, and each
 * device's own (one device, or every one). now: each device's reading is
 * the value in force for it, an rdcuehci row's machine-wide fallback taken
 * where the device's key holds no number (design record 0255); 0 the
 * device keys as they are, for staging and writing, so that a value given
 * a controller is written to its key even where it equals the fallback. */
static int set_read_driver(const TRS_ROW *r, int scope, TRS_RAW *m,
                           TRS_RAW *own, int cap, int now)
{
    int d = set_driver_of(r);
    int k;
    int n = 0;
    char path[300];
    TRS_RAW fallback;

    if (trs_legacy_machine(r, &setEnv, scope >= 0)) {
        set_raw_row(TR_LV_MACHINE_KEY, r->Name, r, m);
        if (r->Tab == TRS_TAB_EHCI && !tr_eq(r->Name, "RdcUsbLogVerbosity") &&
            m->State == TRS_RAW_OTHER && now) {
            m->State = TRS_RAW_ABSENT;
        }
        return 0;
    }
    if (now && trs_loc(r) == TRS_LOC_UAS_FIELD) {
        set_raw_row(TR_LV_MACHINE_KEY, r->Name, r, &fallback);
    }
    if (d == SET_UAS) {
        /* A drive's value has no machine-wide form. */
        memset(m, 0, sizeof(*m));
        m->State = TRS_RAW_ABSENT;
    } else {
        set_raw_machine(r, m);
    }
    for (k = 0; k < lvCount[d] && n < cap; k++) {
        if ((scope >= 0 && k != scope) || !set_dev_takes(r, d, k)) {
            continue;
        }
        set_target_path(r, set_device_at(d, k), path, sizeof(path));
        set_raw_row(path, r->Name, r, &own[n]);
        if (d == SET_NET && !legacy_nt()) {
            trs_adapter_number(&own[n]);
        }
        if (now && trs_loc(r) == TRS_LOC_UAS_FIELD) {
            trs_field_fallback(&own[n], &fallback);
        }
        n++;
    }
    if (now && r->Tab == TRS_TAB_EHCI && !tr_eq(r->Name, "RdcUsbLogVerbosity")) {
        /* Design record 0255: rdcuehci reads its values from the
         * controller's driver key first, the machine-wide key only where
         * that holds no number (rdcu_ehci_os.c, RdcuEhciOsReadConfig; its
         * logging level the other way round, as rdcuxhci): each device's
         * reading is the value in force for it, and the machine-wide one
         * (m stays absent, set_raw_machine) neither wins nor is written. */
        TRS_RAW fb;
        set_raw_row(TR_LV_MACHINE_KEY, r->Name, r, &fb);
        for (k = 0; k < n; k++) {
            /* Only a key read and found to hold no number takes the
             * fallback; a key or a fallback that could not be read leaves
             * the reading unread, not another value. */
            if (own[k].State != TRS_RAW_ABSENT && own[k].State != TRS_RAW_OTHER) {
                continue;
            }
            if (fb.State == TRS_RAW_DWORD) {
                own[k] = fb;
            } else if (fb.State == TRS_RAW_UNREAD) {
                own[k].State = TRS_RAW_UNREAD;
            }
        }
    }
    return n;
}

/* The values in force of the row r is held to (trs_held_by), one per
 * device of the scope in set_read_driver's order (n of them, or one when
 * the scope has none), each TRS_NO_HOLD where no row holds r. A
 * machine-wide value of the holding row holds every device alike;
 * otherwise each device is held by its own driver key's value, as the
 * driver holds each controller to its own (XhciPollValues clamps a
 * controller's active period to that controller's idle period), so
 * controllers whose values differ are not described by one of them. */
static void set_held(const TRS_ROW *r, int scope, int n, INST_U32 *held)
{
    static TRS_RAW own[TR_MAX_CTRL];
    const TRS_ROW *h = trs_held_by(r);
    TRS_RAW m;
    INST_U32 all = 0;
    int wide = 0;
    int hn = 0;
    int k;
    int how;

    if (n < 1) {
        n = 1;
    }
    if (h != NULL) {
        hn = set_read_driver(h, scope, &m, own, TR_MAX_CTRL, 1);
        if (m.State == TRS_RAW_DWORD) {
            all = trs_effective(h, 1, m.Value, TRS_NO_HOLD, &how);
            wide = 1;
        } else if (m.State == TRS_RAW_OTHER) {
            all = trs_absent_def(h);
            wide = 1;
        }
    }
    for (k = 0; k < n; k++) {
        if (h == NULL) {
            held[k] = TRS_NO_HOLD;
        } else if (wide) {
            held[k] = all;
        } else if (k < hn && own[k].State == TRS_RAW_DWORD) {
            held[k] = trs_effective(h, 1, own[k].Value, TRS_NO_HOLD, &how);
        } else {
            held[k] = trs_absent_def(h);
        }
    }
}

static int set_legacy_ehci_ordinary(const TRS_ROW *r)
{
    return legacy_nt() && r->Tab == TRS_TAB_EHCI &&
           !tr_eq(r->Name, "RdcUsbLogVerbosity");
}

static int set_hosted_child_key_missing(const TRS_ROW *r, const DNODE *dn)
{
    return dn->Driver[0] == '\0' && inst_starts(dn->Id, "USB\\") &&
           (set_class_takes(r, dn) ||
            (trs_drive_row(r) && (set_native_uas(dn) || tr_eq(dn->Service, "rdcumsc"))));
}

static const char *set_route_limit(const TRS_ROW *r, const char *on)
{
    if (trs_loc(r) == TRS_LOC_HID_POLL) {
        return "HID polling reads the first registering minidriver's "
               "DriverEntry key once. The chosen key and applied interval "
               "are unavailable.";
    }
    if (set_legacy_ehci_ordinary(r)) {
        if (setEnv.UnresolvedEhci || setEnv.WalkPartial) {
            return "Tree could not confirm every hosted EHCI controller's driver key.";
        }
        if (setEnv.AnyEhci) {
            return "The host can restore EHCI installation defaults at restart. "
                   "Per-controller changes are unavailable.";
        }
    }
    if (legacy_nt() && (trs_loc(r) == TRS_LOC_CLASS || trs_drive_row(r))) {
        int k;
        for (k = 0; k < gw.Count; k++) {
            const DNODE *dn = &gw.N[k];
            if ((*on == '\0' || tr_eq(on, dn->Id)) &&
                set_hosted_child_key_missing(r, dn)) {
                return "The host did not provide the exact driver key for the USB device.";
            }
        }
    }
    return NULL;
}

/* The Now column of a row for a scope. */
static void set_now(const TRS_ROW *r, int scope, char *out, size_t cap)
{
    static TRS_RAW own[TR_MAX_CTRL];
    static INST_U32 held[TR_MAX_CTRL];
    TRS_RAW m;
    int n;

    if (trs_state(r, &setEnv) == TRS_GREY) {
        tr_sprintf(out, cap, "(%s)", trs_only(r, &setEnv) != NULL ? trs_only(r, &setEnv)
                                                         : "another system's");
        return;
    }
    if (set_legacy_ehci_ordinary(r) &&
        (setEnv.UnresolvedEhci || setEnv.WalkPartial)) {
        tr_copy(out, "hosted controller key unresolved", cap);
        return;
    }
    if (!set_drvlike(r)) {
        set_raw_row(set_fixed_key(r), r->Name, r, &m);
        trs_raw_text(r, &m, out, cap);
        return;
    }
    n = set_read_driver(r, scope, &m, own, TR_MAX_CTRL, 1);
    if (n == 0 && trs_loc(r) == TRS_LOC_CTRL) {
        tr_copy(out, "(the port switchover does not apply to this "
                     "controller)", cap);
        return;
    }
    set_held(r, scope, n, held);
    trs_now_text_each(r, &m, own, n, held, out, cap);
}

static void set_default_text(const TRS_ROW *r, char *out, size_t cap)
{
    if (trs_loc(r) == TRS_LOC_USBSTOR) {
        tr_copy(out, "no override", cap);
    } else {
        trs_value_text(r, trs_install_def(r), out, cap);
    }
}

/* A change's value as the window shows it. */
static void set_change_text(const TRS_ROW *r, const char *value, char *out,
                            size_t cap)
{
    INST_U32 v = 0;
    const char *p;

    if (tr_eq(value, "delete")) {
        tr_copy(out, "no override", cap);
        return;
    }
    if (set_is_text(r)) {
        tr_copy(out, value, cap);
        return;
    }
    for (p = value; *p >= '0' && *p <= '9'; p++) {
        v = v * 10UL + (INST_U32)(*p - '0');
    }
    trs_value_text(r, v, out, cap);
}

/* ---- the block of the report and the snapshot ------------------------------ */

static const char *set_tab_name(int tab)
{
    return tab == TRS_TAB_USB ? "USB (rdcuxhci)"
         : tab == TRS_TAB_EHCI ? "USB 2.0 and 1.1 (rdcuehci)"
         : tab == TRS_TAB_CLASS ? "Class drivers"
         : tab == TRS_TAB_NET ? "Network adapters"
                               : "Thunderbolt / USB4 (rdcucm)";
}

static int set_block_flush(TR_TEXT *t, HANDLE f)
{
    char line[4096];
    DWORD w;
    TR_TEXT fitted;

    if (f == NULL || t->Len == 0) {
        return 1;
    }
    tr_text_init(&fitted, line, sizeof(line));
    tr_fit_text(&fitted, t->Buf, TR_TEXT_COLS);
    if (t->Overflow || fitted.Overflow ||
        !WriteFile(f, line, (DWORD)fitted.Len, &w, NULL) || w != fitted.Len) {
        return 0;
    }
    tr_text_init(t, t->Buf, t->Cap);
    return 1;
}

/* Every row the window lists, with its value now, its default and, where
 * the devices differ, each device's own; then this run's changes waiting
 * for a restart. */
static int set_block_raw(TR_TEXT *t, HANDLE f)
{
    static TRS_RAW own[TR_MAX_CTRL];
    static INST_U32 held[TR_MAX_CTRL];
    char now[200];
    char def[160];  /* the longest choice text fits */
    int tab;
    int i;
    int k;
    int shown = 0;

    set_env(&setEnv);
    for (tab = 0; tab < TRS_TABS; tab++) {
        int head = 0;
        for (i = 0; i < trs_row_count(); i++) {
            const TRS_ROW *r = trs_row_at(i);
            int st;
            char key[TRS_NAME_CHARS];
            if (r->Tab != tab || (st = trs_state(r, &setEnv)) == TRS_HIDE ||
                !trs_matches(r, setBlockFind)) {
                continue;
            }
            shown++;
            if (!head) {
                tr_printf(t, "  %s\n", set_tab_name(tab));
                if (!set_block_flush(t, f)) {
                    return 0;
                }
                head = 1;
            }
            set_now(r, -1, now, sizeof(now));
            set_default_text(r, def, sizeof(def));
            trs_row_key(r, key, sizeof(key));
            tr_printf(t, "    %s%s: %s; default %s\n", key,
                      r->View == TRS_VIEW_ADV ? " (advanced)" : "", now, def);
            if (tr_eq(r->Name, "RdcUsbAudioUac3")) {
                char fallback[160];
                trs_value_text(r, trs_absent_def(r), fallback, sizeof(fallback));
                tr_printf(t, "      Reader fallback: %s\n", fallback);
            }
            if (!set_block_flush(t, f)) {
                return 0;
            }
            if (st == TRS_SHOW && set_drvlike(r) &&
                strstr(now, "not the same") != NULL) {
                TRS_RAW m;
                int d = set_driver_of(r);
                int n = set_read_driver(r, -1, &m, own, TR_MAX_CTRL, 1);
                int j = 0;
                set_held(r, -1, n, held);
                for (k = 0; k < lvCount[d] && j < n; k++) {
                    if (!set_dev_takes(r, d, k)) {
                        continue;
                    }
                    trs_now_text_held(r, &m, &own[j], 1, held[j], now,
                                      sizeof(now));
                    j++;
                    tr_printf(t, "      %s: %s\n",
                              dn_name(set_device_at(d, k)), now);
                    if (!set_block_flush(t, f)) {
                        return 0;
                    }
                }
            }
        }
    }
    if (shown == 0 && !inst_has_text("", setBlockFind)) {
        tr_printf(t, "  No setting matches \"%s\".\n", setBlockFind);
    }
    if (setPendN > 0) {
        tr_put(t, "  Changed by this RDC USB Tree and waiting for a "
                  "restart:");
        for (i = 0; i < setPendN; i++) {
            /* rdcuehci's row of a shared name by its ehci: key (design
             * record 0255). */
            char key[TRS_NAME_CHARS];
            trs_row_key(setPend[i], key, sizeof(key));
            tr_printf(t, "%s %s", i == 0 ? "" : ",", key);
        }
        tr_put(t, "\n");
    }
    return set_block_flush(t, f);
}

/* The Settings block, fitted (task 50.39): the report's, XHCISET.TXT and
 * /set /show. */
static void set_block(TR_TEXT *t)
{
    static char raw[TR_DETAIL_BYTES];
    TR_TEXT r;

    tr_text_init(&r, raw, sizeof(raw));
    (void)set_block_raw(&r, NULL);
    tr_text_mark_cut(&r);
    tr_fit_text(t, raw, TR_TEXT_COLS);
    tr_text_mark_cut(t);
}


static int set_report_block(HANDLE f)
{
    char line[4096];
    TR_TEXT t;

    tr_text_init(&t, line, sizeof(line));
    return set_block_raw(&t, f);
}

/* Stored diagnostic inputs. Include the path so a machine override and
 * the corresponding device value can be distinguished in either report. */
static int set_report_at(HANDLE f, HKEY root, const char *path, const char *name,
                         int omitAbsent)
{
    static const char *const types[] = {
        "REG_NONE", "REG_SZ", "REG_EXPAND_SZ", "REG_BINARY", "REG_DWORD",
        "REG_DWORD_BIG_ENDIAN", "REG_LINK", "REG_MULTI_SZ", "REG_RESOURCE_LIST",
        "REG_FULL_RESOURCE_DESCRIPTOR", "REG_RESOURCE_REQUIREMENTS_LIST",
        "REG_QWORD"
    };
    char line[1024];
    char data[256];
    TR_TEXT t;
    HKEY key;
    DWORD w, type = 0, bytes = sizeof(data);
    DWORD value;
    LONG result = RegOpenKeyExA(root, path, 0, KEY_QUERY_VALUE, &key);

    if (result == ERROR_SUCCESS) {
        result = RegQueryValueExA(key, name, NULL, &type, (BYTE *)data, &bytes);
        RegCloseKey(key);
    }
    if (omitAbsent && result == ERROR_FILE_NOT_FOUND) {
        return 1;
    }
    tr_text_init(&t, line, sizeof(line));
    tr_printf(&t, "    %s [%s%s]: ", name,
              root == HKEY_CURRENT_USER ? "HKCU\\" : "", path);
    if (result == ERROR_SUCCESS || result == ERROR_MORE_DATA) {
        if (type < sizeof(types) / sizeof(types[0])) {
            tr_printf(&t, "(%s, %lu bytes)", types[type], (unsigned long)bytes);
        } else {
            tr_printf(&t, "(registry type %lu, %lu bytes)",
                      (unsigned long)type, (unsigned long)bytes);
        }
        if (result == ERROR_SUCCESS && type == REG_DWORD && bytes == sizeof(value)) {
            memcpy(&value, data, sizeof(value));
            tr_printf(&t, " %lu", (unsigned long)value);
        } else if (result == ERROR_SUCCESS && type == REG_BINARY && bytes == 4) {
            const BYTE *bin = (const BYTE *)data;
            tr_printf(&t, " %02X %02X %02X %02X", (unsigned)bin[0],
                      (unsigned)bin[1], (unsigned)bin[2], (unsigned)bin[3]);
        } else if (result == ERROR_SUCCESS && type == REG_SZ && bytes > 0 &&
                   data[bytes - 1] == '\0' &&
                   strcspn(data, "\r\n") == bytes - 1) {
            tr_printf(&t, " %s", data);
        }
    } else {
        tr_put(&t, result == ERROR_FILE_NOT_FOUND ? "not set" : "could not read");
    }
    tr_put(&t, "\n");
    return !t.Overflow && WriteFile(f, line, (DWORD)t.Len, &w, NULL) && w == t.Len;
}

static int set_report_input(HANDLE f, const char *path, const char *name,
                            int omitAbsent)
{
    return set_report_at(f, HKEY_LOCAL_MACHINE, path, name, omitAbsent);
}

static int set_report_preferences(HANDLE f)
{
    static const char *const user[] = {
        "View", "Splitter", "Window", "TrayAtLogin", "WarnRemoved",
        "QuickSaveKey", "QuickSaveSound", "FasterNotice",
        "FasterWindowsPorts", "StorageNotice", "HoldNotice"
    };
    unsigned i;
    int ok = 1;

    for (i = 0; i < sizeof(user) / sizeof(user[0]) && ok; i++) {
        ok = set_report_at(f, HKEY_CURRENT_USER, INST_TREE_KEY, user[i], 1);
    }
    return ok;
}

static int set_report_silent_classes(HANDLE f)
{
    HKEY k;
    LONG e;
    DWORD i;
    int ok = 1;

    e = RegOpenKeyExA(HKEY_LOCAL_MACHINE, INST_SILENT_KEY, 0, KEY_QUERY_VALUE, &k);
    if (e != ERROR_SUCCESS) {
        return e == ERROR_FILE_NOT_FOUND ||
               set_report_input(f, INST_SILENT_KEY, "SilentClasses", 0);
    }
    for (i = 0; ok; i++) {
        char name[256];
        DWORD len = sizeof(name);

        e = RegEnumValueA(k, i, name, &len, NULL, NULL, NULL, NULL);
        if (e == ERROR_NO_MORE_ITEMS) {
            break;
        }
        if (e != ERROR_SUCCESS) {
            ok = 0;
        } else {
            ok = set_report_input(f, INST_SILENT_KEY, name, 1);
        }
    }
    RegCloseKey(k);
    return ok;
}

/* A per-binding line is written independently of the Settings summary. */
static int set_report_effective(HANDLE f, const TRS_ROW *r, const char *path,
                                const char *id)
{
    TRS_RAW raw;
    char now[200], line[1024];
    DWORD w;
    TR_TEXT t;

    set_raw_row(path, r->Name, r, &raw);
    trs_raw_text(r, &raw, now, sizeof(now));
    tr_text_init(&t, line, sizeof(line));
    tr_printf(&t, "    %s [%s] %s: %s\n", r->Name, path, id, now);
    return !t.Overflow && WriteFile(f, line, (DWORD)t.Len, &w, NULL) &&
           w == t.Len;
}

static int set_report_audio(HANDLE f, const char *path)
{
    static const char *const values[] = {
        "RdcUsbAudioQueueMs", "RdcUsbAudioRealtime", "RdcUsbAudioVolAboveZero",
        "RdcUsbAudioLevel", "RdcUsbAudioFailOnTimeout", "RdcUsbAudioFailed",
        "RdcUsbAudioM0Stage", "RdcUsbAudioM0Status", "RdcUsbAudioM0Config",
        "RdcUsbAudioM0Parse", "RdcUsbAudioBuild", "RdcUsbAudioUsbStats",
        "RdcUsbAudioUsbStatsIn", "RdcUsbAudioStreams", "RdcUsbAudioWaits",
        "RdcUsbAudioVolMap", "RdcUsbAudioVolMapC", "RdcUsbAudioName",
        "RdcUsbAudioNameStatus", "RdcUsbAudioNameDevnode"
    };
    char name[32];
    unsigned i;
    int ok = 1;

    for (i = 0; i < sizeof(values) / sizeof(values[0]) && ok; i++) {
        ok = set_report_input(f, path, values[i], i >= 4);
    }
    for (i = 1; i <= 255 && ok; i++) {
        tr_sprintf(name, sizeof(name), "RdcUsbAudioLevelP%02X", i);
        ok = set_report_input(f, path, name, 1);
        tr_sprintf(name, sizeof(name), "RdcUsbAudioVolMapC%02X", i);
        ok = ok && set_report_input(f, path, name, 1);
    }
    return ok;
}

static int set_report_line(HANDLE f, const char *line)
{
    DWORD w;
    DWORD n = (DWORD)strlen(line);
    return WriteFile(f, line, n, &w, NULL) && w == n;
}

static int set_report_class(HANDLE f)
{
    static const char *const uas[] = {
        "RdcUsbUasCommandBytes", "RdcUsbUasCommandSource",
        "RdcUsbUasCommandStatus", "RdcUsbUasDeviceLimit",
        "RdcUsbUasDeviceLimitWhy", "RdcUsbUasSide"
    };
    int i, k;
    int ok = 1;
    char path[300];

    for (i = 0; i < trs_row_count() && ok; i++) {
        const TRS_ROW *r = trs_row_at(i);

        if (r->Tab != TRS_TAB_CLASS || tr_eq(r->Name, "RdcUsbHidMouseInterval") || trs_state(r, &setEnv) != TRS_SHOW) {
            continue;
        }
        if (!set_drvlike(r)) {
            ok = set_report_effective(f, r, set_fixed_key(r), "");
            continue;
        }
        for (k = 0; k < gw.Count && ok; k++) {
            const DNODE *dn = &gw.N[k];

            if (dn->Driver[0] != '\0' && set_class_takes(r, dn)) {
                set_class_path(r, dn, path, sizeof(path));
                ok = set_report_effective(f, r, path, dn->Id);
            }
        }
    }
    for (k = 0; k < gw.Count && ok; k++) {
        const DNODE *dn = &gw.N[k];

        if (legacy_nt() && dn->Driver[0] == '\0' &&
            inst_starts(dn->Id, "USB\\")) {
            for (i = 0; i < trs_row_count() && ok; i++) {
                const TRS_ROW *r = trs_row_at(i);
                if (set_hosted_child_key_missing(r, dn)) {
                    char line[512];
                    tr_sprintf(line, sizeof(line),
                               "    [%s]: host did not provide the exact driver key.\n",
                               dn->Id);
                    ok = set_report_line(f, line);
                    break;
                }
            }
        }
        if (dn->Driver[0] == '\0') {
            continue;
        }
        if (tr_eq(dn->Service, "rdcuuac1")) {
            driver_key_path(dn, path, sizeof(path));
            ok = set_report_audio(f, path);
        } else if (set_native_uas(dn)) {
            unsigned j;

            set_dev_key_path(dn, path, sizeof(path));
            for (j = 0; j < sizeof(uas) / sizeof(uas[0]) && ok; j++) {
                ok = set_report_input(f, path, uas[j], 1);
            }
            if (ok && set_usbstor_path(dn, path, sizeof(path))) {
                ok = set_report_input(f, path, "MaximumTransferLength", 0);
            }
        } else if (!envNt && tr_eq(dn->Service, "rdcumsc")) {
            set_dev_key_path(dn, path, sizeof(path));
            ok = set_report_input(f, path, "RdcUsbStorageSide", 1);
        }
    }
    if (legacy_nt()) {
        ok = ok && set_report_input(f,
            "SYSTEM\\CurrentControlSet\\Services\\Kbdclass\\Parameters",
            "ConnectMultiplePorts", 0);
        ok = ok && set_report_input(f,
            "SYSTEM\\CurrentControlSet\\Services\\Mouclass\\Parameters",
            "ConnectMultiplePorts", 0);
    }
    return ok;
}

static int set_report_hid(HANDLE f)
{
    const TRS_ROW *poll = trs_row_find("RdcUsbHidPollMs");
    const TRS_ROW *mouse = trs_row_find("RdcUsbHidMouseInterval");
    int i;
    int found = legacy_nt() && set_key_exists(SET_HID_SERVICE);
    int ok = 1;
    char path[300];

    if (!envNt && envMinor == 0) {
        for (i = 0; i < gw.Count && ok; i++) {
            const DNODE *dn = &gw.N[i];
            if (tr_eq(dn->Service, "rdcuhdu") && tr_driver_key_ok(dn->Driver)) {
                found = 1;
                driver_key_path(dn, path, sizeof(path));
                ok = set_report_input(f, path, poll->Name, 0);
            }
        }
    } else if (legacy_nt()) {
        for (i = 0; i < gw.Count && !found; i++) {
            found = tr_eq(gw.N[i].Service, "rdcuhdu");
        }
        if (found) {
            ok = set_report_input(f, SET_HID_SERVICE, poll->Name, 0);
        }
    }
    if (found) {
        char line[384];
        tr_sprintf(line, sizeof(line), "    %s %s\n", poll->Name,
                   set_route_limit(poll, ""));
        ok = ok && set_report_line(f, line);
    }
    for (i = 0; i < gw.Count && ok; i++) {
        const DNODE *dn = &gw.N[i];

        if (dn->Driver[0] != '\0' && set_class_takes(mouse, dn)) {
            set_class_path(mouse, dn, path, sizeof(path));
            ok = set_report_effective(f, mouse, path, dn->Id);
        }
    }
    return ok;
}

static int set_report_ehci_effective(HANDLE f, const TRS_ROW *r,
                                     const DNODE *dn, const char *path,
                                     const TRS_RAW *machine)
{
    TRS_RAW own;
    const TRS_RAW *selected = machine;
    const char *source = TR_LV_MACHINE_KEY;
    char now[200], line[1024];
    int logging = tr_eq(r->Name, "RdcUsbLogVerbosity");

    if (dn != NULL) {
        if (path == NULL) {
            if (!logging || machine->State == TRS_RAW_ABSENT) {
                tr_sprintf(line, sizeof(line),
                           "    %s effective [%s]: hosted controller key unresolved\n",
                           r->Name, dn->Id);
                return set_report_line(f, line);
            }
        } else {
            set_raw_row(path, r->Name, r, &own);
            if ((logging && machine->State == TRS_RAW_ABSENT) ||
                (!logging && (own.State == TRS_RAW_DWORD ||
                              own.State == TRS_RAW_UNREAD))) {
                selected = &own;
                source = path;
            }
        }
    }
    trs_raw_text(r, selected, now, sizeof(now));
    tr_sprintf(line, sizeof(line), "    %s effective [%s] %s: %s\n",
               r->Name, source, dn == NULL ? "" : dn->Id, now);
    return set_report_line(f, line);
}

static int set_report_ehci(HANDLE f)
{
    int i, k;
    int ok = 1;
    char path[TRS_DEST_CHARS];

    if (!legacy_nt() && !setEnv.AnyEhci) {
        return 1;
    }
    if (legacy_nt() && setEnv.WalkPartial) {
        ok = set_report_line(f, "    Hosted EHCI controller list could not be read whole.\n");
    }
    for (i = 0; i < trs_row_count() && ok; i++) {
        const TRS_ROW *r = trs_row_at(i);
        TRS_RAW machine;

        if (r->Tab != TRS_TAB_EHCI) {
            continue;
        }
        ok = set_report_input(f, TR_LV_MACHINE_KEY, r->Name, 0);
        set_raw_row(TR_LV_MACHINE_KEY, r->Name, r, &machine);
        for (k = 0; k < gw.Count && ok; k++) {
            const DNODE *dn = &gw.N[k];
            if (!lv_is_controller(dn, TR_LV_EHCI)) {
                continue;
            }
            if (lv_is_device(dn, TR_LV_EHCI)) {
                driver_key_path(dn, path, sizeof(path));
                ok = set_report_input(f, path, r->Name, 0) &&
                     set_report_ehci_effective(f, r, dn, path, &machine);
            } else {
                ok = set_report_ehci_effective(f, r, dn, NULL, &machine);
            }
        }
        if (!setEnv.AnyEhci && !setEnv.UnresolvedEhci && !setEnv.WalkPartial) {
            ok = ok && set_report_ehci_effective(f, r, NULL, NULL, &machine);
        }
    }
    return ok;
}

static int set_report_legacy_net(HANDLE f)
{
    const TRS_ROW *r = trs_row_find("RdcUsbNetWaitSeconds");
    char path[180];
    int k;

    if (!legacy_nt()) {
        return 1;
    }
    for (k = 0; k < lvCount[SET_NET]; k++) {
        const DNODE *dn = set_device_at(SET_NET, k);

        set_legacy_net_path(dn->Driver, path, sizeof(path));
        if (!set_report_input(f, path, r->Name, 0) ||
            !set_report_effective(f, r, path, dn->Id)) {
            return 0;
        }
        if (envMajor == 3 && envMinor == 10) {
            TRS_RAW raw;
            char line[300];

            set_raw_row(path, r->Name, r, &raw);
            if (raw.State != TRS_RAW_UNREAD) {
                /* rdcu_31_mac.c applies a second cap after configuration. */
                unsigned long seconds = raw.State == TRS_RAW_DWORD && raw.Value != 0
                                        ? (unsigned long)raw.Value : 10UL;
                tr_sprintf(line, sizeof(line), "    %s startup wait [%s]: %lu seconds\n",
                           r->Name, path, seconds > 60UL ? 60UL : seconds);
                if (!set_report_line(f, line)) {
                    return 0;
                }
            }
        }
    }
    return 1;
}

static int set_report_inputs(HANDLE f)
{
    static const char *const xhci[] = {
        "RdcUsbXhciUasMapPump",
        "RdcUsbQemuInject",
        "RdcUsbQemuBigRefuse",
        "RdcUsbQemuBotDelayMs",
        "RdcUsbQemuDeadLine",
        "RdcUsbQemuEventRing",
        "RdcUsbQemuHciVersion",
        "RdcUsbQemuIsoRing",
        "RdcUsbQemuLineConnectFail",
        "RdcUsbQemuMapGrant",
        "RdcUsbQemuMsg4Fail",
        "RdcUsbQemuMsgConnectFail",
        "RdcUsbQemuMsi86InjNoLine",
        "RdcUsbQemuMsi86NoStrip",
        "RdcUsbQemuNoInterrupt",
        "RdcUsbQemuNoRouteGsi",
        "RdcUsbQemuNoRouteListed",
        "RdcUsbQemuPinUnreadable",
        "RdcUsbQemuPsiE460",
        "RdcUsbQemuPswModel",
        "RdcUsbQemuRetryScale",
        "RdcUsbQemuStageFault",
        "RdcUsbQemuStageMapProbe",
        "RdcUsbQemuStagePool",
        "RdcUsbQemuStartHold",
        "RdcUsbQemuStripFail",
        "RdcUsbQemuSuspHoldDx",
        "RdcUsbQemuTmrDelayMs"
    };
    static const char *const machine[] = {
        "RdcUsbUasPerf",
        "RdcUsbUasMaxCommands",
        "RdcUsbUasFixedTag",
        "RdcUsbUasMaxPieceKB",
        "RdcUsbCmQemuForceQueuedRelease",
        "RdcUsbCmQemuFailWorkItemAlloc",
        "RdcUsbQemuClearBme",
        "RdcUsbQemuStartFailLate",
        "RdcUsbQemuThreadExitOld",
        "RdcUsbQemuThreadExitSleep",
        "RdcUsbQemuThreadRefCb",
        "RdcUsbQemuThreadRefCm",
        "RdcUsbQemuThreadRefCtl",
        "RdcUsbQemuThreadRefReader",
        "RdcUsbQemuCoreFail",
        "RdcUsbQemuTakeOverHold"
    };
    static const char *const cm[] = {
        "RdcUsbCmQemuIrqDead",
        "RdcUsbCmQemuFailD0",
        "RdcUsbCmQemuFailReenum",
        "RdcUsbCmQemuUnitStop",
        "RdcUsbCmQemuOscNoClear",
        "RdcUsbCmQemuEcamFault",
        "RdcUsbCmQemuWakePowerUpForce"
    };
    static const char *const net[] = {
        "RdcUsbQemuThreadExitOld",
        "RdcUsbQemuThreadExitSleep",
        "RdcUsbQemuThreadRefNet"
    };
    char path[300];
    size_t i;
    int k;

    static const char heading[] = "\n  Registry inputs\n";
    DWORD w;
    int ok = WriteFile(f, heading, sizeof(heading) - 1, &w, NULL) &&
             w == sizeof(heading) - 1;
    if (set_key_exists(SET_EHCI_KEY)) {
        ok = ok && set_report_input(f, SET_EHCI_KEY, "RdcUsbEhciSystemOwn", 0);
    }
    if (setEnv.Boot) {
        ok = ok && set_report_input(f, SET_BOOT_KEY, "RdcUsbBootKeysPending", 0);
    }
    if (setEnv.Inst.CmNhi) {
        ok = ok && set_report_input(f, TR_LV_MACHINE_KEY, "RdcUsbInterruptMode", 0);
    }
    ok = ok && set_report_legacy_net(f) && set_report_class(f) &&
         set_report_ehci(f) && set_report_hid(f) &&
         set_report_preferences(f) &&
         set_report_silent_classes(f);
    if (set_key_exists(INST_MK_PARAMS_KEY)) {
        ok = ok && set_report_input(f, INST_MK_PARAMS_KEY, INST_MK_HOLD_RUN, 1);
        ok = ok && set_report_input(f, INST_MK_PARAMS_KEY, INST_MK_HOLD_ACK, 1);
    }
    if (set_key_exists("SOFTWARE\\RdcUsb\\Boot")) {
        ok = ok && set_report_input(f, "SOFTWARE\\RdcUsb\\Boot", "Record", 1);
    }
    ok = ok && set_report_input(f, SET_HELPER_KEY, "RdcUsbQemuHlprInject", 0);
    for (i = 0; i < sizeof(machine) / sizeof(machine[0]); i++) {
        ok = ok && set_report_input(f, TR_LV_MACHINE_KEY, machine[i], 0);
    }
    for (i = 0; i < sizeof(xhci) / sizeof(xhci[0]); i++) {
        ok = ok && set_report_input(f, TR_LV_MACHINE_KEY, xhci[i], 0);
        for (k = 0; k < lvCount[TR_LV_XHCI98]; k++) {
            driver_key_path(&gw.N[lvDev[TR_LV_XHCI98][k].Dn], path, sizeof(path));
            ok = ok && set_report_input(f, path, xhci[i], 1);
        }
    }
    for (i = 0; i < sizeof(cm) / sizeof(cm[0]); i++) {
        ok = ok && set_report_input(f, TR_LV_MACHINE_KEY, cm[i], 0);
        for (k = 0; k < lvCount[TR_LV_XHCICM]; k++) {
            driver_key_path(&gw.N[lvDev[TR_LV_XHCICM][k].Dn], path, sizeof(path));
            ok = ok && set_report_input(f, path, cm[i], 1);
        }
    }
    for (k = 0; k < lvCount[TR_LV_EHCI]; k++) {
        driver_key_path(&gw.N[lvDev[TR_LV_EHCI][k].Dn], path, sizeof(path));
        ok = ok && set_report_input(f, path, "RdcUsbQemuTakeOverHold", 0);
    }
    for (k = 0; k < lvCount[SET_NET]; k++) {
        if (envNt ? legacy_nt() || setEnv.Inst.Major > 6 ||
                    (setEnv.Inst.Major == 6 && setEnv.Inst.Minor >= 2)
                  : setEnv.Inst.Minor == 0) {
            break;  /* The adapter's test inputs belong to NDIS 5. */
        }
        driver_key_path(&gw.N[lvDev[SET_NET][k].Dn], path, sizeof(path));
        for (i = 0; i < sizeof(net) / sizeof(net[0]); i++) {
            ok = ok && set_report_input(f, path, net[i], 1);
        }
    }
    return ok;
}

/* ---- writing (one writer for the window, its elevated run and /set) ------- */

static int set_write_value(const char *path, const char *name, DWORD type,
                           const void *data, DWORD size, int create)
{
    HKEY k;
    LONG r;
    BYTE back[TRS_VAL_CHARS];
    DWORD kind = 0;
    DWORD n = sizeof(back);
    REGSAM access = KEY_SET_VALUE | KEY_QUERY_VALUE;

    if (create) {
        r = RegCreateKeyExA(HKEY_LOCAL_MACHINE, path, 0, NULL, 0, access,
                            NULL, &k, NULL);
    } else {
        r = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, access, &k);
    }
    if (r != ERROR_SUCCESS) {
        return size == 0 && r == ERROR_FILE_NOT_FOUND ? 0 : (int)r;
    }
    if (size == 0) {
        r = RegDeleteValueA(k, name);
        if (r == ERROR_SUCCESS || r == ERROR_FILE_NOT_FOUND) {
            r = RegQueryValueExA(k, name, NULL, &kind, NULL, &n) ==
                ERROR_FILE_NOT_FOUND ? ERROR_SUCCESS : -1;
        }
    } else {
        r = RegSetValueExA(k, name, 0, type, (const BYTE *)data, size);
        if (r == ERROR_SUCCESS &&
            (RegQueryValueExA(k, name, NULL, &kind, back, &n) != ERROR_SUCCESS ||
             kind != type || n != size || memcmp(back, data, size) != 0)) {
            r = -1;
        }
    }
    RegCloseKey(k);
    return (int)r;
}

static int set_write_dword(const char *path, const char *name, DWORD v,
                           int create)
{
    return set_write_value(path, name, REG_DWORD, &v, sizeof(v), create);
}

/* The backup and restore privileges of this process's token, switched on
 * for one write and given back (task 49.38: a drive's key that Windows
 * lets only SYSTEM write). 1 on, with what to give back in prev; 0 not
 * held, nothing changed. */
typedef struct _SET_TP2 {
    DWORD PrivilegeCount;
    LUID_AND_ATTRIBUTES Privileges[2];
} SET_TP2;

static int set_priv_on(HANDLE *token, SET_TP2 *prev)
{
    HMODULE adv = GetModuleHandleA("advapi32.dll");
    PFN_OPENTOKEN openToken = (PFN_OPENTOKEN)proc(adv, "OpenProcessToken");
    PFN_LOOKUPPRIV lookup = (PFN_LOOKUPPRIV)proc(adv, "LookupPrivilegeValueA");
    PFN_ADJUSTPRIV adjust = (PFN_ADJUSTPRIV)proc(adv, "AdjustTokenPrivileges");
    SET_TP2 tp;
    DWORD len = 0;

    *token = NULL;
    memset(prev, 0, sizeof(*prev));
    if (openToken == NULL || lookup == NULL || adjust == NULL ||
        !openToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY,
                   token)) {
        return 0;
    }
    memset(&tp, 0, sizeof(tp));
    tp.PrivilegeCount = 2;
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    tp.Privileges[1].Attributes = SE_PRIVILEGE_ENABLED;
    if (!lookup(NULL, "SeBackupPrivilege", &tp.Privileges[0].Luid) ||
        !lookup(NULL, "SeRestorePrivilege", &tp.Privileges[1].Luid) ||
        !adjust(*token, FALSE, (PTOKEN_PRIVILEGES)&tp, sizeof(*prev),
                (PTOKEN_PRIVILEGES)prev, &len)) {
        CloseHandle(*token);
        *token = NULL;
        return 0;
    }
    if (GetLastError() == ERROR_NOT_ALL_ASSIGNED) {
        adjust(*token, FALSE, (PTOKEN_PRIVILEGES)prev, 0, NULL, NULL);
        CloseHandle(*token);
        *token = NULL;
        return 0;
    }
    return 1;
}

static void set_priv_off(HANDLE token, SET_TP2 *prev)
{
    HMODULE adv = GetModuleHandleA("advapi32.dll");
    PFN_ADJUSTPRIV adjust = (PFN_ADJUSTPRIV)proc(adv, "AdjustTokenPrivileges");

    if (token == NULL) {
        return;
    }
    if (adjust != NULL && prev->PrivilegeCount > 0) {
        adjust(token, FALSE, (PTOKEN_PRIVILEGES)prev, 0, NULL, NULL);
    }
    CloseHandle(token);
}

/* One UAS drive's value (task 49.38; the owner's decision):
 * the drive's own key opened and written with the rights this process has;
 * on 2000 and later, where Windows may let only SYSTEM write it, refused
 * for access (or its Device Parameters not there), the drive's existing
 * Enum key opened - never made - and its Device Parameters opened or made
 * beneath it with the backup and restore privileges switched on for the
 * write, written, read back, the privileges given back. The key's owner
 * and its permissions are never changed. 0 done, else the error (-1 did
 * not read back). */
/* 1 when the drive is present now (the configuration manager finds its
 * devnode) and still on xhciuas with the same driver key: a key Windows
 * keeps for a drive unplugged is never written (task 49.38). */
static int set_dev_present(const DNODE *dn)
{
    char id[INST_ID_CHARS];
    char svc[64];
    char drv[sizeof(dn->Driver)];
    DWORD node = 0;

    if (api.Locate == NULL) {
        return 0;
    }
    tr_copy(id, dn->Id, sizeof(id));
    if (api.Locate(&node, id, 0) != TR_CR_SUCCESS) {
        return 0;
    }
    if (cm_prop(node, TR_CM_DRP_DRIVER, drv, sizeof(drv), NULL) !=
            TR_CR_SUCCESS || !tr_eq(drv, dn->Driver)) {
        return 0;
    }
    if (envNt) {
        return cm_prop(node, TR_CM_DRP_SERVICE, svc, sizeof(svc), NULL) ==
                   TR_CR_SUCCESS && tr_eq(svc, "rdcuas");
    }
    {
        /* 98 SE and ME bind it by the driver key's NTMPDriver (dn_read). */
        char path[400];
        char *dot;
        driver_key_path(dn, path, sizeof(path));
        if (reg_text(HKEY_LOCAL_MACHINE, path, "NTMPDriver", svc,
                     sizeof(svc)) <= 0) {
            return 0;
        }
        dot = strchr(svc, '.');
        if (dot != NULL) {
            *dot = '\0';
        }
        return tr_eq(svc, "rdcuas");
    }
}

/* ERROR_DEV_NOT_EXIST: set_write_dev's "the drive is not here now". */
#define SET_DEV_GONE        55
/* Written and read back, but the drive was gone when checked again. */
#define SET_DEV_LEFT        (-55)
/* ERROR_FILE_NOT_FOUND from the drive's key: its Device Parameters key is
 * not there, and the Tree never makes it (task 49.38, record 25). */
#define SET_DEV_NOKEY       2

static int set_write_dev(const DNODE *dn, const char *path, const char *name,
                         DWORD v)
{
    char inst[400];
    HKEY ik;
    HKEY k;
    HANDLE token;
    SET_TP2 prev;
    DWORD back = 0;
    DWORD kind = 0;
    DWORD bytes = sizeof(back);
    DWORD disp = 0;
    LONG r;
    int e;

    if (!set_dev_present(dn)) {
        return SET_DEV_GONE;
    }
    e = set_write_dword(path, name, v, 0);
    if (!envNt || e != ERROR_ACCESS_DENIED) {
        /* A key that is not there (ERROR_FILE_NOT_FOUND) is never made. */
        if (e == 0 && !set_dev_present(dn)) {
            return SET_DEV_LEFT;
        }
        return e;
    }
    tr_sprintf(inst, sizeof(inst), "SYSTEM\\CurrentControlSet\\Enum\\%s",
               dn->Id);
    r = RegOpenKeyExA(HKEY_LOCAL_MACHINE, inst, 0, KEY_QUERY_VALUE, &ik);
    if (r != ERROR_SUCCESS) {
        return (int)r;      /* the drive's entry is gone: nothing made */
    }
    /* Device Parameters must be there already: the backup-and-restore
     * open below would make it otherwise. A key that cannot be read but
     * is there (access denied) is there. */
    r = RegOpenKeyExA(ik, "Device Parameters", 0, KEY_QUERY_VALUE, &k);
    if (r == ERROR_SUCCESS) {
        RegCloseKey(k);
    } else if (r != ERROR_ACCESS_DENIED) {
        RegCloseKey(ik);
        return (int)r;
    }
    if (!set_priv_on(&token, &prev)) {
        RegCloseKey(ik);
        return e;
    }
    r = RegCreateKeyExA(ik, "Device Parameters", 0, NULL,
                        REG_OPTION_BACKUP_RESTORE,
                        KEY_SET_VALUE | KEY_QUERY_VALUE, NULL, &k, &disp);
    if (r == ERROR_SUCCESS && disp == REG_CREATED_NEW_KEY) {
        /* Deleted since it was found (the drive's uninstall, say): 2000
         * and XP have no privileged open of an existing key alone, so the
         * open made it again. Nothing is written into it, and it is left
         * as made, empty: a delete by name could take another's key. */
        RegCloseKey(k);
        r = SET_DEV_NOKEY;
    } else if (r == ERROR_SUCCESS) {
        r = RegSetValueExA(k, name, 0, REG_DWORD, (const BYTE *)&v, sizeof(v));
        if (r == ERROR_SUCCESS) {
            if (RegQueryValueExA(k, name, NULL, &kind, (BYTE *)&back, &bytes) !=
                ERROR_SUCCESS || kind != REG_DWORD || bytes != sizeof(back) ||
                back != v) {
                r = -1;
            }
        }
        RegCloseKey(k);
    }
    set_priv_off(token, &prev);
    RegCloseKey(ik);
    if (r == ERROR_SUCCESS && !set_dev_present(dn)) {
        return SET_DEV_LEFT;
    }
    return r == ERROR_SUCCESS ? 0 : (int)r;
}

static void set_say_error(TR_TEXT *t, const char *what, int err)
{
    if (err == SET_DEV_GONE) {
        tr_printf(t, "%s was not written: the drive is not connected now. "
                     "Close Settings and open it again.\n", what);
        return;
    }
    if (err == SET_DEV_NOKEY) {
        tr_printf(t, "%s was not written: the drive's Device Parameters key "
                     "is not there, and the RDC USB Tree does not make "
                     "it.\n", what);
        return;
    }
    if (err < 0) {
        tr_printf(t, "%s did not read back as written.\n", what);
    } else {
        tr_printf(t, "%s was not written (error %d%s).\n", what, err,
                  err == 5 ? ": Windows refused it" : "");
    }
}

typedef struct _SET_DEST {
    const DNODE *Device;     /* NULL for a fixed key */
    char Path[TRS_DEST_CHARS];
} SET_DEST;

typedef struct _SET_PLAN {
    int Count;
    SET_DEST Dest[TR_MAX_CTRL];
} SET_PLAN;

static LONG set_query_value(const char *path, const char *name, DWORD *type,
                            BYTE *data, DWORD *size)
{
    HKEY key;
    LONG result = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_QUERY_VALUE, &key);

    if (result == ERROR_SUCCESS) {
        result = RegQueryValueExA(key, name, NULL, type, data, size);
        RegCloseKey(key);
    }
    return result;
}

static int set_write_plan(TR_TEXT *t, const TRS_ROW *r, const SET_PLAN *plan,
                          const char *canon, int *changed)
{
    DWORD v = (DWORD)strtoul(canon, NULL, 10);
    int k;
    int failed = 0;

    for (k = 0; k < plan->Count; k++) {
        const SET_DEST *dest = &plan->Dest[k];
        const DNODE *dn = dest->Device;
        int remove = tr_eq(canon, "delete");
        int text = set_is_text(r) || (r->Tab == TRS_TAB_NET && !legacy_nt());
        DWORD type = text ? REG_SZ : REG_DWORD;
        const void *value = text ? (const void *)canon : (const void *)&v;
        DWORD bytes = text ? (DWORD)strlen(canon) + 1 : sizeof(v);
        DWORD storedType = 0;
        BYTE data[INST_TEXT_CHARS + 2];
        DWORD storedBytes = sizeof(data) - 1;
        LONG result = set_query_value(dest->Path, r->Name, &storedType, data,
                                      &storedBytes);
        int e;

        if (remove && result == ERROR_FILE_NOT_FOUND) {
            continue;
        }
        if (!remove && result == ERROR_SUCCESS && storedBytes < sizeof(data)) {
            TRS_RAW raw;
            data[storedBytes] = '\0';
            trs_raw_from_query_row(r, TRS_Q_OK, storedType, storedBytes, data, &raw);
            if (r->Tab == TRS_TAB_NET && !legacy_nt()) {
                trs_adapter_number(&raw);
            }
            if (set_raw_is(r, &raw, canon)) {
                continue;
            }
        }
        if (dn != NULL && set_driver_of(r) == SET_UAS && set_native_uas(dn)) {
            e = set_write_dev(dn, dest->Path, r->Name, v);
            if (e == SET_DEV_LEFT) {
                tr_printf(t, "%s for %s was written, but the drive left "
                             "meanwhile: it takes effect when it is plugged "
                             "in again.\n", r->Name, dn_name(dn));
                *changed = 1;
                continue;
            }
        } else if (r->Tab == TRS_TAB_CLASS && result != ERROR_SUCCESS &&
                   result != ERROR_FILE_NOT_FOUND && result != ERROR_MORE_DATA) {
            e = (int)result;
        } else {
            int create = !remove && (trs_loc(r) == TRS_LOC_USBSTOR ||
                         (dn == NULL && tr_eq(dest->Path, TR_LV_MACHINE_KEY) &&
                          (!set_drvlike(r) || legacy_nt())));
            e = set_write_value(dest->Path, r->Name, type, value,
                                remove ? 0 : bytes, create);
        }
        if (e == 0 || e == -1) {
            *changed = 1;
        }
        if (e != 0) {
            char what[400];
            tr_sprintf(what, sizeof(what), "%s [%s]", r->Name, dest->Path);
            set_say_error(t, what, e);
            failed = 1;
        }
    }
    return failed;
}

/* The changes checked as a whole, nothing written: 0, or INST_EXIT_REFUSED
 * with the refusal in t. /set checks first, so that a refused change prints
 * its refusal alone, with no value's note before it (TRSETWARN.1). rows,
 * canon and scopes for set_apply's writes. gw is walked by the caller. */
/* set_check routes a plain shared name only while this is set: the
 * command line's first check in run_set (design record 0255). */
static int setRouteNames;

static int set_check(const TRS_CHANGE *c, int n, TR_TEXT *t,
                     const TRS_ROW **rows, char (*canon)[TRS_VAL_CHARS],
                     int *scopes, const char **fixed)
{
    int i;
    int j;
    const char *why;

    if (n <= 0 || n > TRS_MAX_CHANGES) {
        tr_put(t, "No setting was given; nothing was changed.");
        return INST_EXIT_REFUSED;
    }
    if (set_setup_running()) {
        tr_put(t, "Setup is running: try again when it has finished. "
                  "Nothing was changed.");
        return INST_EXIT_REFUSED;
    }
    set_env(&setEnv);
    for (i = 0; i < n; i++) {
        const TRS_ROW *r = trs_row_find(c[i].Name);
        char rkey[TRS_NAME_CHARS];
        /* Design record 0255: a name both the USB and the rdcuehci tab
         * have, typed on the command line (setRouteNames), is rdcuehci's
         * where no controller runs rdcuxhci and one runs rdcuehci, or where
         * /on names an rdcuehci controller; run_set then gives the change
         * its row's key. A change the window made names its row by its key
         * already and is never routed: one whose driver's controllers are
         * gone is refused below. */
        if (setRouteNames) {
            r = trs_route_name(r, setEnv.Inst.AnyXhci,
                               setEnv.AnyEhci || setEnv.UnresolvedEhci,
                               lv_has_controller_id(c[i].On, TR_LV_EHCI),
                               set_scope_of(TR_LV_XHCI98, c[i].On) >= 0);
        }
        rows[i] = r;
        if (r == NULL) {
            tr_printf(t, "%s is not a setting the RDC USB Tree changes; "
                         "see SETTINGS.TXT in the download. Nothing was changed.",
                         c[i].Name);
            return INST_EXIT_REFUSED;
        }
        /* Refusals name the row as /set takes it (ehci: for a twin). */
        trs_row_key(r, rkey, sizeof(rkey));
        why = set_route_limit(r, c[i].On);
        if (why != NULL) {
            tr_printf(t, "%s: %s Nothing was changed.", rkey, why);
            return INST_EXIT_REFUSED;
        }
        if (!trs_parse(r, &setEnv, c[i].Value, canon[i], sizeof(canon[i]),
                       &why)) {
            tr_printf(t, "%s=%s: %s. Nothing was changed.", rkey,
                     c[i].Value, why);
            return INST_EXIT_REFUSED;
        }
        scopes[i] = -1;
        fixed[i] = set_drvlike(r) ? NULL : set_fixed_key(r);
        if (trs_legacy_machine(r, &setEnv, c[i].On[0] != '\0')) {
            fixed[i] = TR_LV_MACHINE_KEY;
        }
        if (c[i].On[0] != '\0') {
            TRS_RAW m;
            if (fixed[i] != NULL) {
                tr_printf(t, "%s is one value for the whole computer: it "
                             "takes no /on. Nothing was changed.", rkey);
                return INST_EXIT_REFUSED;
            }
            scopes[i] = set_scope_of(set_driver_of(r), c[i].On);
            if (scopes[i] < 0) {
                tr_printf(t, "%s is not one of the %s %s sets. "
                             "Nothing was changed.", c[i].On,
                         set_driver_of(r) == SET_UAS ? "UAS drives"
                       : set_driver_of(r) == SET_CLASS ? "class devices"
                       : set_driver_of(r) == SET_NET ? "network adapters"
                                                     : "controllers",
                         rkey);
                return INST_EXIT_REFUSED;
            }
            if (!set_dev_takes(r, set_driver_of(r), scopes[i])) {
                if (set_driver_of(r) == SET_UAS) {
                    tr_printf(t, "The UAS drive %s does not take %s. "
                                 "Nothing was changed.", c[i].On, rkey);
                    return INST_EXIT_REFUSED;
                }
                if (set_driver_of(r) == SET_CLASS) {
                    tr_printf(t, "%s is not a setting of this computer. "
                                 "Nothing was changed.", rkey);
                    return INST_EXIT_REFUSED;
                }
                tr_printf(t, "The port switchover does not apply to %s, so "
                             "its driver never reads %s. Nothing was "
                             "changed.", c[i].On, rkey);
                return INST_EXIT_REFUSED;
            }
            if (c[i].Drv[0] != '\0' &&
                !tr_eq(set_device_at(set_driver_of(r), scopes[i])->Driver,
                       c[i].Drv)) {
                /* Task 49.38: the window's drive, not another one Windows
                 * has given that instance since. */
                tr_printf(t, "%s is not the device the Settings window "
                             "showed (its driver key changed). Close "
                             "Settings and open it again. Nothing was "
                             "changed.", c[i].On);
                return INST_EXIT_REFUSED;
            }
            set_raw_machine(r, &m);
            if (m.State == TRS_RAW_DWORD || m.State == TRS_RAW_OTHER) {
                tr_printf(t, "%s is set machine-wide (Services\\RdcUsb), which "
                             "every controller uses: to give one controller "
                             "its own value, delete the machine-wide value "
                             "first. Nothing was changed.", rkey);
                return INST_EXIT_REFUSED;
            }
        } else if (set_drvlike(r) && fixed[i] == NULL) {
            TRS_RAW m;
            if (lvCount[set_driver_of(r)] == 0 ||
                (trs_loc(r) == TRS_LOC_CTRL && setEnv.PswXhci == 0)) {
                tr_printf(t, "No %s here takes %s. Nothing was changed.",
                         set_driver_of(r) == SET_UAS ? "UAS drive"
                       : set_driver_of(r) == SET_NET ? "network adapter"
                                                     : "controller",
                         rkey);
                return INST_EXIT_REFUSED;
            }
            /* Every controller's own key: only from a whole reading. */
            set_raw_machine(r, &m);
            if (m.State == TRS_RAW_DWORD || m.State == TRS_RAW_OTHER) {
                fixed[i] = TR_LV_MACHINE_KEY;
            }
            if (set_driver_of(r) == SET_NET && legacy_nt() && !setLegacyNetWhole) {
                tr_printf(t, "The network adapter list could not be read whole, so "
                             "%s cannot be set for every adapter. Nothing was changed.",
                          rkey);
                return INST_EXIT_REFUSED;
            }
            if (gw.Bad != 0 && fixed[i] == NULL &&
                !(set_driver_of(r) == SET_NET && legacy_nt())) {
                tr_printf(t, "The device list could not be read whole, so "
                             "%s cannot be set for every controller. "
                             "Nothing was changed.", rkey);
                return INST_EXIT_REFUSED;
            }
        }
        for (j = 0; j < i; j++) {
            if (rows[j] == r && scopes[j] == scopes[i]) {
                tr_printf(t, "%s is given twice. Nothing was changed.",
                         rkey);
                return INST_EXIT_REFUSED;
            }
        }
    }
    return 0;
}

static int set_resolve(const TRS_CHANGE *c, int n, TR_TEXT *t,
                       const TRS_ROW **rows, char (*canon)[TRS_VAL_CHARS],
                       int *scopes, const char **fixed, SET_PLAN *plan)
{
    int i, j, a, b;

    if (set_check(c, n, t, rows, canon, scopes, fixed) != 0) {
        return INST_EXIT_REFUSED;
    }
    for (i = 0; i < n; i++) {
        int d = set_driver_of(rows[i]);
        SET_PLAN *p = &plan[i];

        p->Count = 0;
        if (fixed[i] != NULL) {
            p->Dest[0].Device = NULL;
            tr_copy(p->Dest[0].Path, fixed[i], sizeof(p->Dest[0].Path));
            p->Count = 1;
        } else {
            for (a = 0; a < lvCount[d]; a++) {
                SET_DEST *dest;
                if ((scopes[i] >= 0 && scopes[i] != a) ||
                    !set_dev_takes(rows[i], d, a)) {
                    continue;
                }
                dest = &p->Dest[p->Count++];
                dest->Device = set_device_at(d, a);
                set_target_path(rows[i], dest->Device, dest->Path,
                                sizeof(dest->Path));
            }
        }
        if (p->Count == 0) {
            tr_printf(t, "No device here takes %s. Nothing was changed.", rows[i]->Name);
            return INST_EXIT_REFUSED;
        }
        if (c[i].Dest[0] != '\0' &&
            (p->Count != 1 || !tr_eq(c[i].Dest, p->Dest[0].Path))) {
            tr_put(t, "A settings destination changed. Open Settings again. "
                      "Nothing was changed.");
            return INST_EXIT_REFUSED;
        }
        for (j = 0; j < i; j++) {
            if (!tr_eq(rows[i]->Name, rows[j]->Name) ||
                strcmp(canon[i], canon[j]) == 0) {
                continue;
            }
            for (a = 0; a < p->Count; a++) {
                for (b = 0; b < plan[j].Count; b++) {
                    if (tr_eq(p->Dest[a].Path, plan[j].Dest[b].Path)) {
                        tr_printf(t, "%s has conflicting values for [%s]. "
                                     "Nothing was changed.", rows[i]->Name,
                                  p->Dest[a].Path);
                        return INST_EXIT_REFUSED;
                    }
                }
            }
        }
    }
    return 0;
}

/* The changes checked as a whole (set_check), then written; the outcome
 * into msg (LF lines) and the sum of what they take. XHCIINST's exit code
 * (record 23 section 7.4). gw is walked by the caller. */
static int set_apply(const TRS_CHANGE *c, int n, char *msg, size_t cap,
                     TRS_SUM *sum, int *ok)
{
    static char canon[TRS_MAX_CHANGES][TRS_VAL_CHARS];
    static const TRS_ROW *rows[TRS_MAX_CHANGES];
    static int scopes[TRS_MAX_CHANGES];
    static const char *fixed[TRS_MAX_CHANGES];
    TR_TEXT t;
    SET_PLAN *plan;
    int i;
    int failed = 0;
    int wrote = 0;
    char vt[160];

    tr_text_init(&t, msg, cap);
    trs_sum_init(sum);
    for (i = 0; ok != NULL && i < n && i < TRS_MAX_CHANGES; i++) {
        ok[i] = 0;
    }
    if (n <= 0 || n > TRS_MAX_CHANGES) {
        tr_put(&t, "No setting was given; nothing was changed.");
        return INST_EXIT_REFUSED;
    }
    plan = (SET_PLAN *)malloc(n * sizeof(*plan));
    if (plan == NULL) {
        tr_put(&t, "There is not enough memory to check the settings destinations.");
        return INST_EXIT_REFUSED;
    }
    if (set_resolve(c, n, &t, rows, canon, scopes, fixed, plan) != 0) {
        free(plan);
        return INST_EXIT_REFUSED;
    }
    for (i = 0; i < n; i++) {
        const TRS_ROW *r = rows[i];
        int machineIrq = fixed[i] != NULL &&
                         tr_eq(fixed[i], TR_LV_MACHINE_KEY) &&
                         tr_eq(r->Name, "RdcUsbInterruptMode");
        int changed = 0;
        int bad = 0;
        char key[TRS_NAME_CHARS];
        /* the result names the row as /set takes it: ehci: on the
         * rdcuehci tab's twin of a shared name (design record 0255) */
        trs_row_key(r, key, sizeof(key));
        set_change_text(r, canon[i], vt, sizeof(vt));
        {
            DWORD v = (DWORD)strtoul(canon[i], NULL, 10);
            if (inst_eq(r->Name, "RdcUsbSilentInstall") && v == 1) {
                /* Setup's order: the list merged and checked first, even
                 * where the switch already reads 1, then the switch. */
                char *text = set_silent_text();
                int w = 0;
                int values = 0;
                int sm = text != NULL ? inst_silent_merge(text, &w, &values)
                                      : INST_SM_MISMATCH;
                free(text);
                if (w) {
                    changed = 1;
                }
                if (sm != INST_SM_DONE) {
                    tr_put(&t, "The SilentClasses list could not be put in "
                               "place: silent install is not turned on.\n");
                    bad = 1;
                }
            }
            if (!bad) {
                bad = set_write_plan(&t, r, &plan[i], canon[i], &changed);
            }
        }
        if (bad) {
            failed = 1;
            if (changed) {
                trs_sum_add(sum, r, envNt);
                if (machineIrq) {
                    sum->CycleAll = 0;
                }
                wrote = 1;
            }
            continue;
        }
        if (ok != NULL) {
            ok[i] = 1;
        }
        if (changed) {
            wrote = 1;
            trs_sum_add(sum, r, envNt);
            if (machineIrq || (fixed[i] != NULL && legacy_nt() &&
                               trs_legacy_machine(r, &setEnv, scopes[i] >= 0))) {
                sum->Restart = 1;
                sum->CycleAll = 0;
            }
            if (scopes[i] >= 0) {
                tr_printf(&t, "%s set to %s for %s.\n", key, vt,
                          dn_name(set_device_at(set_driver_of(r), scopes[i])));
            } else {
                tr_printf(&t, "%s set to %s.\n", key, vt);
            }
        } else {
            tr_printf(&t, "%s stays %s: it already is.\n", key, vt);
        }
    }
    free(plan);
    if (!wrote && !failed) {
        tr_text_init(&t, msg, cap);
        tr_put(&t, "Nothing was changed: every value already had the value "
                   "given.");
        return INST_EXIT_DONE;
    }
    if (sum->Restart || sum->Replug) {
        char st[1024];
        trs_sum_text(sum, envNt, st, sizeof(st));
        tr_put(&t, st);
    }
    /* Plain LF lines, none at the end, as lv_set's. */
    while (t.Len > 0 && msg[t.Len - 1] == '\n') {
        msg[--t.Len] = '\0';
    }
    return trs_sum_exit(sum, 0, failed);
}

/* Rights for a write: 98 SE and ME, and an administrator, write directly
 * (lv_need_elev). */

/* ---- the window --------------------------------------------------------- */

typedef struct _SETSTG {
    const TRS_ROW *R;
    char On[TR_ID_CHARS];       /* the controller's instance id, "" every */
    char Value[TRS_VAL_CHARS];
} SETSTG;

static SETSTG setStg[TRS_MAX_CHANGES];
static int setStgN;
static int setTab;
static int setAdv;
static int setScope = -1;
static int setScopeUas = -1;        /* the drive rows' scope (task 49.38)  */
static int setComboUas;             /* the combo lists the UAS drives      */
static int setFocusUas = -1;        /* opened on a UAS drive: its index    */
static char setFind[TR_SET_ARG_CHARS]; /* the Find box's text (task 49.38) */

/* "Show advanced settings", or a search on: the advanced rows and their
 * advanced choices are offered (task 49.38). */
static int set_adv_now(void)
{
    return setAdv || !inst_has_text("", setFind);
}

/* The changes not applied on this tab that the search hides. */
static int set_hidden_staged(void)
{
    int i;
    int n = 0;

    for (i = 0; i < setStgN; i++) {
        if (setStg[i].R->Tab == setTab &&
            !trs_listed(setStg[i].R, &setEnv, setAdv, setFind)) {
            n++;
        }
    }
    return n;
}
#define SET_ROWS_MAX        160     /* a tab's rows (task 49.38: about 80) */
static const TRS_ROW *setRows[SET_ROWS_MAX];
static int setRowN;
static int setFocusTab = -1;
static int setFocusScope = -1;
static int setFilling;
static const TRS_ROW *setNumRow;   /* the row the number box shows      */
static int setNumDirty;             /* typed in since it was filled      */
static char setScopeId[TR_ID_CHARS]; /* the chosen controller's id, ""    */

static int set_tab_shown(int tab)
{
    if (tab == TRS_TABS) {
        return 1;               /* the tool's own tab, always */
    }
    if (tab == TRS_TAB_USB) {
        return legacy_nt() || lvCount[TR_LV_XHCI98] > 0 || setEnv.Boot ||
               lvCount[SET_UAS] > 0 ||
               trs_state(trs_row_find("RdcUsbUasMaxRequestKB"), &setEnv) == TRS_SHOW;
    }
    if (tab == TRS_TAB_EHCI) {
        return legacy_nt() || lvCount[TR_LV_EHCI] > 0;
    }
    if (tab == TRS_TAB_CLASS) {
        return setEnv.ClassRows != 0;
    }
    if (tab == TRS_TAB_NET) {
        return setEnv.Adapters > 0;
    }
    return tab == TRS_TAB_CM &&
           (legacy_nt() || lvCount[TR_LV_XHCICM] > 0 || setEnv.Pfw || setEnv.Mark);
}

/* The instance id a scope names now, "" for every device. */
static const char *set_scope_id(const TRS_ROW *r, int scope)
{
    int d = set_driver_of(r);

    if ((d < TR_LV_DRIVERS && trs_legacy_machine(r, &setEnv, 1)) ||
        scope < 0 || scope >= lvCount[d]) {
        return "";
    }
    return set_device_at(d, scope)->Id;
}

static int set_stg_find(const TRS_ROW *r, int scope)
{
    const char *id = set_scope_id(r, scope);
    int i;

    for (i = 0; i < setStgN; i++) {
        if (setStg[i].R == r && tr_eq(setStg[i].On, id)) {
            return i;
        }
    }
    return -1;
}

static int set_row_scope(const TRS_ROW *r)
{
    if (trs_drive_row(r)) {
        return setScopeUas;
    }
    return set_drvlike(r) && trs_scoped(r) &&
           !trs_legacy_machine(r, &setEnv, 1) ? setScope : -1;
}

static void set_pend_add(const TRS_ROW *r)
{
    int i;

    if (trs_apply(r, envNt) == TRS_AP_REPLUG ||
        trs_apply(r, envNt) == TRS_AP_NOW) {
        return;
    }
    for (i = 0; i < setPendN; i++) {
        if (setPend[i] == r) {
            return;
        }
    }
    if (setPendN < SET_PEND_MAX) {
        setPend[setPendN++] = r;
    }
}

typedef BOOL (WINAPI *PFN_SHOWSCROLLBAR)(HWND, int, BOOL);

/* Settings' heading, a read-only box that scrolls (record 25 section 28
 * item 4): its bar, and its stop of the Tab key, only while the text needs
 * more lines than the box shows. The lines are counted with the bar shown,
 * so that a text that fits at that width fits without the bar too.
 * ShowScrollBar is looked up at run time, as the monitor routines are, so
 * the import table keeps to xhcitr-imports.allow; without it the bar
 * stays. */
static void set_head_text(HWND dlg, const char *text)
{
    HWND h = GetDlgItem(dlg, IDC_S_HEAD);
    PFN_SHOWSCROLLBAR show =
        (PFN_SHOWSCROLLBAR)proc(GetModuleHandleA("user32.dll"), "ShowScrollBar");
    TEXTMETRICA tm;
    HGDIOBJ font;
    HGDIOBJ old;
    HDC dc;
    RECT r;
    LONG style;
    int lines;
    int fits = 0;

    if (show != NULL) {
        show(h, SB_VERT, TRUE);
    }
    SetWindowTextA(h, text);
    if (show != NULL) {
        lines = (int)SendMessageA(h, EM_GETLINECOUNT, 0, 0);
        SendMessageA(h, EM_GETRECT, 0, (LPARAM)&r);
        dc = GetDC(h);
        if (dc != NULL) {
            font = (HGDIOBJ)SendMessageA(h, WM_GETFONT, 0, 0);
            old = font != NULL ? SelectObject(dc, font) : NULL;
            if (GetTextMetricsA(dc, &tm) && tm.tmHeight > 0) {
                fits = lines <= (r.bottom - r.top) / tm.tmHeight;
            }
            if (old != NULL) {
                SelectObject(dc, old);
            }
            ReleaseDC(h, dc);
        }
        if (fits) {
            show(h, SB_VERT, FALSE);
        }
    }
    style = GetWindowLongA(h, GWL_STYLE);
    SetWindowLongA(h, GWL_STYLE, fits ? (style & ~WS_TABSTOP)
                                      : (style | WS_TABSTOP));
}

static void set_head(HWND dlg)
{
    /* Every row waiting for a restart, each name with its comma. */
    char text[SET_PEND_MAX * (TRS_NAME_MAX + 2) + 64];
    TR_TEXT t;
    int i;

    tr_text_init(&t, text, sizeof(text));
    if (set_hidden_staged() > 0) {
        int h = set_hidden_staged();
        if (h == 1) {
            tr_put(&t, "1 change not applied is hidden by Find; Apply "
                       "applies it too.");
        } else {
            tr_printf(&t, "%d changes not applied are hidden by Find; "
                          "Apply applies them too.", h);
        }
    } else if (setPendN > 0) {
        tr_put(&t, "Changed, waiting for a restart:");
        for (i = 0; i < setPendN; i++) {
            char key[TRS_NAME_CHARS];
            trs_row_key(setPend[i], key, sizeof(key));
            tr_printf(&t, "%s %s", i == 0 ? "" : ",", key);
        }
        tr_put(&t, ".");
    } else if (!inst_has_text("", setFind)) {
        tr_put(&t, "Showing every setting that matches, advanced ones too.");
    } else if (lv_need_elev()) {
        tr_put(&t, "A change needs administrator rights: Apply asks for them.");
    } else {
        tr_put(&t, "Choose a setting, then its value; Apply saves the changes.");
    }
    set_head_text(dlg, text);
    ShowWindow(GetDlgItem(dlg, IDC_S_RESTART), setPendN > 0 ? SW_SHOW : SW_HIDE);
}

/* The scope combo of the tab: every controller, then each one. */
static void set_fill_scope(HWND dlg)
{
    HWND cb = GetDlgItem(dlg, IDC_S_SCOPE);
    int d = set_tab_driver(setTab);
    int k;
    char text[300];

    SendMessageA(cb, CB_RESETCONTENT, 0, 0);
    if (setComboUas && setTab == TRS_TAB_USB) {
        /* A drive row selected (task 49.38): the drives. */
        SendMessageA(cb, CB_ADDSTRING, 0, (LPARAM)"Every UAS drive here");
        for (k = 0; k < lvCount[SET_UAS]; k++) {
            const DNODE *n = &gw.N[lvDev[SET_UAS][k].Dn];
            tr_sprintf(text, sizeof(text), "%s  %s", dn_name(n), n->Id);
            SendMessageA(cb, CB_ADDSTRING, 0, (LPARAM)text);
        }
        if (setScopeUas >= lvCount[SET_UAS]) {
            setScopeUas = -1;
        }
        SendMessageA(cb, CB_SETCURSEL, (WPARAM)(setScopeUas + 1), 0);
        EnableWindow(cb, lvCount[SET_UAS] > 1 || setScopeUas >= 0);
        return;
    }
    SendMessageA(cb, CB_ADDSTRING, 0, (LPARAM)(d == TR_LV_XHCICM
                                                   ? "Every Thunderbolt / USB4 controller"
                                               : d == SET_CLASS ? "Every RDC class device"
                                               : d == SET_NET ? "Every RDC network adapter"
                                                               : "Every RDC USB controller"));
    for (k = 0; k < lvCount[d]; k++) {
        const DNODE *n = set_device_at(d, k);
        INST_U32 vd = 0;
        if (d == SET_NET || d == SET_CLASS) {
            tr_sprintf(text, sizeof(text), "%s  %s", dn_name(n), n->Id);
            SendMessageA(cb, CB_ADDSTRING, 0, (LPARAM)text);
            continue;
        }
        inst_pci_vendev(first_hw(n), &vd);
        if (n->HasLoc) {
            tr_sprintf(text, sizeof(text), "%s  %04lX:%04lX  PCI %lu:%lu.%lu",
                       dn_name(n), (unsigned long)(vd & 0xFFFFUL),
                       (unsigned long)(vd >> 16), (unsigned long)n->Bus,
                       (unsigned long)((n->Addr >> 16) & 0xFFFFUL),
                       (unsigned long)(n->Addr & 0xFFFFUL));
        } else {
            tr_sprintf(text, sizeof(text), "%s  %04lX:%04lX", dn_name(n),
                       (unsigned long)(vd & 0xFFFFUL), (unsigned long)(vd >> 16));
        }
        SendMessageA(cb, CB_ADDSTRING, 0, (LPARAM)text);
    }
    if (setScope >= lvCount[d]) {
        setScope = -1;
    }
    SendMessageA(cb, CB_SETCURSEL, (WPARAM)(setScope + 1), 0);
    EnableWindow(cb, lvCount[d] > 1 || setScope >= 0);
}

static const TRS_ROW *set_selected(HWND dlg);

/* The setting index is item data in both controls; headers carry -1. */
static int set_item_index(HWND list, int item)
{
#ifdef RDCU_TREE_EARLY
    return (int)SendMessageA(list, LB_GETITEMDATA, item, 0);
#else
    LVITEMA it;
    memset(&it, 0, sizeof(it));
    it.mask = LVIF_PARAM;
    it.iItem = item;
    return SendMessageA(list, LVM_GETITEMA, 0, (LPARAM)&it)
        ? (int)it.lParam : -1;
#endif
}

static int set_list_selection(HWND list)
{
#ifdef RDCU_TREE_EARLY
    return (int)SendMessageA(list, LB_GETCURSEL, 0, 0);
#else
    return (int)SendMessageA(list, LVM_GETNEXTITEM, (WPARAM)-1, LVNI_SELECTED);
#endif
}

static void set_select_item(HWND list, int item)
{
#ifdef RDCU_TREE_EARLY
    SendMessageA(list, LB_SETCURSEL, item, 0);
#else
    LVITEMA si;
    memset(&si, 0, sizeof(si));
    si.stateMask = LVIS_SELECTED | LVIS_FOCUSED;
    si.state = LVIS_SELECTED | LVIS_FOCUSED;
    SendMessageA(list, LVM_SETITEMSTATE, item, (LPARAM)&si);
    SendMessageA(list, LVM_ENSUREVISIBLE, item, FALSE);
#endif
}

static void set_list_add(HWND list, int row, int index, char *label,
                         char *shown, char *def)
{
#ifdef RDCU_TREE_EARLY
    char text[640];
    int item;
    HDC dc;
    SIZE size;
    HGDIOBJ font;
    HGDIOBJ old;

    (void)row;
    if (shown != NULL) {
        tr_sprintf(text, sizeof(text), "%s    %s    (default: %s)",
                   label, shown, def);
        label = text;
    }
    item = (int)SendMessageA(list, LB_ADDSTRING, 0, (LPARAM)label);
    if (item < 0) {
        return;
    }
    SendMessageA(list, LB_SETITEMDATA, item, index);
    dc = GetDC(list);
    if (dc != NULL) {
        font = (HGDIOBJ)SendMessageA(list, WM_GETFONT, 0, 0);
        old = font != NULL ? SelectObject(dc, font) : NULL;
        if (GetTextExtentPoint32A(dc, label, (int)strlen(label), &size) &&
            size.cx + 8 > SendMessageA(list, LB_GETHORIZONTALEXTENT, 0, 0)) {
            SendMessageA(list, LB_SETHORIZONTALEXTENT, size.cx + 8, 0);
        }
        if (old != NULL) {
            SelectObject(dc, old);
        }
        ReleaseDC(list, dc);
    }
#else
    LVITEMA it;
    memset(&it, 0, sizeof(it));
    it.mask = LVIF_TEXT | LVIF_PARAM;
    it.iItem = row;
    it.pszText = label;
    it.lParam = index;
    SendMessageA(list, LVM_INSERTITEMA, 0, (LPARAM)&it);
    if (shown != NULL) {
        it.mask = LVIF_TEXT;
        it.iSubItem = 1;
        it.pszText = shown;
        SendMessageA(list, LVM_SETITEMTEXTA, row, (LPARAM)&it);
        it.iSubItem = 2;
        it.pszText = def;
        SendMessageA(list, LVM_SETITEMTEXTA, row, (LPARAM)&it);
    }
#endif
}

static void set_fill_list(HWND dlg)
{
    HWND lv = GetDlgItem(dlg, IDC_S_LIST);
    char now[200];
    char shown[300];
    char def[160];
    char nv[160];
    int i;
    int row = 0;
    const char *sep = NULL;
    int sel = set_list_selection(lv);
    const TRS_ROW *was = set_selected(dlg);
    int selRow = -1;
    int firstItem = -1;     /* the first setting listed, not a header */

    setFilling = 1;
#ifdef RDCU_TREE_EARLY
    SendMessageA(lv, LB_RESETCONTENT, 0, 0);
    SendMessageA(lv, LB_SETHORIZONTALEXTENT, 0, 0);
#else
    SendMessageA(lv, LVM_DELETEALLITEMS, 0, 0);
#endif
    setRowN = 0;
    for (i = 0; i < trs_row_count() && setRowN < SET_ROWS_MAX; i++) {
        const TRS_ROW *r = trs_row_at(i);
        int s;
        char key[TRS_NAME_CHARS];
        /* Task 49.38: the rows the Find box lists (all of them when it is
         * empty); a staged change of a row it hides stays staged. */
        if (r->Tab != setTab || !trs_listed(r, &setEnv, setAdv, setFind)) {
            continue;
        }

        /* A header above each advanced group (task 49.38): "Advanced
         * settings", then each group's own (instValues[]'s Group). */
        if (r->View == TRS_VIEW_ADV) {
            const INST_VALUE *gv = trs_value(r);
            const char *g = gv != NULL && gv->Group != NULL
                                ? gv->Group : "Advanced settings";
            if (sep == NULL || strcmp(sep, g) != 0) {
                sep = g;
                set_list_add(lv, row++, -1, (char *)sep, NULL, NULL);
            }
        }
        set_now(r, set_row_scope(r), now, sizeof(now));
        s = set_stg_find(r, set_row_scope(r));
        if (s >= 0) {
            /* The whole change is in the note below the list. */
            set_change_text(r, setStg[s].Value, nv, sizeof(nv));
            tr_sprintf(shown, sizeof(shown), "-> %s", nv);
        } else if (trs_state(r, &setEnv) == TRS_GREY) {
            tr_copy(shown, "not used here", sizeof(shown));
        } else {
            tr_copy(shown, now, sizeof(shown));
        }
        set_default_text(r, def, sizeof(def));
        {
            /* The value alone: its meaning is the choice's. */
            char *dm = strstr(def, " - ");
            if (dm != NULL) {
                *dm = '\0';
            }
        }
        if (r == was) {
            selRow = row;
        }
        if (firstItem < 0) {
            firstItem = row;
        }
        setRows[setRowN] = r;
        trs_row_key(r, key, sizeof(key));
        tr_sprintf(nv, sizeof(nv), "%s%s", s >= 0 ? "* " : "", key);
        set_list_add(lv, row++, setRowN++, nv, shown, def);
    }
    if (row == 0 && !inst_has_text("", setFind)) {
        char none[TR_SET_ARG_CHARS + 40];
        tr_sprintf(none, sizeof(none), "No setting matches \"%s\".", setFind);
        set_list_add(lv, row++, -1, none, NULL, NULL);
    }
    if (was != NULL) {
        /* The same row selected again where it is still listed. */
        sel = selRow;
    }
    if (sel < 0 || sel >= row) {
        sel = firstItem;    /* -1: only the no-match line, none selected */
    }
    if (row > 0 && sel >= 0) {
        set_select_item(lv, sel);
    }
    setFilling = 0;
}

/* The selected row, or NULL (the separator, or none). */
static const TRS_ROW *set_selected(HWND dlg)
{
    HWND lv = GetDlgItem(dlg, IDC_S_LIST);
    int sel = set_list_selection(lv);
    int index = sel >= 0 ? set_item_index(lv, sel) : -1;

    return index >= 0 && index < setRowN ? setRows[index] : NULL;
}

/* The selected row's note and choice. */
static void set_fill_choice(HWND dlg)
{
    const TRS_ROW *r = set_selected(dlg);
    HWND cb = GetDlgItem(dlg, IDC_S_CHOICE);
    HWND num = GetDlgItem(dlg, IDC_S_NUM);
    char note[1200];
    char text[300];
    char now[64];
    TR_TEXT t;
    INST_U32 vals[32];
    int n;
    int k;
    int cur = -1;
    int editable;
    int range;
    const INST_VALUE *v;
    char caution[1024];

    if (r != NULL && (trs_drive_row(r)) != setComboUas) {
        setComboUas = trs_drive_row(r);
        set_fill_scope(dlg);
    }
    setFilling = 1;
    setNumRow = NULL;
    setNumDirty = 0;
    SendMessageA(cb, CB_RESETCONTENT, 0, 0);
    tr_text_init(&t, note, sizeof(note));
    if (r == NULL) {
        tr_put(&t, "Select a setting.");
        SetDlgItemTextA(dlg, IDC_S_NOTE, note);
        ShowWindow(cb, SW_SHOW);
        ShowWindow(num, SW_HIDE);
        SetDlgItemTextA(dlg, IDC_S_RANGE, "");
        ShowWindow(GetDlgItem(dlg, IDC_S_RANGE), SW_HIDE);
        EnableWindow(cb, FALSE);
        EnableWindow(GetDlgItem(dlg, IDC_S_DEF), FALSE);
        setFilling = 0;
        return;
    }
    editable = trs_state(r, &setEnv) == TRS_SHOW;
    if (set_route_limit(r, set_scope_id(r, set_row_scope(r))) != NULL) {
        editable = 0;
    }
    if (set_drvlike(r) && set_row_scope(r) >= 0) {
        TRS_RAW m;
        set_raw_machine(r, &m);
        if (m.State == TRS_RAW_DWORD || m.State == TRS_RAW_OTHER) {
            editable = 0;
        }
    }
    v = trs_value(r);
    tr_printf(&t, "%s: %s.", r->Name, v != NULL ? v->Meaning : "");
    {
        INST_U32 cv[32];
        INST_U32 cm = 0;
        /* The choices offered now: mode 4's caution with "Show advanced
         * settings" alone (the owner). */
        int cn = trs_choices(r, &setEnv, set_adv_now(), cv, 32);
        while (cn > 0) {
            cn--;
            if (cv[cn] < 32UL) {
                cm |= 1UL << cv[cn];
            }
        }
        trs_caution_text(r, cm, caution, sizeof(caution));
    }
    if (caution[0] != '\0') {
        tr_printf(&t, " %s%s", caution[0] >= 'a' && caution[0] <= 'z'
                                   ? "Note: " : "", caution);
    }
    if (trs_state(r, &setEnv) == TRS_GREY) {
        tr_printf(&t, " (%s.)", trs_only(r, &setEnv) != NULL ? trs_only(r, &setEnv) : "");
    } else if (set_route_limit(r, set_scope_id(r, set_row_scope(r))) != NULL) {
        tr_printf(&t, " %s", set_route_limit(r, set_scope_id(r, set_row_scope(r))));
    } else if (!set_drvlike(r)) {
        tr_put(&t, " It is one value for the whole computer.");
        if (trs_apply(r, envNt) == TRS_AP_NOW) {
            tr_put(&t, " The monitor reads it when deleting a print job.");
        }
    } else if (!editable && setScope >= 0) {
        tr_put(&t, " It is set machine-wide, which every controller uses: to "
                   "give this controller its own value, delete the "
                   "machine-wide value first.");
    }
    {
        int sk = set_stg_find(r, set_row_scope(r));
        if (sk >= 0) {
            char cn[200];
            char cv[160];
            set_now(r, set_row_scope(r), cn, sizeof(cn));
            set_change_text(r, setStg[sk].Value, cv, sizeof(cv));
            tr_printf(&t, " Changed here, not applied yet: %s -> %s.", cn, cv);
        }
    }
    SetDlgItemTextA(dlg, IDC_S_NOTE, note);
    range = trs_is_range(r);
    k = set_stg_find(r, set_row_scope(r));
    if (range) {
        char rt[96];
        ShowWindow(cb, SW_HIDE);
        ShowWindow(num, SW_SHOW);
        ShowWindow(GetDlgItem(dlg, IDC_S_RANGE), SW_SHOW);
        {
            /* XhciCmTunnelBridge's text (task 49.38); digits otherwise. */
            LONG st = GetWindowLongA(num, GWL_STYLE);
            SetWindowLongA(num, GWL_STYLE, set_is_text(r)
                                               ? (st & ~(LONG)ES_NUMBER)
                                               : (st | (LONG)ES_NUMBER));
            SendMessageA(num, EM_LIMITTEXT, (WPARAM)(TRS_VAL_CHARS - 1), 0);
        }
        setNumRow = r;
        trs_range_text(r, &setEnv, rt, sizeof(rt));
        SetDlgItemTextA(dlg, IDC_S_RANGE, rt);
        if (k >= 0) {
            SetDlgItemTextA(dlg, IDC_S_NUM, setStg[k].Value);
        } else {
            TRS_RAW m;
            static TRS_RAW own[TR_MAX_CTRL];
            int cnt = set_drvlike(r)
                          ? set_read_driver(r, set_row_scope(r), &m, own,
                                            TR_MAX_CTRL, 1)
                          : 0;
            if (!set_drvlike(r)) {
                set_raw_row(set_fixed_key(r), r->Name, r, &m);
            }
            if (set_is_text(r)) {
                /* Task 49.38: the string in force, machine-wide first. */
                tr_copy(now, m.IsText ? m.Text
                             : cnt > 0 && own[0].IsText ? own[0].Text
                                                        : "auto",
                        sizeof(now));
            } else if (m.State == TRS_RAW_DWORD) {
                tr_sprintf(now, sizeof(now), "%lu", (unsigned long)m.Value);
            } else if (cnt > 0 && own[0].State == TRS_RAW_DWORD) {
                tr_sprintf(now, sizeof(now), "%lu", (unsigned long)own[0].Value);
            } else {
                tr_sprintf(now, sizeof(now), "%lu", (unsigned long)trs_absent_def(r));
            }
            SetDlgItemTextA(dlg, IDC_S_NUM, now);
        }
        EnableWindow(num, editable);
    } else {
        ShowWindow(num, SW_HIDE);
        ShowWindow(cb, SW_SHOW);
        SetDlgItemTextA(dlg, IDC_S_RANGE, "");
        /* The static lies over the list box's right end: hidden, it never
         * paints over the arrow. */
        ShowWindow(GetDlgItem(dlg, IDC_S_RANGE), SW_HIDE);
        n = trs_choices(r, &setEnv, set_adv_now(), vals, 32);
        for (k = 0; k < n; k++) {
            int idx;
            int isDef;
            trs_value_text(r, vals[k], text, sizeof(text));
            isDef = vals[k] == trs_install_def(r);
            if (isDef && strstr(text, "(default)") == NULL) {
                tr_copy(text + strlen(text), " (default)",
                        sizeof(text) - strlen(text));
            }
            idx = (int)SendMessageA(cb, CB_ADDSTRING, 0, (LPARAM)text);
            SendMessageA(cb, CB_SETITEMDATA, (WPARAM)idx, (LPARAM)vals[k]);
        }
        /* Preselected: the staged value, else the value now where it is
         * one of the choices. */
        {
            char want[TRS_VAL_CHARS];
            int st = set_stg_find(r, set_row_scope(r));
            want[0] = '\0';
            if (st >= 0) {
                tr_copy(want, setStg[st].Value, sizeof(want));
            } else {
                TRS_RAW m;
                static TRS_RAW own2[TR_MAX_CTRL];
                int cnt = 0;
                int same = 1;
                int q;
                if (set_drvlike(r)) {
                    /* An rdcuehci row preselects what the controller keys
                     * hold, never the machine-wide fallback (record 0255):
                     * where a key holds no number nothing is preselected,
                     * so choosing the fallback's value is a selection that
                     * stages a write to the keys. */
                    cnt = set_read_driver(r, set_row_scope(r), &m, own2,
                                          TR_MAX_CTRL,
                                          r->Tab != TRS_TAB_EHCI);
                } else {
                    set_raw_row(set_fixed_key(r), r->Name, r, &m);
                }
                if (m.State == TRS_RAW_DWORD) {
                    tr_sprintf(want, sizeof(want), "%lu", (unsigned long)m.Value);
                } else if (m.State != TRS_RAW_OTHER && cnt > 0) {
                    for (q = 1; q < cnt; q++) {
                        if (own2[q].State != own2[0].State ||
                            own2[q].Value != own2[0].Value) {
                            same = 0;
                        }
                    }
                    if (same && own2[0].State == TRS_RAW_DWORD) {
                        tr_sprintf(want, sizeof(want), "%lu",
                                   (unsigned long)own2[0].Value);
                    }
                }
            }
            for (k = 0; k < n && want[0] != '\0'; k++) {
                if ((INST_U32)strtoul(want, NULL, 10) == vals[k]) {
                    cur = k;
                }
            }
        }
        SendMessageA(cb, CB_SETCURSEL, (WPARAM)cur, 0);
        EnableWindow(cb, editable && n > 0);
    }
    EnableWindow(GetDlgItem(dlg, IDC_S_DEF), editable);
    setFilling = 0;
}

/* The choice made on the selected row, staged (or unstaged when it is the
 * value there now). */
static int set_stage(HWND dlg, const TRS_ROW *r, const char *value)
{
    char canon[TRS_VAL_CHARS];
    const char *why;
    int scope;
    int k;
    int same = 0;

    if (r == NULL) {
        return 1;
    }
    scope = set_row_scope(r);
    why = set_route_limit(r, set_scope_id(r, scope));
    if (why != NULL || !trs_parse(r, &setEnv, value, canon, sizeof(canon), &why)) {
        char msg[300];
        tr_sprintf(msg, sizeof(msg), "%s: %s.", r->Name, why);
        MessageBoxA(dlg, msg, "RDC USB Settings", MB_OK | MB_ICONWARNING);
        return 0;
    }
    {
        TRS_RAW m;
        static TRS_RAW own[TR_MAX_CTRL];
        int cnt = 0;
        if (set_drvlike(r)) {
            cnt = set_read_driver(r, scope, &m, own, TR_MAX_CTRL, 0);
        } else {
            set_raw_row(set_fixed_key(r), r->Name, r, &m);
        }
        if (m.State == TRS_RAW_DWORD || m.State == TRS_RAW_OTHER) {
            same = set_raw_is(r, &m, canon);
        } else if (cnt > 0) {
            same = 1;
            for (k = 0; k < cnt; k++) {
                if (!set_raw_is(r, &own[k], canon)) {
                    same = 0;
                }
            }
        }
    }
    k = set_stg_find(r, scope);
    if (trs_stage_same(r, same, canon)) {
        if (k >= 0) {
            setStg[k] = setStg[--setStgN];
        }
    } else if (k >= 0) {
        tr_copy(setStg[k].Value, canon, sizeof(setStg[k].Value));
    } else if (setStgN < TRS_MAX_CHANGES) {
        setStg[setStgN].R = r;
        tr_copy(setStg[setStgN].On, set_scope_id(r, scope),
                sizeof(setStg[setStgN].On));
        tr_copy(setStg[setStgN].Value, canon, sizeof(setStg[setStgN].Value));
        setStgN++;
    } else {
        MessageBoxA(dlg, "Too many changes at once: apply these first.",
                    "RDC USB Settings", MB_OK | MB_ICONWARNING);
        return 0;
    }
    set_fill_list(dlg);
    return 1;
}

/* The number box's value staged for its own row, only where the user
 * typed in it since it was filled; 0 when the value was refused. */
static int set_stage_num(HWND dlg)
{
    char val[TRS_VAL_CHARS];
    int k;

    if (setNumRow == NULL || !setNumDirty) {
        return 1;
    }
    setNumDirty = 0;
    val[0] = '\0';
    SendDlgItemMessageA(dlg, IDC_S_NUM, WM_GETTEXT, sizeof(val), (LPARAM)val);
    k = set_stg_find(setNumRow, set_row_scope(setNumRow));
    if (val[0] == '\0') {
        /* Emptied: whatever was staged for the row goes. */
        if (k >= 0) {
            setStg[k] = setStg[--setStgN];
            set_fill_list(dlg);
        }
        return 1;
    }
    if (k >= 0 && tr_eq(setStg[k].Value, val)) {
        return 1;
    }
    if (!set_stage(dlg, setNumRow, val)) {
        setNumDirty = 1;
        return 0;
    }
    return 1;
}

/* The USB 2.0 controllers the walk finds, for the port switch's question,
 * and whether one of them has no working driver. */
static void set_ehci_text(char *out, size_t cap, int *noDriver)
{
    TR_TEXT t;
    int i;
    int any = 0;

    *noDriver = 0;
    tr_text_init(&t, out, cap);
    for (i = 0; i < gw.Count; i++) {
        const DNODE *d = &gw.N[i];
        if (!set_ids_have(d->Compat, d->CompatBytes, "PCI\\CC_0C0320")) {
            continue;
        }
        tr_printf(&t, "%s%s%s", any ? "\n  " : "\n\nWindows' USB 2.0 "
                                               "controllers here:\n  ",
                  dn_name(d), (d->Problem != 0 || d->Service[0] == '\0')
                                  ? " (no working driver)" : "");
        if (d->Problem != 0 || d->Service[0] == '\0') {
            *noDriver = 1;
        }
        any = 1;
    }
}

/* 1 when the xhci98 controllers, the NHIs or the UAS drives (task 49.38:
 * a drive replugged since the window opened) a fresh walk finds are not
 * the ones the window's model holds (by instance id and driver key), or
 * it cannot tell. The model itself is left alone: the main window's tree
 * and the tray's lists hang off it. */
static int set_model_stale(int editNet)
{
    static WALK sw;
    static DNODE freshNet[TR_MAX_CTRL];
    static const char *ida[TR_MAX_CTRL];
    static const char *drva[TR_MAX_CTRL];
    static const char *idb[TR_MAX_CTRL];
    static const char *drvb[TR_MAX_CTRL];
    int d;
    int k;
    int m;
    int i;

    if (!walk(&sw) || sw.Bad != 0) {
        return 1;
    }
    for (d = 0; d <= SET_CLASS; d++) {
        if (d == SET_NET && legacy_nt() && !editNet) {
            continue;
        }
        for (k = 0; k < lvCount[d]; k++) {
            const DNODE *dn = set_device_at(d, k);

            ida[k] = dn->Id;
            drva[k] = dn->Driver;
        }
        if (d == SET_NET && legacy_nt()) {
            if (!set_legacy_net_collect(freshNet, &m)) {
                return 1;
            }
            for (k = 0; k < m; k++) {
                idb[k] = freshNet[k].Id;
                drvb[k] = freshNet[k].Driver;
            }
            if (!trs_same_devices(ida, drva, lvCount[d], idb, drvb, m)) {
                return 1;
            }
            continue;
        }
        m = 0;
        for (i = 0; i < sw.Count; i++) {
            int is = d == SET_UAS ? set_native_uas(&sw.N[i]) || set_hosted_uas(&sw.N[i])
                   : d == SET_CLASS ? set_class_device(&sw.N[i])
                   : d == SET_NET ? set_net_device(&sw.N[i])
                                  : lv_is_device(&sw.N[i], d);
            if (!is) {
                continue;
            }
            if (m >= TR_MAX_CTRL) {
                return 1;
            }
            idb[m] = sw.N[i].Id;
            drvb[m] = sw.N[i].Driver;
            m++;
        }
        if (!trs_same_devices(ida, drva, lvCount[d], idb, drvb, m)) {
            return 1;
        }
    }
    return 0;
}

/* Expand the resolved batch to the concrete destinations the elevated
 * process must revalidate. An unscoped fixed route stays unscoped. */
static int set_request_changes(const TRS_CHANGE *ch, int count, TRS_CHANGE *out,
                               TR_TEXT *error)
{
    static const TRS_ROW *rows[TRS_MAX_CHANGES];
    static char canon[TRS_MAX_CHANGES][TRS_VAL_CHARS];
    static int scopes[TRS_MAX_CHANGES];
    static const char *fixed[TRS_MAX_CHANGES];
    SET_PLAN *plan;
    int n = 0;
    int i, k;

    if (count <= 0 || count > TRS_MAX_CHANGES) {
        return 0;
    }
    plan = (SET_PLAN *)malloc(count * sizeof(*plan));
    if (plan == NULL) {
        tr_put(error, "There is not enough memory to check the settings destinations.");
        return -1;
    }
    if (set_resolve(ch, count, error, rows, canon, scopes, fixed, plan) != 0) {
        free(plan);
        return -1;
    }
    for (i = 0; i < count; i++) {
        for (k = 0; k < plan[i].Count; k++) {
            const SET_DEST *dest = &plan[i].Dest[k];
            TRS_CHANGE one = ch[i];
            int q;

            tr_copy(one.Dest, dest->Path, sizeof(one.Dest));
            if (dest->Device != NULL) {
                const DNODE *dn = dest->Device;
                if (dn->Id[0] == '\0' || dn->Driver[0] == '\0') {
                    tr_put(error, "A settings device could not be identified. "
                                  "Nothing was changed.");
                    free(plan);
                    return -1;
                }
                tr_copy(one.On, dn->Id, sizeof(one.On));
                tr_copy(one.Drv, dn->Driver, sizeof(one.Drv));
            }
            for (q = 0; q < n; q++) {
                if (tr_eq(out[q].Name, one.Name) && tr_eq(out[q].On, one.On)) {
                    break;
                }
            }
            if (q == n) {
                if (n == TRS_MAX_CHANGES) {
                    free(plan);
                    return 0;
                }
                out[n++] = one;
            }
        }
    }
    free(plan);
    return n;
}

/* Apply: the port switch's question, then the changes written directly or
 * by the elevated run, then the restart's question. */
static void set_apply_window(HWND dlg)
{
    static ELEVRUN r;
    static TRS_CHANGE ch[TRS_MAX_CHANGES];
    static TRS_CHANGE che[TRS_MAX_CHANGES];
    static char req[TRS_REQ_BYTES];
    static int okRow[TRS_MAX_CHANGES];
    char msg[TR_RES_BYTES + 512];
    char ask[TR_RES_BYTES + 1024];
    TRS_SUM sum;
    int i;
    int code;
    int confirmed = 1;
    int editNet = 0;

    if (setStgN == 0) {
        MessageBoxA(dlg, "Nothing to apply: choose a new value first.",
                    "RDC USB Settings", MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (ejElevBusy) {
        MessageBoxA(dlg, "Another change with administrator rights is "
                    "running; try again when it has finished.",
                    "RDC USB Settings", MB_OK | MB_ICONINFORMATION);
        return;
    }
    for (i = 0; i < setStgN; i++) {
        unsigned long types = set_ehci_types(setStg[i].On);
        if (trs_disable_hits(setStg[i].R, setStg[i].Value, types)) {
            /* design record 0255: the caution /set gives, asked first */
            char t[800];
            trs_disable_text(setStg[i].Value, types, t, sizeof(t));
            tr_copy(t + strlen(t), "\n\nApply this change?",
                    sizeof(t) - strlen(t));
            if (MessageBoxA(dlg, t, "RdcUsbDisableControllers",
                            MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) !=
                    IDYES) {
                setStg[i] = setStg[--setStgN];
                set_fill_list(dlg);
                set_fill_choice(dlg);
                return;
            }
        }
        if (trs_a5_confirm(setStg[i].R, &setEnv, setStg[i].Value)) {
            char t[800];
            trs_a5_text(t, sizeof(t));
            tr_copy(t + strlen(t), "\n\nApply this change?",
                    sizeof(t) - strlen(t));
            if (MessageBoxA(dlg, t, "RdcUsbIntelNoRouteIrq",
                            MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) !=
                    IDYES) {
                setStg[i] = setStg[--setStgN];
                set_fill_list(dlg);
                set_fill_choice(dlg);
                return;
            }
        }
        if (inst_eq(setStg[i].R->Name, "RdcUsbIntelPortSwitch")) {
            char t[1500];
            char eh[600];
            int noDriver = 0;
            int on = strtoul(setStg[i].Value, NULL, 10) != 0;
            set_ehci_text(eh, sizeof(eh), &noDriver);
            trs_psw_text(on, noDriver, t, sizeof(t));
            tr_copy(t + strlen(t), eh, sizeof(t) - strlen(t));
            tr_copy(t + strlen(t), "\n\nApply this change?",
                    sizeof(t) - strlen(t));
            if (MessageBoxA(dlg, t, "RdcUsbIntelPortSwitch",
                            MB_YESNO | MB_ICONQUESTION) != IDYES) {
                setStg[i] = setStg[--setStgN];
                set_fill_list(dlg);
                set_fill_choice(dlg);
                return;
            }
        }
    }
    memset(ch, 0, sizeof(ch));
    for (i = 0; i < setStgN; i++) {
        /* Design record 0255: the rdcuehci tab's row of a name the USB
         * tab has too goes by its "ehci:" name. */
        trs_row_key(setStg[i].R, ch[i].Name, sizeof(ch[i].Name));
        tr_copy(ch[i].Value, setStg[i].Value, sizeof(ch[i].Value));
        tr_copy(ch[i].On, setStg[i].On, sizeof(ch[i].On));
        if (set_driver_of(setStg[i].R) == SET_NET) {
            editNet = 1;
        }
    }
    /* The elevated run walks afresh: the window's list is held to it
     * first there too, so every drive or adapter means the devices shown. */
    if (lv_need_elev() && set_model_stale(editNet)) {
        MessageBoxA(dlg, "The settings devices have changed "
                    "since this window opened. Close it and open it "
                    "again; nothing was changed.", "RDC USB Settings",
                    MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (lv_need_elev()) {
        TR_TEXT error;
        int nche;

        tr_text_init(&error, msg, sizeof(msg));
        nche = set_request_changes(ch, setStgN, che, &error);
        if (nche < 0) {
            MessageBoxA(dlg, msg,
                        "RDC USB Settings", MB_OK | MB_ICONWARNING);
            return;
        }
        if (nche == 0 || !trs_req_make(che, nche, req, sizeof(req))) {
            MessageBoxA(dlg, "Too many changes at once: apply fewer.",
                        "RDC USB Settings", MB_OK | MB_ICONWARNING);
            return;
        }
        /* Nothing can be changed in the window while the run that writes
         * this request is waited for. */
        EnableWindow(dlg, FALSE);
        elev_launch_req(dlg, "/set /request", "", req, &r);
        EnableWindow(dlg, TRUE);
        SetForegroundWindow(dlg);
        if (ejElevQuit) {
            EndDialog(dlg, IDCANCEL);
            return;
        }
        code = tr_elev_result(r.Launched, r.Err, r.Finished, r.ExitCode,
                              r.HaveAnswer, r.AnswerCode, r.Msg, msg,
                              sizeof(msg));
        confirmed = r.Finished && r.HaveAnswer &&
                    (DWORD)r.AnswerCode == r.ExitCode;
        trs_sum_init(&sum);
        for (i = 0; i < setStgN; i++) {
            trs_sum_add(&sum, setStg[i].R, envNt);
        }
        for (i = 0; i < setStgN; i++) {
            okRow[i] = confirmed && code != INST_EXIT_REFUSED &&
                       code != INST_EXIT_FAILED;
        }
    } else {
        HCURSOR old = SetCursor(LoadCursor(NULL, IDC_WAIT));
        /* A controller plugged in or removed since the window opened
         * would be missed by "every controller": the devices are read
         * again apart from the window's model, and a change refuses. */
        if (set_model_stale(editNet)) {
            SetCursor(old);
            MessageBoxA(dlg, "The settings devices have changed "
                        "since this window opened. Close it and open it "
                        "again; nothing was changed.", "RDC USB Settings",
                        MB_OK | MB_ICONINFORMATION);
            return;
        }
        code = set_apply(ch, setStgN, msg, sizeof(msg), &sum, okRow);
        SetCursor(old);
    }
    /* What was applied leaves the staged list (waiting for a restart where
     * it needs one); what failed stays, to try again. An elevated run that
     * failed in part keeps every change staged, since it does not say
     * which. */
    if (confirmed && code != INST_EXIT_REFUSED) {
        int k = 0;
        for (i = 0; i < setStgN; i++) {
            if (okRow[i]) {
                if (code != INST_EXIT_DONE) {
                    set_pend_add(setStg[i].R);
                }
            } else {
                setStg[k++] = setStg[i];
            }
        }
        setStgN = k;
    }
    set_env(&setEnv);
    set_fill_list(dlg);
    set_fill_choice(dlg);
    set_head(dlg);
    if (confirmed && sum.Restart &&
        (code == INST_EXIT_RESTART || code == INST_EXIT_STEPS ||
         code == INST_EXIT_FAILED)) {
        tr_sprintf(ask, sizeof(ask), "%s\n\nSave your work first: every USB "
                   "device stops while Windows restarts. Restart Windows now?",
                   msg);
        if (MessageBoxA(dlg, ask, "RDC USB Settings",
                        MB_YESNO | (code == INST_EXIT_FAILED ? MB_ICONWARNING
                                                             : MB_ICONQUESTION)) ==
            IDYES) {
            DWORD err;
            if (!lv_restart(&err)) {
                tr_sprintf(msg, sizeof(msg), "Windows did not restart (error "
                           "%lu). Restart it from the Start menu.",
                           (unsigned long)err);
                MessageBoxA(dlg, msg, "RDC USB Settings", MB_OK | MB_ICONWARNING);
            }
        }
        return;
    }
    MessageBoxA(dlg, msg, "RDC USB Settings",
                MB_OK | (code == INST_EXIT_DONE || code == INST_EXIT_STEPS
                             ? MB_ICONINFORMATION : MB_ICONWARNING));
}

static void set_restart_now(HWND dlg)
{
    DWORD err;
    char msg[200];

    if (MessageBoxA(dlg, "Save your work first: every USB device stops while "
                    "Windows restarts. Restart Windows now?",
                    "RDC USB Settings", MB_YESNO | MB_ICONQUESTION) != IDYES) {
        return;
    }
    if (!lv_restart(&err)) {
        tr_sprintf(msg, sizeof(msg), "Windows did not restart (error %lu). "
                   "Restart it from the Start menu.", (unsigned long)err);
        MessageBoxA(dlg, msg, "RDC USB Settings", MB_OK | MB_ICONWARNING);
    }
}

static void set_add_tab(HWND tab, int index, int category, char *name)
{
#ifdef RDCU_TREE_EARLY
    int item = (int)SendMessageA(tab, CB_INSERTSTRING, index, (LPARAM)name);
    if (item >= 0) {
        SendMessageA(tab, CB_SETITEMDATA, item, category);
    }
#else
    TC_ITEMA it;
    memset(&it, 0, sizeof(it));
    it.mask = TCIF_TEXT | TCIF_PARAM;
    it.pszText = name;
    it.lParam = category;
    SendMessageA(tab, TCM_INSERTITEMA, index, (LPARAM)&it);
#endif
}

static void set_fill_tabs(HWND dlg)
{
    HWND tab = GetDlgItem(dlg, IDC_S_TAB);
    int t;
    int n = 0;

#ifdef RDCU_TREE_EARLY
    SendMessageA(tab, CB_RESETCONTENT, 0, 0);
#else
    SendMessageA(tab, TCM_DELETEALLITEMS, 0, 0);
#endif
    for (t = 0; t < TRS_TABS; t++) {
        if (set_tab_shown(t)) {
            set_add_tab(tab, n++, t,
                        t == TRS_TAB_USB ? "USB"
                        : t == TRS_TAB_EHCI ? "USB 2.0 and 1.1"
                        : t == TRS_TAB_CLASS ? "Class drivers"
                        : t == TRS_TAB_NET ? "Network adapters"
                                            : "Thunderbolt / USB4");
        }
    }
    /* The tool's own settings, for this user (owner). */
    set_add_tab(tab, n, TRS_TABS, "RDC USB Tree");
}

/* The category at the control's index. */
static int set_tab_at(HWND dlg, int idx)
{
#ifdef RDCU_TREE_EARLY
    int category = (int)SendDlgItemMessageA(dlg, IDC_S_TAB, CB_GETITEMDATA,
                                           idx, 0);
    return category >= 0 ? category : TRS_TAB_USB;
#else
    TC_ITEMA it;

    memset(&it, 0, sizeof(it));
    it.mask = TCIF_PARAM;
    if (!SendMessageA(GetDlgItem(dlg, IDC_S_TAB), TCM_GETITEMA, (WPARAM)idx,
                      (LPARAM)&it)) {
        return TRS_TAB_USB;
    }
    return (int)it.lParam;
#endif
}

static void set_show_tab(HWND dlg)
{
    static const int drv[] = { IDC_S_SCOPE_L, IDC_S_SCOPE, IDC_S_LIST,
                               IDC_S_ADV, IDC_S_LEVEL, IDC_S_NOTE, IDC_S_DEF,
                               IDC_S_FIND_L, IDC_S_FIND };
    static const int tool[] = { IDC_S_LOGIN, IDC_S_WARN, IDC_S_FAST,
                                IDC_S_FASTWIN, IDC_S_STOR, IDC_S_HOLD,
                                IDC_S_HK, IDC_S_HKKEY, IDC_S_HKNOTE,
                                IDC_S_SND };
    int own = setTab == TRS_TABS;
    int i;

    for (i = 0; i < (int)(sizeof(drv) / sizeof(drv[0])); i++) {
        ShowWindow(GetDlgItem(dlg, drv[i]), own ? SW_HIDE : SW_SHOW);
    }
    for (i = 0; i < (int)(sizeof(tool) / sizeof(tool[0])); i++) {
        ShowWindow(GetDlgItem(dlg, tool[i]), own ? SW_SHOW : SW_HIDE);
    }
    /* The tool's own settings take effect at the click: nothing to apply. */
    EnableWindow(GetDlgItem(dlg, IDOK), !own);
    if (own) {
        ShowWindow(GetDlgItem(dlg, IDC_S_CHOICE), SW_HIDE);
        ShowWindow(GetDlgItem(dlg, IDC_S_NUM), SW_HIDE);
        ShowWindow(GetDlgItem(dlg, IDC_S_RANGE), SW_HIDE);
        set_tool_fill(dlg);
        set_head_text(dlg, "The RDC USB Tree's own settings, "
                      "for you alone. Each takes effect at once.");
        ShowWindow(GetDlgItem(dlg, IDC_S_RESTART),
                   setPendN > 0 ? SW_SHOW : SW_HIDE);
        return;
    }
    set_fill_scope(dlg);
    set_fill_list(dlg);
    set_fill_choice(dlg);
    set_head(dlg);
}

static void set_change_tab(HWND dlg, int idx)
{
    setTab = set_tab_at(dlg, idx);
    setScope = -1;
    setScopeUas = -1;
    setComboUas = 0;
    setScopeId[0] = '\0';
    set_show_tab(dlg);
}

static BOOL CALLBACK settings_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG: {
        HWND lv = GetDlgItem(dlg, IDC_S_LIST);
#ifndef RDCU_TREE_EARLY
        LVCOLUMNA col;
        RECT rc;
        int w;
#endif
        int i;
        int n;
        (void)lp;
        /* The heading's words start where the label's did (record 25
         * section 28 item 4). */
        SendDlgItemMessageA(dlg, IDC_S_HEAD, EM_SETMARGINS,
                            EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
#ifndef RDCU_TREE_EARLY
        SendMessageA(lv, LVM_SETEXTENDEDLISTVIEWSTYLE, LVS_EX_FULLROWSELECT,
                     LVS_EX_FULLROWSELECT);
        GetClientRect(lv, &rc);
        w = rc.right - rc.left - GetSystemMetrics(SM_CXVSCROLL);
        memset(&col, 0, sizeof(col));
        col.mask = LVCF_TEXT | LVCF_WIDTH;
        col.pszText = "Setting";
        col.cx = w * 36 / 100;
        SendMessageA(lv, LVM_INSERTCOLUMNA, 0, (LPARAM)&col);
        col.pszText = "Now";
        col.cx = w * 50 / 100;
        SendMessageA(lv, LVM_INSERTCOLUMNA, 1, (LPARAM)&col);
        col.pszText = "Default";
        col.cx = w - w * 36 / 100 - w * 50 / 100;
        SendMessageA(lv, LVM_INSERTCOLUMNA, 2, (LPARAM)&col);
#endif
        setStgN = 0;
        setFind[0] = '\0';
        SendDlgItemMessageA(dlg, IDC_S_FIND, EM_LIMITTEXT,
                            (WPARAM)(sizeof(setFind) - 1), 0);
        setAdv = setFocusUas >= 0;
        setScopeUas = setFocusUas;
        setComboUas = 0;
        CheckDlgButton(dlg, IDC_S_ADV, setAdv ? BST_CHECKED : BST_UNCHECKED);
        set_env(&setEnv);
        if (setFocusTab >= 0 && set_tab_shown(setFocusTab)) {
            setTab = setFocusTab;
        } else {
            for (setTab = 0; setTab < TRS_TABS && !set_tab_shown(setTab);
                 setTab++) {
            }
        }
        setScope = setFocusScope;
        tr_copy(setScopeId,
                setScope >= 0
                    ? set_device_at(set_tab_driver(setTab), setScope)->Id
                    : "",
                sizeof(setScopeId));
        set_fill_tabs(dlg);
#ifdef RDCU_TREE_EARLY
        n = (int)SendDlgItemMessageA(dlg, IDC_S_TAB, CB_GETCOUNT, 0, 0);
#else
        n = (int)SendDlgItemMessageA(dlg, IDC_S_TAB, TCM_GETITEMCOUNT, 0, 0);
#endif
        for (i = 0; i < n; i++) {
            if (set_tab_at(dlg, i) == setTab) {
#ifdef RDCU_TREE_EARLY
                SendDlgItemMessageA(dlg, IDC_S_TAB, CB_SETCURSEL, i, 0);
#else
                SendDlgItemMessageA(dlg, IDC_S_TAB, TCM_SETCURSEL, i, 0);
#endif
            }
        }
        if (lv_need_elev()) {
            SetDlgItemTextA(dlg, IDOK, "Apply as administrator...");
            if (envMajor >= 6) {
                /* BCM_SETSHIELD: the button starts an elevation. */
                SendDlgItemMessageA(dlg, IDOK, 0x160C, 0, 1);
            }
        }
        set_show_tab(dlg);
        if (setFocusUas >= 0) {
            /* The first drive row selected, the drive its scope. */
            for (i = 0; i < setRowN; i++) {
                if (trs_drive_row(setRows[i])) {
                    int item;
#ifdef RDCU_TREE_EARLY
                    int count = (int)SendMessageA(lv, LB_GETCOUNT, 0, 0);
                    for (item = 0; item < count; item++) {
                        if (set_item_index(lv, item) == i) {
                            break;
                        }
                    }
                    if (item >= count) {
                        item = -1;
                    }
#else
                    LVFINDINFOA fi;
                    memset(&fi, 0, sizeof(fi));
                    fi.flags = LVFI_PARAM;
                    fi.lParam = i;
                    item = (int)SendMessageA(lv, LVM_FINDITEMA, (WPARAM)-1,
                                             (LPARAM)&fi);
#endif
                    if (item >= 0) {
                        set_select_item(lv, item);
                    }
                    break;
                }
            }
            set_fill_choice(dlg);
        }
        hk_fill(dlg, hkKey == 0 ? -1 : hkRegistered);
        SetFocus(lv);
        return FALSE;
    }
#ifndef RDCU_TREE_EARLY
    case WM_NOTIFY: {
        NMHDR *nh = (NMHDR *)lp;
        if (nh->idFrom == IDC_S_TAB && nh->code == TCN_SELCHANGE) {
            int idx = (int)SendMessageA(nh->hwndFrom, TCM_GETCURSEL, 0, 0);
            set_change_tab(dlg, idx);
            return TRUE;
        }
        if (nh->idFrom == IDC_S_LIST && nh->code == LVN_ITEMCHANGED &&
            !setFilling) {
            set_fill_choice(dlg);
            return TRUE;
        }
        break;
    }
#endif
    case WM_COMMAND:
        switch (LOWORD(wp)) {
#ifdef RDCU_TREE_EARLY
        case IDC_S_TAB:
            if (HIWORD(wp) == CBN_SELCHANGE) {
                set_change_tab(dlg, (int)SendDlgItemMessageA(
                    dlg, IDC_S_TAB, CB_GETCURSEL, 0, 0));
                return TRUE;
            }
            break;
        case IDC_S_LIST:
            if (HIWORD(wp) == LBN_SELCHANGE && !setFilling) {
                set_fill_choice(dlg);
                return TRUE;
            }
            break;
#endif
        case IDC_S_SCOPE:
            if (HIWORD(wp) == CBN_SELCHANGE && setComboUas) {
                setScopeUas = (int)SendDlgItemMessageA(dlg, IDC_S_SCOPE,
                                                       CB_GETCURSEL, 0, 0) - 1;
                set_fill_list(dlg);
                set_fill_choice(dlg);
                return TRUE;
            }
            if (HIWORD(wp) == CBN_SELCHANGE) {
                setScope = (int)SendDlgItemMessageA(dlg, IDC_S_SCOPE,
                                                    CB_GETCURSEL, 0, 0) - 1;
                tr_copy(setScopeId, setScope >= 0
                                        ? set_device_at(set_tab_driver(setTab), setScope)->Id
                                        : "",
                        sizeof(setScopeId));
                set_fill_list(dlg);
                set_fill_choice(dlg);
            }
            return TRUE;
        case IDC_S_ADV:
            setAdv = IsDlgButtonChecked(dlg, IDC_S_ADV) == BST_CHECKED;
            set_fill_list(dlg);
            set_fill_choice(dlg);
            set_head(dlg);
            return TRUE;
        case IDC_S_FIND:
            if (HIWORD(wp) == EN_CHANGE) {
                /* Task 49.38: the list narrowed as the text is typed. */
                setFind[0] = '\0';
                SendDlgItemMessageA(dlg, IDC_S_FIND, WM_GETTEXT,
                                    sizeof(setFind), (LPARAM)setFind);
                set_fill_list(dlg);
                set_fill_choice(dlg);
                set_head(dlg);
            }
            return TRUE;
        case IDC_S_CHOICE:
            if (HIWORD(wp) == CBN_SELCHANGE && !setFilling) {
                const TRS_ROW *r = set_selected(dlg);
                int idx = (int)SendDlgItemMessageA(dlg, IDC_S_CHOICE,
                                                   CB_GETCURSEL, 0, 0);
                if (r != NULL && idx >= 0) {
                    INST_U32 v = (INST_U32)SendDlgItemMessageA(
                        dlg, IDC_S_CHOICE, CB_GETITEMDATA, (WPARAM)idx, 0);
                    char val[TRS_VAL_CHARS];
                    tr_sprintf(val, sizeof(val), "%lu", (unsigned long)v);
                    set_stage(dlg, r, val);
                }
            }
            return TRUE;
        case IDC_S_NUM:
            if (HIWORD(wp) == EN_CHANGE && !setFilling) {
                setNumDirty = 1;
            } else if (HIWORD(wp) == EN_KILLFOCUS && !setFilling) {
                set_stage_num(dlg);
            }
            return TRUE;
        case IDC_S_DEF:
            set_stage(dlg, set_selected(dlg), "default");
            set_fill_choice(dlg);
            return TRUE;
        case IDC_S_LEVEL:
            level_dialog(dlg, set_tab_driver(setTab));
            set_env(&setEnv);
            set_show_tab(dlg);
            return TRUE;
        case IDC_S_RESTART:
            set_restart_now(dlg);
            return TRUE;
        case IDC_S_HK:
            hk_changed(dlg);
            return TRUE;
        case IDC_S_SND:
            snd_save(IsDlgButtonChecked(dlg, IDC_S_SND) == BST_CHECKED);
            return TRUE;
        case IDC_S_LOGIN:
        case IDC_S_WARN:
        case IDC_S_FAST:
        case IDC_S_FASTWIN:
        case IDC_S_STOR:
        case IDC_S_HOLD:
            set_tool_option(dlg, LOWORD(wp));
            return TRUE;
        case IDC_S_HKKEY:
            if (HIWORD(wp) == CBN_SELCHANGE) {
                hk_changed(dlg);
            }
            return TRUE;
        case IDOK:
            if (set_stage_num(dlg)) {
                set_apply_window(dlg);
            }
            return TRUE;
        case IDCANCEL:
            if (setStgN > 0 &&
                MessageBoxA(dlg, "Discard the changes not applied?",
                            "RDC USB Settings", MB_YESNO | MB_ICONQUESTION) !=
                    IDYES) {
                return TRUE;
            }
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

/* The Settings window, opened on a tab and a controller (the right-click
 * of a controller or an NHI), or on the first tab. */
static void settings_dialog(HWND owner, int tab, int dn)
{
    int d;
    int k;

    if (setOpen) {
        return;     /* one Settings window at a time */
    }
    lv_collect();
    setFocusTab = tab;
    setFocusScope = -1;
    setFocusUas = -1;
    set_env(&setEnv);
    if (dn >= 0 && tr_eq(gw.N[dn].Service, "rdcuas")) {
        setFocusTab = TRS_TAB_USB;
        for (k = 0; k < lvCount[SET_UAS]; k++) {
            if (lvDev[SET_UAS][k].Dn == dn) {
                setFocusUas = k;
            }
        }
    } else if (tab >= 0 && dn >= 0) {
        d = set_tab_driver(tab);
        for (k = 0; k < lvCount[d]; k++) {
            if (!(d == SET_NET && legacy_nt()) &&
                lvDev[d][k].Dn == dn && lvCount[d] > 1) {
                setFocusScope = k;
            }
        }
    }
    set_env(&setEnv);
    setOpen = 1;
    setToolRefresh = 0;
    setMissed = 0;
    DialogBoxA(hInst, MAKEINTRESOURCEA(IDD_SETTINGS), owner,
               (DLGPROC)settings_proc);
    setOpen = 0;
    /* A notice option changed on the tool's tab: its scan, with no balloon
     * (as the menu's item gives none), now that the window's model is free. */
    fastQuiet = setToolRefresh;
    if (hMain != NULL) {
        refresh_window();
        if (hTree != NULL) {
            SetFocus(hTree);
        }
    } else if (setToolRefresh || setMissed || stor_setting()) {
        /* or a devnode change came while it was open, or, with the drive
         * notice on, a drive with no driver may have come or gone unseen
         * (record 25 section 7.8 item 3) */
        refresh_model(0);
    }
    setMissed = 0;
    fastQuiet = 0;
    if (setToolRefresh) {
        tray_update();
    }
}

/* ---- /set ------------------------------------------------------------------ */

/* XHCITR /set Name=Value ... [/on <id>], /set /show, and the window's
 * elevated /set /request /result <section>. */
static int run_set(void)
{
    static char msg[TR_RES_BYTES];
    static char text[32768];
    static TRS_CHANGE ch[TRS_MAX_CHANGES];
    static char req[TRS_REQ_BYTES];
    static const TRS_ROW *rows[TRS_MAX_CHANGES];
    static char canon[TRS_MAX_CHANGES][TRS_VAL_CHARS];
    static int scopes[TRS_MAX_CHANGES];
    static const char *fixed[TRS_MAX_CHANGES];
    TRS_SUM sum;
    TR_TEXT t;
    int n = 0;
    int i;
    int code;
    const char *why;

    if (!walk(&gw)) {
        gw.Count = 0;
    }
    if (opts.SetShow) {
        tr_text_init(&t, text, sizeof(text));
        tr_put(&t, "Settings\n");
        setBlockFind = opts.SetFind;    /* /set /show <text> (49.38) */
        set_block(&t);
        setBlockFind = NULL;
        say(text, 0);
        return INST_EXIT_DONE;
    }
    if (opts.SetRequest) {
        HANDLE sec = OpenFileMappingA(FILE_MAP_READ | FILE_MAP_WRITE, FALSE,
                                      opts.ResultName);
        void *view = sec != NULL ? MapViewOfFile(sec, FILE_MAP_READ, 0, 0,
                                                 sizeof(req))
                                 : NULL;
        if (view == NULL) {
            if (sec != NULL) {
                CloseHandle(sec);
            }
            return INST_EXIT_REFUSED;
        }
        memcpy(req, view, sizeof(req));
        UnmapViewOfFile(view);
        CloseHandle(sec);
        if (!trs_req_parse(req, sizeof(req), ch, TRS_MAX_CHANGES, &n)) {
            elev_child_answer(INST_EXIT_REFUSED, "The request could not be "
                              "read; nothing was changed.");
            return INST_EXIT_REFUSED;
        }
        for (i = 0; i < n; i++) {
            if (ch[i].Dest[0] == '\0' ||
                (ch[i].On[0] != '\0' && ch[i].Drv[0] == '\0')) {
                elev_child_answer(INST_EXIT_REFUSED, "The request could not be "
                                  "read; nothing was changed.");
                return INST_EXIT_REFUSED;
            }
        }
    } else {
        SET_PLAN *plan;
        for (i = 0; i < opts.SetCount; i++) {
            if (!trs_arg(opts.SetArg[i], &ch[n], &why)) {
                tr_sprintf(msg, sizeof(msg), "%s %s. Nothing was changed.",
                           opts.SetArg[i], why);
                say(msg, 1);
                return INST_EXIT_REFUSED;
            }
            if (opts.SetOn) {
                tr_copy(ch[n].On, opts.SetOnId, sizeof(ch[n].On));
            }
            n++;
        }
        if (lv_need_elev()) {
            say("Changing these settings needs administrator rights: run it "
                "as an administrator. Nothing was changed.", 1);
            return INST_EXIT_REFUSED;
        }
        /* The changes checked before any value's note, so that a refused
         * one prints its refusal alone (TRSETWARN.1); set_apply checks
         * again as it writes. */
        tr_text_init(&t, msg, opts.Result ? TR_RES_BYTES - 256 : sizeof(msg));
        setRouteNames = 1;
        plan = (SET_PLAN *)malloc(n * sizeof(*plan));
        if (plan != NULL) {
            code = set_resolve(ch, n, &t, rows, canon, scopes, fixed, plan);
            free(plan);
        } else {
            tr_put(&t, "There is not enough memory to check the settings destinations.");
            code = INST_EXIT_REFUSED;
        }
        setRouteNames = 0;
        if (code != 0) {
            if (opts.Result && elev_child_answer(INST_EXIT_REFUSED, msg)) {
                return INST_EXIT_REFUSED;
            }
            say(msg, 1);
            return INST_EXIT_REFUSED;
        }
        /* Each change by its row's key from here on (design record 0255):
         * set_apply checks again without routing. */
        for (i = 0; i < n; i++) {
            trs_row_key(rows[i], ch[i].Name, sizeof(ch[i].Name));
        }
        for (i = 0; i < n; i++) {
            int note;
            /* the types of the controllers this change is for: /on's one,
             * or every rdcuehci controller (design record 0255) */
            setEnv.EhciTypes = set_ehci_types(ch[i].On);
            note = trs_set_note(rows[i], &setEnv, ch[i].Value);
            setEnv.EhciTypes = set_ehci_types(NULL);
            if (note == TRS_NOTE_DISABLE) {
                char dt[600];
                trs_disable_text(canon[i], set_ehci_types(ch[i].On), dt,
                                 sizeof(dt));
                say(dt, 1);
                if (!opts.SetYes) {
                    say("To set it anyway, add /yes. Nothing was changed.", 1);
                    return INST_EXIT_REFUSED;
                }
            }
            if (note == TRS_NOTE_A5) {
                char at[800];
                trs_a5_text(at, sizeof(at));
                say(at, 1);
                if (!opts.SetYes) {
                    say("To set it anyway, add /yes. Nothing was changed.", 1);
                    return INST_EXIT_REFUSED;
                }
            }
            if (note == TRS_NOTE_PSW) {
                char pt[800];
                char eh[600];
                int noDriver = 0;
                set_ehci_text(eh, sizeof(eh), &noDriver);
                trs_psw_text(strtoul(ch[i].Value, NULL, 10) != 0, noDriver,
                             pt, sizeof(pt));
                tr_copy(pt + strlen(pt), eh, sizeof(pt) - strlen(pt));
                say(pt, 0);
            }
        }
    }
    /* The elevated run answers in TR_RES_BYTES with its header: the text
     * keeps room for it, cut with a line that says so. */
    code = set_apply(ch, n, msg, opts.Result ? TR_RES_BYTES - 256 : sizeof(msg),
                     &sum, NULL);
    if (opts.Result && strlen(msg) >= TR_RES_BYTES - 260) {
        tr_copy(msg + TR_RES_BYTES - 330, "\n... (cut: RDCUTR32 /set /show lists "
                "every value now)", 70);
    }
    if (opts.Result && elev_child_answer(code, msg)) {
        return code;
    }
    say(msg, code != INST_EXIT_DONE && code != INST_EXIT_RESTART &&
                 code != INST_EXIT_STEPS);
    return code;
}

/* File > Save Snapshot: the Settings block beside the snapshot, as
 * XHCISET.TXT (an 8.3 name for 98 SE and ME), and a line for the box. */
static void set_snapshot_file(const char *dir, char *box, size_t cap)
{
    static char text[TR_DETAIL_BYTES];
    char path[MAX_PATH + 16];
    TR_TEXT t;
    HANDLE f;
    DWORD w;
    int ok;

    tr_text_init(&t, text, sizeof(text));
    tr_printf(&t, "RDC USB Tree %s - settings\n\n", XHCITR_VERSION);
    tr_put(&t, "Logging levels\n");
    lv_block(&t);
    tr_put(&t, "\nSettings\n");
    tr_sprintf(path, sizeof(path), "%s%sRDCUSET.TXT", dir,
               dir[0] != '\0' && dir[strlen(dir) - 1] == '\\' ? "" : "\\");
    f = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) {
        return;
    }
    ok = WriteFile(f, text, (DWORD)t.Len, &w, NULL) && w == t.Len;
    ok = ok && set_report_block(f) && set_report_inputs(f);
    ok = CloseHandle(f) && ok;
    if (ok && strlen(box) + 64 < cap) {
        tr_copy(box + strlen(box), "\n\nThe settings: RDCUSET.TXT.",
                cap - strlen(box));
    }
}

/*
 * 98 SE and ME: a unit's eject asked of xhcicm.sys (record 21 section 7.2
 * part 1; record 24 section 7.1, revision 6; task 43.18), under the mutex
 * ej_run holds: XhciCmEjectAsk written to the NHI's driver key, the reply
 * and the result read from its hardware key every CM_EJ_POLL_MS. Returns
 * the outcome (INST_EJ_*) with its text, -1 for the uncertain end;
 * *notClean as inst_ej_outcome's.
 */
static int ej_ask9x(const EJREQ *q, const WALK *w, const TR_QUERY *tok,
                    TR_U32 unit, const char **text, int *notClean)
{
    char drv[520];
    char hw[520];
    unsigned char ask[CM_EJ_ASK_BYTES];
    unsigned char res[CM_EJ_RESULT_BYTES];
    unsigned char rep[CM_EJ_REPLY_BYTES];
    INST_EJ_TOKEN tk;
    INST_EJ_RESULT r;
    INST_EJ_WAIT wt;
    INST_U32 nonce;
    INST_U32 reason;
    HKEY key;
    DWORD type;
    DWORD n;
    int i;
    int got;
    int end;
    int written;
    static INST_U32 lastNonce;

    *notClean = 0;
    *text = "";
    drv[0] = '\0';
    for (i = 0; i < w->Count; i++) {
        if (tr_eq(w->N[i].Id, q->NhiId) && w->N[i].Driver[0] != '\0') {
            driver_key_path(&w->N[i], drv, sizeof(drv));
        }
    }
    if (drv[0] == '\0') {
        *text = "The Thunderbolt controller's registry key was not found; "
                "nothing was stopped.";
        return INST_EJ_CHANGED;
    }
    nhi_hw_key(q->NhiId, hw, sizeof(hw));
    tk.EpochLo = tok->EpochLo;
    tk.EpochHi = tok->EpochHi;
    tk.ContentGen = tok->ContentGen;
    tk.Eligible = 1;
    nonce = inst_ej_nonce(GetTickCount() ^ (GetCurrentProcessId() << 8),
                          lastNonce);
    lastNonce = nonce;
    inst_ej_ask(ask, nonce, q->PortBdf, unit, &tk);
    written = 0;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, drv, 0, KEY_SET_VALUE, &key) ==
        ERROR_SUCCESS) {
        written = RegSetValueExA(key, CM_EJ_ASK_VALUE, 0, REG_BINARY, ask,
                                 sizeof(ask)) == ERROR_SUCCESS;
        RegCloseKey(key);
    }
    if (!written) {
        *text = "The Thunderbolt driver could not be asked (its registry key "
                "is not writable); nothing was stopped.";
        return INST_EJ_UNSUPPORTED;
    }
    inst_ej_wait_init(&wt, GetTickCount());
    end = INST_EJ_W_WAIT;
    while (end == INST_EJ_W_WAIT || end == INST_EJ_W_DELETE) {
        Sleep(CM_EJ_POLL_MS);
        reason = 0;
        got = 0;
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, hw, 0, KEY_READ, &key) ==
            ERROR_SUCCESS) {
            n = sizeof(rep);
            if (RegQueryValueExA(key, CM_EJ_REPLY_VALUE, NULL, &type, rep,
                                 &n) == ERROR_SUCCESS &&
                type == REG_BINARY) {
                reason = inst_ej_reply(rep, n, nonce);
            }
            n = sizeof(res);
            got = RegQueryValueExA(key, CM_EJ_RESULT_VALUE, NULL, &type, res,
                                   &n) == ERROR_SUCCESS &&
                  type == REG_BINARY && inst_ej_result(res, n, nonce, &r);
            RegCloseKey(key);
        }
        end = inst_ej_wait_step(&wt, GetTickCount(), reason,
                                got ? &r : NULL);
        if (end == INST_EJ_W_DELETE &&
            RegOpenKeyExA(HKEY_LOCAL_MACHINE, drv, 0, KEY_SET_VALUE, &key) ==
                ERROR_SUCCESS) {
            RegDeleteValueA(key, CM_EJ_ASK_VALUE);
            RegCloseKey(key);
        }
    }
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, drv, 0, KEY_SET_VALUE, &key) ==
        ERROR_SUCCESS) {
        RegDeleteValueA(key, CM_EJ_ASK_VALUE);
        RegCloseKey(key);
    }
    if (end == INST_EJ_W_REJECTED) {
        return inst_ej_rejected(reason, text);
    }
    if (end == INST_EJ_W_UNCERTAIN) {
        *text = inst_ej_uncertain_text();
        return -1;
    }
    return inst_ej_outcome(&r, text, notClean);
}

/* The transaction (record 25 section 6.2 steps 2 to 8). Returns
 * XHCIINST's exit code; msg the answer; *rights set for a rights failure
 * Windows answered (the elevated retry is the caller's, after this has
 * released the mutex). */
static int ej_run(const EJREQ *q, char *msg, size_t cap, int *rights)
{
    HANDLE m;
    unsigned char *b1 = NULL;
    unsigned char *b2 = NULL;
    unsigned char *b3 = NULL;
    TR_QUERY q1;
    TR_QUERY q2;
    TR_QUERY q3;
    WALK w;
    NHI *one = NULL;
    const char *why;
    const char *text;
    const char *tunnelNote = NULL;
    int pciePre = INST_PCIE_UNNAMED;
    TR_QUERY qPre;
    DWORD start;
    DWORD cr;
    int u;
    int tries;
    int got;
    int single;
    int outcome;
    int quit = 0;
    int code = INST_EXIT_REFUSED;
    TR_TEXT t;

    *rights = 0;
    tr_text_init(&t, msg, cap);
    memset(&w, 0, sizeof(w));
    memset(&qPre, 0, sizeof(qPre));
    if (envNt && api.Eject == NULL) {
        tr_put(&t, "This Windows does not offer the call that stops a device.");
        return INST_EXIT_REFUSED;
    }
    m = ej_lock();
    if (m == NULL) {
        tr_put(&t, "Another program is removing a device; try again when it has "
                   "finished.");
        return INST_EXIT_REFUSED;
    }
    if (!ej_query(q, &b1, &q1)) {
        tr_put(&t, "The Thunderbolt driver's device list cannot be read now; "
                   "nothing was stopped.");
        goto out;
    }
    if (q1.EpochLo != q->EpochLo || q1.EpochHi != q->EpochHi) {
        tr_put(&t, "The Thunderbolt controller restarted; the device list "
                   "changed. Nothing was stopped.");
        goto out;
    }
    if (!tr_query_eject_ready(&q1, &why)) {
        tr_printf(&t, "%s Nothing was stopped.", why);
        goto out;
    }
    start = GetTickCount();
    got = 0;
    while (GetTickCount() - start < CM_Q_NEW_PASS_WAIT_MS) {
        Sleep(100);
        free(b2);
        b2 = NULL;
        if (ej_query(q, &b2, &q2) &&
            (q2.EpochLo != q1.EpochLo || q2.EpochHi != q1.EpochHi)) {
            tr_put(&t, "The Thunderbolt controller restarted; the device list "
                       "changed. Nothing was stopped.");
            goto out;
        }
        if (b2 != NULL && tr_query_new_pass(&q1, &q2)) {
            if (!tr_query_eject_ready(&q2, &why)) {
                tr_printf(&t, "%s Nothing was stopped.", why);
                goto out;
            }
            got = 1;
            break;
        }
    }
    if (!got) {
        tr_put(&t, "The Thunderbolt/USB4 controller is not answering; nothing "
                   "was stopped.");
        goto out;
    }
    one = (NHI *)calloc(1, sizeof(NHI));
    if (one == NULL) {
        tr_put(&t, "Out of memory; nothing was stopped.");
        goto out;
    }
    tr_copy(one->Id, q->NhiId, sizeof(one->Id));
    one->HaveQ = 1;
    got = 0;
    for (tries = 0; tries < 2 && !got; tries++) {
        if (!walk(&w)) {
            break;
        }
        if (w.Bad != 0) {
            continue;
        }
        free(b3);
        b3 = NULL;
        if (!ej_query(q, &b3, &q3)) {
            break;
        }
        if (q3.EpochLo != q->EpochLo || q3.EpochHi != q->EpochHi) {
            tr_put(&t, "The Thunderbolt controller restarted; the device list "
                       "changed. Nothing was stopped.");
            goto out;
        }
        if (!tr_query_eject_ready(&q3, &why)) {
            tr_printf(&t, "%s Nothing was stopped.", why);
            goto out;
        }
        if (q->ByName && !name_unique(&w, q->NhiId, q->QName)) {
            tr_put(&t, "Another Thunderbolt controller now has the same query "
                       "device name; nothing was stopped.");
            goto out;
        }
        if (tr_query_same_content(&q2, &q3)) {
            got = 1;
        } else {
            free(b2);
            b2 = b3;
            q2 = q3;
            b3 = NULL;
        }
    }
    if (!got) {
        tr_put(&t, "The device list could not be read whole and steady; nothing "
                   "was stopped.");
        goto out;
    }
    one->Q = q3;
    one->R = q3.Rec;
    u = ej_find(&w, one, q);
    if (u < 0) {
        tr_put(&t, "The device list changed since it was shown; nothing was "
                   "stopped. Look at the tree again.");
        goto out;
    }
    if (!dn_started(&w.N[u])) {
        char tag[64];
        char sen[96];
        if (tr_stopped_text(w.N[u].Problem, w2k_code24(&w.N[u]), tag,
                            sizeof(tag), sen, sizeof(sen))) {
            tr_printf(&t, "%s is stopped already: you can unplug it.", q->Desc);
        } else {
            tr_printf(&t, "%s is not running. %s Nothing was stopped.", q->Desc, sen);
        }
        goto out;
    }
    single = ej_single(&w, u);
    /* Immediately before the call: still eligible, nothing changed. */
    {
        unsigned char *b4 = NULL;
        TR_QUERY q4;
        int same = ej_query(q, &b4, &q4) && tr_query_eject_ready(&q4, &why) &&
                   tr_query_same_content(&q3, &q4);
        if (same) {
            /* The port as the record shows it with the unit present, for
             * the watch's last line (inst_pcie_unbound). */
            pciePre = inst_port_pcie(q4.Rec, q->PortBdf);
            qPre = q4;
            qPre.Base = NULL;
            qPre.Rec = NULL;
        }
        free(b4);
        if (!same) {
            tr_put(&t, "The Thunderbolt device list changed just now; nothing "
                       "was stopped. Look at the tree again.");
            goto out;
        }
    }
    if (envNt) {
        ULONG veto = 0;
        char vetoName[MAX_PATH];
        int withName;
        int notRemovable = 0;
        EJMARK pre;
        int admin = ej_is_admin();
        pre.Have = 0;
        if (admin) {
            /* The incarnation about to stop, for the confirmation. */
            ej_mark_pre(q, &w, u, &pre);
        }
        /* Zeroed whole, so a name the ANSI call leaves unterminated ends
         * at the zeros (a veto name printed with stale bytes
         * after it). */
        memset(vetoName, 0, sizeof(vetoName));
        cr = api.Eject(w.N[u].Dn, &veto, vetoName, MAX_PATH, 0);
        vetoName[MAX_PATH - 1] = '\0';
        cr = tr_eject_cr(cr, veto);
        outcome = ej_nt_answer(w.N[u].Dn, w.N[u].HasCaps, w.N[u].Caps, &cr,
                               &veto, vetoName, &text, &withName,
                               &notRemovable);
        if (outcome != INST_EJ_DONE) {
            if (withName) {
                char name[MAX_PATH + 16];
                if (veto == 0 || vetoName[0] == '\0') {
                    tr_sprintf(name, sizeof(name), "veto %lu", (unsigned long)veto);
                } else {
                    tr_copy(name, vetoName, sizeof(name));
                }
                /* The text carries one %s. */
                {
                    char line[1024];
                    _snprintf(line, sizeof(line) - 1, text, name);
                    line[sizeof(line) - 1] = '\0';
                    tr_put(&t, line);
                }
            } else {
                tr_put(&t, text);
            }
            if (outcome == INST_EJ_FAILED) {
                tr_printf(&t, "\n(code 0x%08lX)", (unsigned long)cr);
            }
            *rights = outcome == INST_EJ_RIGHTS;
            code = inst_eject_code(outcome);
            goto out;
        }
        tr_printf(&t, "Windows has stopped %s.\n", q->Desc);
        if (env_w2k()) {
            w2k_stopped_add(w.N[u].Id);
        }
        if (notRemovable) {
            tr_put(&t, "Until you unplug it, Windows may start it again when it "
                       "next looks for new hardware.\n");
        } else if (admin) {
            /* Record 21 section 7.4, revision 3 (decision M16): an
             * administrator's own successful eject confirms itself, so
             * the tunnel comes down; the mutex is still held. */
            const char *c = ej_mark_confirm(q, &w, u, &pre);
            if (c != NULL) {
                tr_printf(&t, "%s\n", c);
            }
        }
        {
            int kind = tr_eject_watch_kind(admin, notRemovable, env_w2k(),
                                           admin || notRemovable
                                               ? TR_SV_UNREAD
                                               : mksvc_state());
            if (kind == TR_EJW_SERVICE) {
                /* The mark service writes its confirmation under this
                 * mutex (xhcimark.c's mk_confirm), so a watch that held
                 * it would wait for nothing. Windows has answered; the
                 * rest only reads. */
                ej_unlock(m);
                m = NULL;
            }
            tunnelNote = ej_watch_tunnel(q, kind, pciePre, &qPre, &quit);
            if (quit) {
                /* Windows stopped the unit; the installer ends the tool. */
                code = INST_EXIT_DONE;
                goto out;
            }
        }
    } else {
        int notClean;
        TR_U32 unit;

        /* Asked of the Thunderbolt driver (task 43.18), under Q3's start
         * epoch and content generation, which the last query just now
         * still carried. */
        unit = inst_ej_unit_loc(w.N[u].Id);
        if (unit == INST_EJ_NO_LOC) {
            tr_put(&t, "The device's place below the port could not be read; "
                       "nothing was stopped.");
            goto out;
        }
        outcome = ej_ask9x(q, &w, &q3, unit, &text, &notClean);
        if (outcome < 0) {
            tr_put(&t, text);
            code = INST_EXIT_FAILED;
            goto out;
        }
        if (outcome != INST_EJ_DONE) {
            tr_put(&t, text);
            code = inst_eject_code(outcome);
            goto out;
        }
        tr_printf(&t, "Windows has stopped %s.\n", q->Desc);
        if (notClean) {
            tr_printf(&t, "%s\n", inst_ej_not_clean_text());
        }
        /* No "until you unplug it ..." line (owner): the
         * unplug line below says it is safe to disconnect, and only that. */
    }
    if (tunnelNote != NULL) {
        tr_printf(&t, "%s\n", tunnelNote);
    }
    u = ej_after(q, single);
    tr_printf(&t, "\n%s", inst_unplug_text(u, INST_TOOL_TREE));
    code = u == INST_UNPLUG_RESTARTED ? INST_EXIT_STEPS : INST_EXIT_DONE;
out:
    ej_unlock(m);
    free(b1);
    free(b2);
    free(b3);
    free(w.N);
    free(one);
    return code;
}

/* Vista and later: the eject again, elevated, as a one-shot run (record 25
 * section 6.4). */
static void ej_elevated(HWND owner, const char *unitId)
{
    SHELLEXECUTEINFOA se;
    char exe[MAX_PATH];
    char args[INST_ID_CHARS + 32];

    if (envMajor < 6 || GetModuleFileNameA(NULL, exe, sizeof(exe)) == 0) {
        return;
    }
    tr_sprintf(args, sizeof(args), "/eject \"id=%s\"", unitId);
    memset(&se, 0, sizeof(se));
    se.cbSize = sizeof(se);
    se.hwnd = owner;
    se.lpVerb = "runas";
    se.lpFile = exe;
    se.lpParameters = args;
    se.nShow = SW_SHOWNORMAL;
    ShellExecuteExA(&se);
}

static void tray_balloon(const char *title, const char *text, int warn);
/* A balloon's kind: TRAY_BK_OTHER, the "can run faster" notice's, or the
 * USB drive notice's (record 25 section 7.8). */
#define TRAY_BK_OTHER   0
#define TRAY_BK_FAST    1
#define TRAY_BK_DRIVE   2
#define TRAY_BK_HOLD    3       /* a held port's notice (task 50.7)         */
static void tray_balloon_as(const char *title, const char *text, int warn,
                            int kind);
static int tray_balloon_send(const char *title, const char *text, int warn,
                             int kind);
/* The drive notice's view of the other balloons (section 7.8 item 8). */
static TR_BSEND storSend;       /* the drive balloon's re-send watch        */
/* Task 50.7: the hold notice's re-send watch (record 25 section 24 item
 * 5), whether the balloon shown is the hold notice's, a re-send owed and
 * since when, and what was announced (controller key, location, kind and
 * the text as sent). */
static TR_BSEND holdSend;
static TR_BKIND holdKind;
static int holdOwed;
static DWORD holdOwedAt;
static TR_U32 holdSentKey;
static TR_U32 holdSentLoc;
static int holdSentHold;
static char holdSentText[256];
static TR_BKIND storKind;       /* whether the balloon shown is the drive's */
static int storHaveOther;       /* another balloon of the tool's was sent ... */
static DWORD storOtherAt;       /* ... at this tick                         */
static DWORD fastSentAt;        /* the faster notice's balloon sent         */
static int storSuspended;       /* from PBT_APMSUSPEND to the resume        */
static int storResumeQuiet;     /* within TR_STOR_RESUME_MS of the resume   */
static DWORD storResumeTick;
static void tray_balloon_clear(void);

/* ======================================================================== */
/* Plain USB devices (record 25 section 6.5, revision 7)                     */
/* ======================================================================== */

#define TR_GETIDLIST_EJECTRELATIONS     0x00000004UL
#define TR_GETIDLIST_REMOVALRELATIONS   0x00000008UL

/* Room for the reason a set could not be read, for the details. */
#define TR_USB_SET_FAIL_BYTES (INST_ID_CHARS * 2 + 64)
#define TR_USB_REL_MAX        65536UL

typedef struct _USBWORK {
    DNODE Before[TR_MAX_DEVS];
    DNODE After[TR_MAX_DEVS];
    char Relations[TR_USB_REL_MAX + 2];
} USBWORK;

/* The relations of one kind of devnode `id` added to set (walk indexes):
 * 1 read (possibly none), 0 not read or naming a devnode the walk lacks. */
static int usb_relations(const WALK *w, const char *id, ULONG flags, int *set,
                         int cap, int *n, int *over, char *setFail, char *buf)
{
    ULONG len = 0;
    const char *p;
    DWORD cr;

    if (api.ListSize == NULL || api.List == NULL) {
        tr_copy(setFail, "this Windows does not offer the relations call",
                TR_USB_SET_FAIL_BYTES);
        return 0;
    }
    cr = api.ListSize(&len, id, flags);
    if (cr == TR_CR_NO_SUCH_VALUE) {
        return 1;   /* Windows 7: a devnode with no relations of the kind */
    }
    if (cr != TR_CR_SUCCESS) {
        tr_sprintf(setFail, TR_USB_SET_FAIL_BYTES, "%s relations of %s: answer 0x%08lX",
                   flags == TR_GETIDLIST_EJECTRELATIONS ? "ejection" : "removal",
                   id, (unsigned long)cr);
        return 0;
    }
    if (len <= 1) {
        return 1;
    }
    if (len > TR_USB_REL_MAX) {
        tr_copy(setFail, "a relations list too long", TR_USB_SET_FAIL_BYTES);
        return 0;
    }
    if (buf == NULL) {
        return 0;
    }
    memset(buf, 0, len + 2);
    cr = api.List(id, buf, len, flags);
    if (cr != TR_CR_SUCCESS) {
        tr_sprintf(setFail, TR_USB_SET_FAIL_BYTES, "the relations list of %s: answer "
                   "0x%08lX", id, (unsigned long)cr);
        return 0;
    }
    for (p = buf; p < buf + len && *p != '\0'; p += strlen(p) + 1) {
        int k = walk_find_id(w, p);
        int j;
        int seen = 0;
        if (k < 0) {
            tr_sprintf(setFail, TR_USB_SET_FAIL_BYTES, "%s is not in the device list",
                       p);
            return 0;
        }
        for (j = 0; j < *n; j++) {
            if (set[j] == k) {
                seen = 1;
            }
        }
        if (!seen) {
            if (*n < cap) {
                set[(*n)++] = k;
            } else {
                *over = 1;
            }
        }
    }
    return 1;
}

/* The set of devnode d (section 6.5): the device, every devnode below it,
 * and on NT the removal and ejection relations of every member and what is
 * below them, until nothing new is added. 1 when known; *over when more
 * than cap. */
static int usb_set_buf(const WALK *w, int d, int *set, int cap, int *n,
                       int *over, char *setFail, char *relations)
{
    char scratch[TR_USB_SET_FAIL_BYTES];
    int i;
    int known = 1;

    if (setFail == NULL) {
        setFail = scratch;
    }
    *n = 0;
    *over = 0;
    if (d < 0 || cap < 1) {
        return 0;
    }
    set[(*n)++] = d;
    for (i = 0; i < *n; i++) {
        int m = set[i];
        int c;
        for (c = 0; c < w->Count; c++) {
            if (w->N[c].Parent == m) {
                int j;
                int seen = 0;
                for (j = 0; j < *n; j++) {
                    if (set[j] == c) {
                        seen = 1;
                    }
                }
                if (!seen) {
                    if (*n < cap) {
                        set[(*n)++] = c;
                    } else {
                        *over = 1;
                    }
                }
            }
        }
        if (envNt && known) {
            if (!usb_relations(w, w->N[m].Id, TR_GETIDLIST_REMOVALRELATIONS, set,
                               cap, n, over, setFail, relations) ||
                !usb_relations(w, w->N[m].Id, TR_GETIDLIST_EJECTRELATIONS, set,
                               cap, n, over, setFail, relations)) {
                known = 0;
            }
        }
    }
    return known;
}

/* Model and confirmation reads are on the UI thread. */
static int usb_set(const WALK *w, int d, int *set, int cap, int *n, int *over,
                   char *setFail)
{
    char *relations = NULL;
    int known;

    if (envNt) {
        relations = (char *)malloc(TR_USB_REL_MAX + 2);
    }
    known = usb_set_buf(w, d, set, cap, n, over, setFail, relations);
    free(relations);
    return known;
}

/* The routines the eject needs, and the watcher that counts changes. */
static int usb_call_available(void)
{
    return watchOk && (envNt ? api.Eject != NULL
                             : (api.QueryRemove != NULL && api.Remove != NULL));
}

/* A disk of Windows' class, or a storage driver's of this package on the
 * systems where that has no class. */
static int usb_is_disk(const DNODE *m)
{
    return m->IsDisk || ((!envNt || tr_wcm_on()) &&
                         tr_usb_ios_disk(m->Hw, m->HwBytes));
}

/* The facts of the rule for devnode d of walk w and its set. */
static void usb_facts(const WALK *w, int d, int portIsHub, int devClass,
                      const int *set, int n, int known, int over, int w2k, TR_USBF *f)
{
    int i;

    memset(f, 0, sizeof(*f));
    f->Nt = envNt;
    f->W2k = w2k;
    f->HaveDevnode = d >= 0;
    f->IsHub = portIsHub;
    f->Radio = devClass == 0xE0;
    if (d < 0) {
        return;
    }
    f->Started = (w->N[d].Status & INST_DN_STARTED) != 0;
    f->Problem = w->N[d].Problem;
    f->SetKnown = known;
    f->SetCount = over ? TR_USB_SET_MAX + 1 : n;
    f->ReadWhole = 1;
    f->CallAvailable = usb_call_available();
    for (i = 0; i < n; i++) {
        const DNODE *m = &w->N[set[i]];
        if (m->IsHubId) {
            f->IsHub = 1;
        }
        if (m->IsUsbHc) {
            f->IsController = 1;
        }
        if (m->IsHid) {
            f->Hid = 1;
        }
        if (tr_msz_has_prefix(m->Hw, m->HwBytes, "USB\\Class_E0") ||
            tr_msz_has_prefix(m->Compat, m->CompatBytes, "USB\\Class_E0")) {
            f->Radio = 1;
        }
        if (usb_is_disk(m)) {
            f->Disks++;
        }
        if (m->IsVolume) {
            f->Volumes++;
        }
        if (!m->ReadOk || m->Incomplete) {
            f->ReadWhole = 0;   /* a member, or a child of one, not read */
        }
    }
}

/* Every device at a USB port of the model: its rule and its set. */
static void usb_derive(void)
{
    static int set[TR_USB_SET_MAX + 1];
    int k;

    for (k = 0; k < gw.Count; k++) {
        gw.N[k].UPort = -1;
        gw.N[k].UsbOf = -1;
        gw.N[k].UsbRule = TR_UE_DETAILS;
        gw.N[k].UsbWhy = NULL;
    }
    for (k = 0; k < upCount; k++) {
        UPORT *p = &up[k];
        if (p->Dn >= 0 && p->HaveConn && p->Conn.Status == TR_CS_CONNECTED &&
            gw.N[p->Dn].UPort < 0) {
            gw.N[p->Dn].UPort = k;
        }
    }
    for (k = 0; k < gw.Count; k++) {
        TR_USBF f;
        int n;
        int over;
        int known;
        int i;
        const UPORT *p;
        if (gw.N[k].UPort < 0) {
            continue;
        }
        p = &up[gw.N[k].UPort];
        known = usb_set(&gw, k, set, TR_USB_SET_MAX + 1, &n, &over, NULL);
        usb_facts(&gw, k, p->Conn.IsHub, p->Conn.Dev[4], set, n, known, over,
                  w2k_code24(&gw.N[k]), &f);
        gw.N[k].UsbRule = tr_usb_rule(&f, &gw.N[k].UsbWhy);
        if (gw.N[k].UsbRule != TR_UE_DETAILS) {
            /* The first listed device by devnode index owns each member. */
            for (i = 0; i < n; i++) {
                if (gw.N[set[i]].UsbOf < 0) {
                    gw.N[set[i]].UsbOf = k;
                }
            }
        }
    }
}

static int usb_port_device(int d)
{
    return d >= 0 && d < gw.Count && gw.N[d].UPort >= 0;
}

/* 1 when devnode d is a USB device section 6.5 lists. */
static int usb_listed(int d)
{
    return usb_port_device(d) && gw.N[d].UsbRule != TR_UE_DETAILS;
}

/* What the user sees for USB device d: its disks and their letters, else
 * its own name; with tray above 0, the tray menu's cut (unit_label_n). */
static void usb_label_n(int d, int tray, char *out, size_t cap)
{
    char names[512];
    char letters[TR_LETTERS_BYTES];
    TR_TEXT t;
    int i;

    tr_text_init(&t, names, sizeof(names));
    letters[0] = '\0';
    for (i = 0; usb_listed(d) && i < gw.Count; i++) {
        if (gw.N[i].UsbOf == d && gw.N[i].IsDisk) {
            tr_printf(&t, "%s%s", t.Len ? ", " : "",
                      gw.N[i].Friendly[0] ? gw.N[i].Friendly : dn_name(&gw.N[i]));
            tr_letters_add(letters, gw.N[i].Letters);
        }
    }
    if (tray > 0) {
        tr_tray_label(dn_name(&gw.N[d]), names, letters, tray, label_lead,
                      out, cap);
    } else {
        tr_unit_label(dn_name(&gw.N[d]), names, letters, label_lead, out,
                      cap);
    }
}

static void usb_label(int d, char *out, size_t cap)
{
    usb_label_n(d, 0, out, cap);
}

/* The letters of USB device d's disks as text ("F:, G:"), or its name. */
static void usb_what(int d, char *out, size_t cap)
{
    char letters[TR_LETTERS_BYTES];
    int i;

    letters[0] = '\0';
    for (i = 0; i < gw.Count; i++) {
        if (gw.N[i].UsbOf == d && gw.N[i].IsDisk) {
            tr_letters_add(letters, gw.N[i].Letters);
        }
    }
    tr_letters_text(letters, out, cap);
    if (out[0] == '\0') {
        tr_copy(out, dn_name(&gw.N[d]), cap);
    }
}

static const char *usb_suffix(int d)
{
    if (!usb_listed(d)) {
        return "";
    }
    if (gw.N[d].UsbRule == TR_UE_OFFER) {
        return "  [can be stopped]";
    }
    if (tr_held_for_eject(gw.N[d].Problem, w2k_code24(&gw.N[d]))) {
        return "  [stopped - unplug it]";
    }
    return "";
}

/* Why device d cannot be stopped now. NULL only for an offered device. */
static const char *usb_why(int d)
{
    if (!usb_port_device(d)) {
        return "it is not a USB device that can be stopped here";
    }
    return gw.N[d].UsbWhy;
}

/* The Safely Remove details of the resolved target. */
static void details_eject(TR_TEXT *t, int d)
{
    int i;

    if (d < 0) {
        return;
    }
    if (!usb_port_device(d)) {
        details_unit(t, d);
        return;
    }
    if (gw.N[d].UsbRule == TR_UE_OFFER) {
        tr_put(t, "  Safely Remove: can be stopped here (Action > Safely Remove)\n");
    } else if (gw.N[d].UsbRule == TR_UE_LISTED) {
        static int set[TR_USB_SET_MAX + 1];
        int n;
        int over;
        char setFail[TR_USB_SET_FAIL_BYTES];

        tr_printf(t, "  Safely Remove: not now - %s\n", gw.N[d].UsbWhy);
        setFail[0] = '\0';
        if (usbJob == NULL &&
            !usb_set(&gw, d, set, TR_USB_SET_MAX + 1, &n, &over, setFail) &&
            setFail[0] != '\0') {
            tr_printf(t, "  (%s)\n", setFail);
        }
    } else {
        tr_printf(t, "  Safely Remove: not offered - %s\n",
                  gw.N[d].UsbWhy != NULL ? gw.N[d].UsbWhy : "not a device to stop");
    }
    if (gw.N[d].UsbRule != TR_UE_DETAILS) {
        tr_put(t, "  Devices that stop with it:\n");
        for (i = 0; i < gw.Count; i++) {
            if (gw.N[i].UsbOf == d) {
                tr_printf(t, "\001    %s\n", dn_name(&gw.N[i]));
            }
        }
    }
}

/* ---- the transaction (section 6.5) ---------------------------------------- */

typedef struct _USBREQ {
    char Id[INST_ID_CHARS];
    char ParentId[INST_ID_CHARS];
    char Label[160];        /* disks and letters, or the device's name      */
    char Name[128];         /* the device's own devnode                     */
    char What[TR_LETTERS_TEXT_BYTES + 32]; /* letters, or the name         */
    int Disk;               /* its set has a disk                          */
    int PortIsHub;
    int DevClass;
    int W2kStopped;
    int Count;
    char Ids[TR_USB_SET_MAX][INST_ID_CHARS];
} USBREQ;

/* The request as the model shows device d: 1 when it is offered. */
static int usb_prepare(int d, USBREQ *q)
{
    static int set[TR_USB_SET_MAX + 1];
    int n;
    int over;
    int i;

    memset(q, 0, sizeof(*q));
    if (!usb_listed(d) || gw.N[d].UsbRule != TR_UE_OFFER) {
        return 0;
    }
    if (!usb_set(&gw, d, set, TR_USB_SET_MAX + 1, &n, &over, NULL) || over ||
        n > TR_USB_SET_MAX) {
        return 0;   /* the relations grew since the rule was read */
    }
    tr_copy(q->Id, gw.N[d].Id, sizeof(q->Id));
    if (gw.N[d].Parent >= 0) {
        tr_copy(q->ParentId, gw.N[gw.N[d].Parent].Id, sizeof(q->ParentId));
    }
    usb_label(d, q->Label, sizeof(q->Label));
    tr_copy(q->Name, dn_name(&gw.N[d]), sizeof(q->Name));
    usb_what(d, q->What, sizeof(q->What));
    q->PortIsHub = up[gw.N[d].UPort].Conn.IsHub;
    q->DevClass = up[gw.N[d].UPort].Conn.Dev[4];
    q->W2kStopped = tr_w2k_code24(env_w2k(), w2k_stopped_has(q->Id), 0, 0);
    for (i = 0; i < n; i++) {
        tr_copy(q->Ids[q->Count++], gw.N[set[i]].Id, sizeof(q->Ids[0]));
        q->Disk |= usb_is_disk(&gw.N[set[i]]);
    }
    return 1;
}

static int usb_confirm(HWND owner, const USBREQ *q)
{
    static char text[TR_USB_SET_MAX * (INST_ID_CHARS + 8) + 4096];
    static char lineBuf[TR_USB_SET_MAX][256];
    const char *lines[TR_USB_SET_MAX];
    TR_TEXT t;
    int disks = 0;
    int i;

    tr_text_init(&t, text, sizeof(text));
    for (i = 0; i < q->Count && disks < TR_USB_SET_MAX; i++) {
        int k = walk_find_id(&gw, q->Ids[i]);
        if (k >= 0 && gw.N[k].IsDisk) {
            tr_disk_line(gw.N[k].Friendly[0] ? gw.N[k].Friendly : dn_name(&gw.N[k]),
                         gw.N[k].Letters, lineBuf[disks], sizeof(lineBuf[disks]));
            lines[disks] = lineBuf[disks];
            disks++;
        }
    }
    tr_confirm_lead(&t, q->Name, q->Label, lines, disks);
    for (i = 0; i < q->Count; i++) {
        int k = walk_find_id(&gw, q->Ids[i]);
        tr_printf(&t, "    %s\n", k >= 0 ? dn_name(&gw.N[k]) : q->Ids[i]);
    }
    tr_put(&t, "\nClose any program that uses them first.");
    if (t.Overflow) {
        MessageBoxA(owner, "The list of devices to stop is too long to show, so "
                    "nothing is stopped from here.", "Stop a USB device",
                    MB_OK | MB_ICONWARNING | MB_SETFOREGROUND);
        return 0;
    }
    return MessageBoxA(owner, text, "Stop a USB device",
                       MB_OKCANCEL | MB_ICONQUESTION | MB_SETFOREGROUND) == IDOK;
}

/* After an accepted call: what a new walk reads (section 6.5 step 5). */
static int usb_after(const USBREQ *q, TR_TEXT *t, int *markStopped, DNODE *nodes)
{
    WALK w;
    int d = -1;
    int walked;
    int kind;
    int code = INST_EXIT_DONE;

    walked = walk_into(&w, nodes);
    if (walked) {
        d = walk_find_id(&w, q->Id);
    }
    kind = tr_usb_after_kind(walked, d >= 0, w.Bad,
                             d >= 0 && dn_started(&w.N[d]),
                             d >= 0 ? w.N[d].Problem : 0, env_w2k());
    if (kind == TR_UA_STARTED) {
        tr_put(t, "\nThe device has started again, so it is not safe to unplug.");
        code = INST_EXIT_STEPS;
    } else if (kind == TR_UA_UNPLUG) {
        if (d >= 0 && env_w2k()) {
            *markStopped = 1;
        }
        tr_put(t, "\nYou can now unplug the device.");
    } else {
        tr_put(t, "\nIts state could not be read again: check that it is not "
                  "running before you unplug it.");
    }
    return code;
}

/* Rebuild the confirmed stop set and resolve the devnode for this walk. */
static int usb_revalidate(const USBREQ *q, USBWORK *work, WALK *w, TR_TEXT *t)
{
    int set[TR_USB_SET_MAX + 1];
    const char *nowIds[TR_USB_SET_MAX];
    const char *thenIds[TR_USB_SET_MAX];
    TR_USBF f;
    const char *why;
    int d;
    int n;
    int over;
    int known;
    int i;

    if (!walk_into(w, work->Before)) {
        tr_put(t, "The device list cannot be read now; nothing was stopped.");
        return -1;
    }
    d = walk_find_id(w, q->Id);
    if (d < 0) {
        tr_printf(t, "%s is no longer connected; nothing was stopped.", q->Label);
        return -1;
    }
    known = usb_set_buf(w, d, set, TR_USB_SET_MAX + 1, &n, &over, NULL,
                        work->Relations);
    usb_facts(w, d, q->PortIsHub, q->DevClass, set, n, known, over,
              q->W2kStopped, &f);
    if (n > TR_USB_SET_MAX || q->Count < 1 || q->Count > TR_USB_SET_MAX) {
        tr_printf(t, "%s cannot be stopped now: too many devices would stop "
                      "with it to list. Nothing was stopped.", q->Label);
        return -1;
    }
    for (i = 0; i < n; i++) {
        nowIds[i] = w->N[set[i]].Id;
    }
    for (i = 0; i < q->Count; i++) {
        thenIds[i] = q->Ids[i];
    }
    if (!tr_usb_recheck(w->N[d].Parent >= 0 ? w->N[w->N[d].Parent].Id : "",
                        q->ParentId, nowIds, n, thenIds, q->Count, &f, &why)) {
        tr_printf(t, "%s cannot be stopped now: %s. Nothing was stopped.",
                  q->Label, why != NULL ? why : "it changed");
        return -1;
    }
    return d;
}

/* The transaction (section 6.5 steps 2 to 5). Returns XHCIINST's exit
 * code; msg the answer; *rights for a rights refusal. */
static int usb_run(const USBREQ *q, char *msg, size_t cap, int *rights,
                   int *markStopped, USBWORK *work)
{
    char answer[1024];
    HANDLE m;
    WALK w;
    int d;
    int tries;
    LONG gen;
    ULONG veto = 0;
    char vetoName[MAX_PATH];
    int i;
    int outcome;
    int code = INST_EXIT_REFUSED;
    DWORD cr;
    TR_TEXT t;

    *rights = 0;
    *markStopped = 0;
    tr_text_init(&t, msg, cap);
    if (!usb_call_available()) {
        tr_put(&t, "This Windows does not offer the call that stops a device.");
        return INST_EXIT_REFUSED;
    }
    m = ej_lock();
    if (m == NULL) {
        tr_put(&t, "Another program is removing a device; try again when it has "
                   "finished.");
        return INST_EXIT_REFUSED;
    }
    memset(vetoName, 0, sizeof(vetoName));
    /* Broadcasts before the walk can be unrelated to this stop. A
     * broadcast during validation makes the devnode reading suspect. */
    for (tries = 0; tries < 2; tries++) {
        tr_text_init(&t, msg, cap);
        gen = chgCount;
        d = usb_revalidate(q, work, &w, &t);
        if (gen == chgCount) {
            break;
        }
    }
    if (tries == 2) {
        tr_text_init(&t, msg, cap);
        tr_put(&t, "The device list changed; nothing was stopped. Look at the "
                   "tree again.");
        goto out;
    }
    if (d < 0) {
        goto out;
    }
    if (envNt) {
        cr = api.Eject(w.N[d].Dn, &veto, vetoName, MAX_PATH, 0);
        vetoName[MAX_PATH - 1] = '\0';
        {
            int inSet = 0;
            for (i = 0; i < q->Count; i++) {
                if (vetoName[0] != '\0' && tr_eq(vetoName, q->Ids[i])) {
                    inSet = 1;
                }
            }
            outcome = tr_usb_answer_nt(cr, veto, vetoName, inSet, q->What,
                                       envMajor, q->Disk, answer,
                                       sizeof(answer));
        }
        if (outcome != INST_EJ_DONE) {
            tr_put(&t, answer);
            *rights = outcome == INST_EJ_RIGHTS;
            code = inst_eject_code(outcome);
            goto out;
        }
        tr_printf(&t, "Windows has stopped %s.", q->Label);
        code = usb_after(q, &t, markStopped, work->After);
    } else {
        const char *text;
        cr = api.QueryRemove(w.N[d].Dn, TR_UI_NOT_OK);
        outcome = tr_usb_answer9x(cr, q->What, q->Disk, answer,
                                  sizeof(answer));
        if (outcome != INST_EJ_DONE) {
            tr_put(&t, answer);
            code = inst_eject_code(outcome);
            goto out;
        }
        /* Accepted: the removal always follows (record 24 section 7.1). */
        cr = api.Remove(w.N[d].Dn, TR_UI_NOT_OK);
        if (cr == INST_CR_REMOVE_VETOED && tr_wcm_on95()) {
            /* rdc-winwdm's one request is the query too: refused, nothing
             * has begun. */
            outcome = tr_usb_answer9x(cr, q->What, q->Disk, answer,
                                      sizeof(answer));
            tr_put(&t, answer);
            code = inst_eject_code(outcome);
            goto out;
        }
        outcome = inst_eject9x_remove(cr, &text);
        if (outcome != INST_EJ_DONE) {
            tr_printf(&t, "%s\n(code 0x%08lX)", text, (unsigned long)cr);
            code = inst_eject_code(outcome);
            goto out;
        }
        tr_printf(&t, "Windows has stopped %s.", q->Label);
        code = usb_after(q, &t, markStopped, work->After);
        tr_put(&t, "\nUntil you unplug it, Device Manager's Refresh can start it "
                   "again.");
    }
out:
    ej_unlock(m);
    return code;
}

typedef struct _USBJOB {
    USBREQ Request;
    USBWORK *Work;
    char Answer[2048];
    HANDLE Thread;
    HWND Receiver;
    int FromTray;
    int Show;
    int Rights;
    int MarkStopped;
    int Code;
} USBJOB;

static void update_status(void);
static void quit_all(void);

static DWORD WINAPI usb_eject_thread(LPVOID arg)
{
    USBJOB *job = (USBJOB *)arg;

    job->Code = usb_run(&job->Request, job->Answer, sizeof(job->Answer),
                        &job->Rights, &job->MarkStopped, job->Work);
    PostMessageA(job->Receiver, WM_TREJECT, 0, 0);
    return 0;
}

static void usb_eject_answer(HWND owner, USBJOB *job)
{
    char *msg = job->Answer;

    tr_join_lines(msg);
    if (job->Rights && envMajor >= 6) {
        char ask[2300];
        tr_sprintf(ask, sizeof(ask), "%s\n\nTry again as an administrator?", msg);
        if (MessageBoxA(owner, ask, "RDC USB Tree",
                        MB_YESNO | MB_ICONWARNING) == IDYES) {
            ej_elevated(owner, job->Request.Id);
        }
    } else if (job->FromTray && (shellV5 || tr_pop_ready(hTray)) &&
               strlen(msg) < 250) {
        tray_balloon(job->Code == INST_EXIT_DONE ? "Device stopped"
                                                : "Device not stopped",
                     msg, job->Code != INST_EXIT_DONE);
    } else {
        MessageBoxA(owner, msg, "RDC USB Tree",
                    MB_OK | (job->Code == INST_EXIT_DONE ? MB_ICONINFORMATION
                                                        : MB_ICONWARNING));
    }
}

/* Thread exit publishes the answer, including when PostMessage fails. */
static void usb_eject_collect(HWND receiver)
{
    USBJOB *job = usbJob;

    if (job == NULL || WaitForSingleObject(job->Thread, 0) != WAIT_OBJECT_0) {
        return;
    }
    CloseHandle(job->Thread);
    KillTimer(receiver, TIMER_EJECT);
    usbJob = NULL;
    if (job->MarkStopped) {
        w2k_stopped_add(job->Request.Id);
    }
    if (hStatus != NULL) {
        update_status();
    }
    if (!quitting && (job->Show || job->Code != INST_EXIT_DONE)) {
        HWND owner = job->FromTray ? receiver : job->Show ? hMain : NULL;
        usb_eject_answer(owner, job);
    }
    free(job->Work);
    free(job);
    trActionBusy = 0;
    if (quitting) {
        quitting = 0;
        quit_all();
    } else if (hTray != NULL) {
        SetTimer(hTray, TIMER_CHANGE, 1, NULL);
    }
}

static int usb_eject_start(HWND receiver, USBJOB *job)
{
    DWORD tid;

    job->Receiver = receiver;
    if (SetTimer(receiver, TIMER_EJECT, 100, NULL) == 0) {
        return 0;
    }
    job->Thread = CreateThread(NULL, 0, usb_eject_thread, job, 0, &tid);
    if (job->Thread == NULL) {
        KillTimer(receiver, TIMER_EJECT);
        return 0;
    }
    usbJob = job;
    if (hStatus != NULL) {
        update_status();
    }
    return 1;
}

static void usb_eject_window_closed(void)
{
    if (usbJob != NULL && !usbJob->FromTray) {
        usbJob->Show = 0;
    }
}

/* The whole eject of USB device d from the window or the tray. */
static void usb_eject_ui(HWND owner, int d, int fromTray)
{
    USBJOB *job = (USBJOB *)calloc(1, sizeof(*job));
    const char *why = usb_why(d);

    if (job == NULL) {
        return;
    }
    if (why != NULL || !usb_prepare(d, &job->Request)) {
        tr_sprintf(job->Answer, sizeof(job->Answer),
                   "%s cannot be stopped here: %s.",
                   d >= 0 ? dn_name(&gw.N[d]) : "This device",
                   why != NULL ? why : "what would stop with it changed");
        MessageBoxA(owner, job->Answer, "RDC USB Tree", MB_OK | MB_ICONINFORMATION);
        free(job);
        return;
    }
    if (!usb_confirm(owner, &job->Request)) {
        free(job);
        return;
    }
    if (quitting || (hTray == NULL && !tr_wcm_on())) {
        free(job);
        return;
    }
    job->FromTray = fromTray;
    job->Show = 1;
    job->Work = (USBWORK *)malloc(sizeof(*job->Work));
    if (job->Work != NULL && tr_wcm_on()) {
        HCURSOR old = SetCursor(LoadCursor(NULL, IDC_WAIT));
        job->Code = usb_run(&job->Request, job->Answer, sizeof(job->Answer),
                            &job->Rights, &job->MarkStopped, job->Work);
        SetCursor(old);
        if (job->MarkStopped) {
            w2k_stopped_add(job->Request.Id);
        }
        usb_eject_answer(owner, job);
    } else {
        if (job->Work != NULL && usb_eject_start(hTray, job)) {
            return;
        }
        MessageBoxA(owner, "The stop could not be started.", "RDC USB Tree",
                    MB_OK | MB_ICONWARNING);
    }
    free(job->Work);
    free(job);
}

/* /eject id= for a USB device: the whole transaction once. */
static int usb_run_eject(int d)
{
    USBREQ *q = (USBREQ *)calloc(1, sizeof(USBREQ));
    USBWORK *work;
    char msg[2048];
    const char *why = usb_why(d);
    int rights;
    int markStopped;
    int code;

    if (q == NULL) {
        return INST_EXIT_FAILED;
    }
    if (why != NULL || !usb_prepare(d, q)) {
        tr_sprintf(msg, sizeof(msg), "%s cannot be stopped here: %s.",
                   dn_name(&gw.N[d]),
                   why != NULL ? why : "what would stop with it changed");
        say(msg, 1);
        free(q);
        return INST_EXIT_REFUSED;
    }
    if (!usb_confirm(NULL, q)) {
        free(q);
        return INST_EXIT_REFUSED;
    }
    work = (USBWORK *)malloc(sizeof(*work));
    if (work == NULL) {
        say("The stop could not be started.", 1);
        free(q);
        return INST_EXIT_FAILED;
    }
    code = usb_run(q, msg, sizeof(msg), &rights, &markStopped, work);
    free(work);
    if (markStopped) {
        w2k_stopped_add(q->Id);
    }
    tr_join_lines(msg);
    say(msg, code != INST_EXIT_DONE);
    free(q);
    return code;
}

/* ---- the watcher (section 6.5 step 1) -------------------------------------- */

static LRESULT CALLBACK watch_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_DEVICECHANGE) {
        InterlockedIncrement((LONG *)&chgCount);
        return TRUE;
    }
    return DefWindowProcA(w, msg, wp, lp);
}

/* A thread with a hidden top-level window and a loop of its own: it counts
 * every device-change broadcast whatever the main thread waits on. */
static DWORD WINAPI watch_thread(LPVOID arg)
{
    HANDLE ready = (HANDLE)arg;
    WNDCLASSA wc;
    HWND h;
    MSG m;

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = watch_proc;
    wc.hInstance = hInst;
    wc.lpszClassName = "RdcuTrWatch";
    RegisterClassA(&wc);
    h = CreateWindowExA(WS_EX_TOOLWINDOW, "RdcuTrWatch", "", WS_POPUP, 0, 0, 0,
                        0, NULL, NULL, hInst, NULL);
    watchOk = h != NULL;
    SetEvent(ready);
    if (h == NULL) {
        return 1;
    }
    while (GetMessageA(&m, NULL, 0, 0) > 0) {
        DispatchMessageA(&m);
    }
    return 0;
}

static void watch_start(void)
{
    HANDLE ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    HANDLE th;
    DWORD tid;

    if (ready == NULL) {
        return;
    }
    th = CreateThread(NULL, 0, watch_thread, ready, 0, &tid);
    if (th != NULL) {
        WaitForSingleObject(ready, 5000);
        CloseHandle(th);
    }
    CloseHandle(ready);
}

/* The whole eject of one unit, or of a USB device (section 6.5), from the
 * window or the tray. */
static void ej_unit_run(HWND owner, int u, int fromTray);

/* A stop of unit u, one at a time and never beside a restart. */
static void ej_unit(HWND owner, int u, int fromTray)
{
    if (trActionBusy) {
        /* Shown as the stop's own answers are: from the tray its balloon
         * or pop-up, so that the running action is not held by a box. */
        if (fromTray && (shellV5 || tr_pop_ready(hTray))) {
            tray_balloon("Device not stopped", TR_RST_R7, 1);
        } else {
            MessageBoxA(owner, TR_RST_R7, "RDC USB Tree",
                        MB_OK | MB_ICONINFORMATION);
        }
        return;
    }
    trActionBusy = 1;
    ej_unit_run(owner, u, fromTray);
    if (usbJob == NULL) {
        trActionBusy = 0;
    }
}

static void ej_unit_run(HWND owner, int u, int fromTray)
{
    EJREQ *q;
    char msg[2048];
    const char *why;
    int rights = 0;
    int code;
    int hasCaps;
    ULONG caps;
    HCURSOR old;

    if (usb_port_device(u)) {
        usb_eject_ui(owner, u, fromTray);
        return;
    }
    q = (EJREQ *)calloc(1, sizeof(EJREQ));
    if (q == NULL) {
        return;
    }
    (void)ej_first(u, &why);
    if (why != NULL || !ej_prepare(u, q)) {
        tr_sprintf(msg, sizeof(msg), "%s cannot be stopped here: %s.",
                   u >= 0 ? dn_name(&gw.N[u]) : "This device",
                   why != NULL ? why : "it is not a unit behind a tunnel port");
        MessageBoxA(owner, msg, "RDC USB Tree", MB_OK | MB_ICONINFORMATION);
        free(q);
        return;
    }
    if (ejElevBusy) {
        MessageBoxA(owner, "Another device is being stopped with administrator "
                    "rights; try again when it has finished.", "RDC USB Tree",
                    MB_OK | MB_ICONINFORMATION);
        free(q);
        return;
    }
    /* Taken before the confirmation box, in which a refresh can rebuild
     * the walk and move index u to another devnode. */
    hasCaps = gw.N[u].HasCaps;
    caps = gw.N[u].Caps;
    if (!ej_confirm(owner, q)) {
        free(q);
        return;
    }
    if (tr_elev_needed(envNt, inst_unit_not_marked(hasCaps, caps),
                       ej_is_admin())) {
        /* Not marked removable, and this process is no administrator:
         * the stop is offered with administrator rights (section 6.6). */
        if (!ej_elev_ask(owner, q)) {
            free(q);
            return;
        }
        code = ej_elev_run(owner, q, msg, sizeof(msg));
        if (ejElevQuit) {
            free(q);
            return;
        }
    } else {
        old = SetCursor(LoadCursor(NULL, IDC_WAIT));
        code = ej_run(q, msg, sizeof(msg), &rights);
        SetCursor(old);
        if (rights && envMajor >= 6) {
            char ask[2300];
            tr_join_lines(msg);
            tr_sprintf(ask, sizeof(ask), "%s\n\nTry again as an administrator?",
                       msg);
            if (MessageBoxA(owner, ask, "RDC USB Tree",
                            MB_YESNO | MB_ICONWARNING) != IDYES) {
                free(q);
                return;
            }
            code = ej_elev_run(owner, q, msg, sizeof(msg));
        }
    }
    if (ejElevQuit || quit_asked()) {
        /* An installer is waiting for the tool to end: no answer box, and
         * the next poll ends it. */
        free(q);
        return;
    }
    tr_join_lines(msg);
    if (fromTray && (shellV5 || tr_pop_ready(hTray)) && strlen(msg) < 250) {
        tray_balloon(code == INST_EXIT_DONE ? "Device stopped" : "Device not stopped",
                     msg, code != INST_EXIT_DONE);
    } else {
        MessageBoxA(owner, msg, "RDC USB Tree",
                    MB_OK | (code == INST_EXIT_DONE ? MB_ICONINFORMATION
                                                    : MB_ICONWARNING));
    }
    free(q);
}

/* ======================================================================== */
/* Settings (HKCU\Software\RDC\RDCUTR32)                                      */
/* ======================================================================== */

/* The name is the installer's too, which removes the key at the
 * uninstall; an earlier build's key is moved into it at the start
 * (rdcu_inst_trkey.h). */
#define TR_SETTINGS_KEY INST_TREE_KEY

static RECT winRect;
static int haveWinRect;

static void settings_load(void)
{
    HKEY k;
    DWORD t;
    DWORD v;
    DWORD n;

    if (RegOpenKeyExA(HKEY_CURRENT_USER, TR_SETTINGS_KEY, 0, KEY_READ, &k) !=
        ERROR_SUCCESS) {
        return;
    }
    n = sizeof(v);
    if (RegQueryValueExA(k, "View", NULL, &t, (LPBYTE)&v, &n) == ERROR_SUCCESS &&
        t == REG_DWORD) {
        viewFlags = v & TR_V_ALL;
    }
    n = sizeof(v);
    if (RegQueryValueExA(k, "Splitter", NULL, &t, (LPBYTE)&v, &n) == ERROR_SUCCESS &&
        t == REG_DWORD && v >= 80 && v < 4000) {
        splitX = (int)v;
    }
    n = sizeof(winRect);
    if (RegQueryValueExA(k, "Window", NULL, &t, (LPBYTE)&winRect, &n) ==
            ERROR_SUCCESS &&
        t == REG_BINARY && n == sizeof(winRect) &&
        winRect.right - winRect.left >= 200 && winRect.bottom - winRect.top >= 150) {
        haveWinRect = 1;
    }
    RegCloseKey(k);
}

/* Start at login, per user (record 25 section 7.4): the DWORD under the
 * settings key; 1 when it reads as a DWORD, with *value. */
static int login_read(DWORD *value)
{
    HKEY k;
    DWORD t;
    DWORD n = sizeof(*value);
    int ok;

    *value = 1;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, TR_SETTINGS_KEY, 0, KEY_READ, &k) !=
        ERROR_SUCCESS) {
        return 0;
    }
    ok = RegQueryValueExA(k, TR_LOGIN_VALUE, NULL, &t, (LPBYTE)value, &n) ==
             ERROR_SUCCESS && t == REG_DWORD && n == sizeof(*value);
    RegCloseKey(k);
    if (!ok) {
        *value = 1;
    }
    return ok;
}

static int login_on(void)
{
    DWORD v;
    int have = login_read(&v);

    return tr_tray_login_start(1, have, v);
}

static void login_set(int on)
{
    HKEY k;
    DWORD disp;
    DWORD v = on ? 1UL : 0UL;

    if (RegCreateKeyExA(HKEY_CURRENT_USER, TR_SETTINGS_KEY, 0, NULL, 0,
                        KEY_WRITE, NULL, &k, &disp) != ERROR_SUCCESS) {
        return;
    }
    RegSetValueExA(k, TR_LOGIN_VALUE, 0, REG_DWORD, (const BYTE *)&v, sizeof(v));
    RegCloseKey(k);
}

/* The machine's Run value (INSTALL writes it; INSTALL /notray deletes it):
 * without it nothing starts at login, whatever the user chooses here. */
static int login_machine(void)
{
    HKEY k;
    DWORD t;
    DWORD n = 0;
    LONG r;

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, INST_TRAY_RUN_KEY, 0, KEY_READ, &k) !=
        ERROR_SUCCESS) {
        return 0;
    }
    r = RegQueryValueExA(k, INST_TRAY_RUN_VALUE, NULL, &t, NULL, &n);
    RegCloseKey(k);
    return r == ERROR_SUCCESS;
}

/* The item in a menu: checked as the user chose, grey with the reason when
 * the machine starts nothing at login. */
static void login_item(HMENU m, int append)
{
    int machine = login_machine();
    UINT flags = MF_STRING | (login_on() ? MF_CHECKED : MF_UNCHECKED) |
                 (machine ? 0 : MF_GRAYED);
    const char *text = machine ? "Start at &login"
                               : "Start at login (off for this computer)";

    if (append) {
        AppendMenuA(m, flags, IDM_LOGIN, text);
    } else {
        ModifyMenuA(m, IDM_LOGIN, MF_BYCOMMAND | flags, IDM_LOGIN, text);
    }
}

/* The unexpected-removal warning, per user (record 25 section 7.6 item 8):
 * a DWORD beside TrayAtLogin, read at each use, so a change reaches every
 * running copy of the user's tray at its next poll. */
static int warn_on(void)
{
    HKEY k;
    DWORD t;
    DWORD v = 1;
    DWORD n = sizeof(v);
    int have = 0;

    if (RegOpenKeyExA(HKEY_CURRENT_USER, TR_SETTINGS_KEY, 0, KEY_READ, &k) ==
        ERROR_SUCCESS) {
        have = RegQueryValueExA(k, TR_WARN_VALUE, NULL, &t, (LPBYTE)&v, &n) ==
                   ERROR_SUCCESS && t == REG_DWORD && n == sizeof(v);
        RegCloseKey(k);
    }
    return tr_warn_removed(have, (TR_U32)v);
}

static void hold_notice_off(void);

static void warn_set(int on)
{
    HKEY k;
    DWORD disp;
    DWORD v = on ? 1UL : 0UL;

    if (RegCreateKeyExA(HKEY_CURRENT_USER, TR_SETTINGS_KEY, 0, NULL, 0,
                        KEY_WRITE, NULL, &k, &disp) != ERROR_SUCCESS) {
        return;
    }
    RegSetValueExA(k, TR_WARN_VALUE, 0, REG_DWORD, (const BYTE *)&v, sizeof(v));
    RegCloseKey(k);
}

/* The item in a menu: NT only (98 SE and ME never warn). */
static void warn_item(HMENU m, int append)
{
    UINT flags = MF_STRING | (warn_on() ? MF_CHECKED : MF_UNCHECKED);
    const char *text = "&Warn when a device is removed unexpectedly";

    if (!envNt) {
        if (!append) {
            DeleteMenu(m, IDM_RMWARN, MF_BYCOMMAND);
        }
        return;
    }
    if (append) {
        AppendMenuA(m, flags, IDM_RMWARN, text);
    } else {
        ModifyMenuA(m, IDM_RMWARN, MF_BYCOMMAND | flags, IDM_RMWARN, text);
    }
}

static void settings_save(void)
{
    HKEY k;
    DWORD disp;
    DWORD v;

    if (RegCreateKeyExA(HKEY_CURRENT_USER, TR_SETTINGS_KEY, 0, NULL, 0,
                        KEY_WRITE, NULL, &k, &disp) != ERROR_SUCCESS) {
        return;
    }
    v = viewFlags;
    RegSetValueExA(k, "View", 0, REG_DWORD, (const BYTE *)&v, sizeof(v));
    v = (DWORD)splitX;
    RegSetValueExA(k, "Splitter", 0, REG_DWORD, (const BYTE *)&v, sizeof(v));
    if (haveWinRect) {
        RegSetValueExA(k, "Window", 0, REG_BINARY, (const BYTE *)&winRect,
                       sizeof(winRect));
    }
    RegCloseKey(k);
}


/* ======================================================================== */
/* The "can run faster" notice (record 25 section 7.7)                       */
/* ======================================================================== */

static char fastKeys[TR_FAST_MAX][TR_FAST_KEY];
static int fastKeyN;
static int fastCount;           /* the devices counted at the last scan     */
static int fastOn;              /* the setting in force at the last scan    */
static int fastPending;         /* a balloon owed until the icon is there   */
static char fastText[256];
static TR_BKIND fastKind;       /* which balloon is up (task 43.72)         */
static TR_BKIND qsKind;         /* the same for the quick save's balloon    */
static TR_BSEND fastSend;       /* whether the shell showed it (item 9)     */
static char fastTextKey[TR_FAST_KEY];   /* the device fastText names        */
/* The High Speed case's answers (item 1), by key, the oldest replaced. */
static TR_QUAL_CACHE qualCache;
/* Every port of the model has room for its answer (tr_core.h). */
typedef char tr_qual_fits[(TR_QUAL_MAX >= TR_MAX_UPORTS) ? 1 : -1];
/* The path's limit (item 10): the fastest this computer's xHCI98 USB 3
 * ports run, read at each scan. */
static int fastTop = -1;
/* Windows' own ports (item 11): the option in force at the last scan (and
 * the notice with it), and the BOS answers by key. */
static int fastWin;
static int fastQuiet;           /* a scan that sends no balloon (item 11)   */
static TR_WBOS_CACHE wbosCache;
static HWND hFastWnd;           /* the list's window, while it is open      */
static HWND hFastEdit;
static HWND hFastOk;

static void tray_tip(TR_NID *n);

/* The DWORD `name` under `key` of root, 1 when it reads as one. */
static int fast_dword(HKEY root, const char *key, const char *name, DWORD *v)
{
    HKEY k;
    DWORD t;
    DWORD n = sizeof(*v);
    int ok;

    *v = 0;
    if (RegOpenKeyExA(root, key, 0, KEY_READ, &k) != ERROR_SUCCESS) {
        return 0;
    }
    ok = RegQueryValueExA(k, name, NULL, &t, (LPBYTE)v, &n) == ERROR_SUCCESS &&
         t == REG_DWORD && n == sizeof(*v);
    RegCloseKey(k);
    return ok;
}

/* The setting in force (section 7.7 item 7). */
static int fast_setting(void)
{
    DWORD u;
    DWORD m;
    int haveU = fast_dword(HKEY_CURRENT_USER, TR_SETTINGS_KEY, TR_FAST_VALUE, &u);
    int haveM = fast_dword(HKEY_LOCAL_MACHINE, INST_DIR_KEY, INST_FAST_VALUE, &m);

    return inst_fast_on(haveU, u, haveM, m,
                        inst_fast_default(envNt, envMajor, envMinor));
}

static void fast_set(int on)
{
    HKEY k;
    DWORD disp;
    DWORD v = on ? 1UL : 0UL;

    if (RegCreateKeyExA(HKEY_CURRENT_USER, TR_SETTINGS_KEY, 0, NULL, 0,
                        KEY_WRITE, NULL, &k, &disp) != ERROR_SUCCESS) {
        return;
    }
    RegSetValueExA(k, TR_FAST_VALUE, 0, REG_DWORD, (const BYTE *)&v, sizeof(v));
    RegCloseKey(k);
}

/* Windows' own ports watched too (item 11): the user's DWORD 1; absent,
 * 0, another type or another number leave it off. */
static int fast_win_setting(void)
{
    DWORD v;

    return fast_dword(HKEY_CURRENT_USER, TR_SETTINGS_KEY, TR_FAST_WIN_VALUE,
                      &v) && v == 1;
}

static void fast_win_set(int on)
{
    HKEY k;
    DWORD disp;
    DWORD v = on ? 1UL : 0UL;

    if (RegCreateKeyExA(HKEY_CURRENT_USER, TR_SETTINGS_KEY, 0, NULL, 0,
                        KEY_WRITE, NULL, &k, &disp) != ERROR_SUCCESS) {
        return;
    }
    RegSetValueExA(k, TR_FAST_WIN_VALUE, 0, REG_DWORD, (const BYTE *)&v,
                   sizeof(v));
    RegCloseKey(k);
}

/* What a Windows controller is (item 11), by its PCI class: EHCI, OHCI
 * or UHCI; anything else (xHCI, a class not read) is never watched. */
static int fast_win_ctrl(int c)
{
    int dn = uc[c].Dn;
    const DNODE *n;

    if (uc[c].Ours || dn < 0 || dn >= gw.Count) {
        return TR_WC_OTHER;
    }
    n = &gw.N[dn];
    if (inst_msz_has_class(n->Hw, n->HwBytes, "0C0320") ||
        inst_msz_has_class(n->Compat, n->CompatBytes, "0C0320")) {
        return TR_WC_EHCI;
    }
    if (inst_msz_has_class(n->Hw, n->HwBytes, "0C0310") ||
        inst_msz_has_class(n->Compat, n->CompatBytes, "0C0310") ||
        inst_msz_has_class(n->Hw, n->HwBytes, "0C0300") ||
        inst_msz_has_class(n->Compat, n->CompatBytes, "0C0300")) {
        return TR_WC_USB1;
    }
    return TR_WC_OTHER;
}

/* The fastest this computer's xHCI98 USB 3 ports run (item 10): each
 * xhci98 controller's query, read once a refresh. */
static void fast_top_read(void)
{
    int c;
    DWORD err;

    fastTop = -1;
    for (c = 0; c < ucCount; c++) {
        if (!uc[c].Ours) {
            continue;
        }
        if (uc[c].XqState == 0) {
            uc[c].XqState = hcd_query(c, &uc[c].Xq, &uc[c].X, &err) == 1
                                ? 1 : -1;
        }
        if (uc[c].XqState == 1 && uc[c].X.Version >= XHQ_VERSION_3) {
            fastTop = tr_fast_top_add(fastTop, 1, uc[c].X.Ports,
                                      (unsigned int)uc[c].X.PortCount);
        } else {
            fastTop = tr_fast_top_add(fastTop, 0, NULL, 0);
        }
    }
}

/* A Windows port's BOS through its hub (item 11): the header, then the
 * whole set; tr_bos_top's answer, -1 for any failure. */
static int fast_win_bos(UPORT *p)
{
    unsigned char *b;
    DWORD n;
    unsigned int total;
    int v = -1;

    n = usb_desc(p->Hub, p->Conn.Port, 0x0F, 0, 0, 5, &b, &p->DescBusy);
    if (n >= 5) {
        total = (unsigned int)b[2] | ((unsigned int)b[3] << 8);
        free(b);
        b = NULL;
        if (total >= 5 && total <= 4096) {
            n = usb_desc(p->Hub, p->Conn.Port, 0x0F, 0, 0, total, &b, &p->DescBusy);
            v = tr_bos_top(b, n);
        }
    }
    free(b);
    return v;
}

static void fast_key_of(int k, char *key, size_t cap)
{
    const UCTRL *c = &uc[up[k].Ctrl];

    tr_fast_key(key, cap, c->DrvKey[0] ? c->DrvKey : c->Path, up[k].Path,
                fast_vid(&up[k]), fast_pid(&up[k]));
}

/* A candidate's device_qualifier (section 7.7 item 1): the answer settled
 * for its key, else, when ask is set (the refresh's scan only), asked
 * (tr_qual_put). 1 High Speed capable, 0 not, or not yet known. */
static int fast_qual(int k, int ask)
{
    char key[TR_FAST_KEY];
    unsigned char *b = NULL;
    DWORD n;
    int v;

    fast_key_of(k, key, sizeof(key));
    v = tr_qual_get(&qualCache, key);
    if (v >= 0 || !ask || !tr_qual_room(&qualCache, key)) {
        return v > 0 ? 1 : 0;
    }
    n = usb_desc(up[k].Hub, up[k].Conn.Port, 6, 0, 0, TR_QUAL_BYTES, &b,
                 &up[k].DescBusy);
    v = up[k].DescBusy ? 0 : tr_qual_put(&qualCache, key, b, n);
    free(b);
    return v;
}

/* Port k as tr_fast_check reads it into *in. Only the scan (ask set)
 * sends a device_qualifier or BOS request; the details pane and the list
 * read the answers it settled. */
static void fast_in(int k, TR_FAST_IN *in0, int ask)
{
    UPORT *p = &up[k];
    TR_FAST_IN in;
    int a;

    memset(&in, 0, sizeof(in));
    in.Ours = uc[p->Ctrl].Ours;
    in.Connected = p->HaveConn && p->Conn.Status == TR_CS_CONNECTED;
    in.IsHub = p->Conn.IsHub;
    in.HaveV2 = p->HaveV2;
    in.V2Flags = p->V2Flags;
    in.ExSpeed = p->Conn.Speed;
    in.Root = p->ParentUp < 0;
    in.Top = fastTop;
    in.WinWatch = fastWin;
    in.WinCtrl = fast_win_ctrl(p->Ctrl);
    in.WinBos = -1;
    for (a = p->ParentUp; a >= 0; a = up[a].ParentUp) {
        if (tr_fast_hub_cap(up[a].HaveConn, up[a].HaveV2, up[a].V2Flags)) {
            in.HubSs = 1;
        }
    }
    if (p->ParentUp >= 0) {
        const UPORT *h = &up[p->ParentUp];
        in.HubKnown = h->HaveConn;
        in.HubHaveV2 = h->HaveV2;
        in.HubFlags = h->V2Flags;
        in.HubExSpeed = h->Conn.Speed;
        /* Behind a TT: a hub further up at High Speed or faster, or one
         * not read (record 25 section 7.7 item 1). */
        for (a = h->ParentUp; a >= 0; a = up[a].ParentUp) {
            if (!up[a].HaveConn || up[a].Conn.Speed >= TR_SPEED_HIGH) {
                in.UnderTt = 1;
                break;
            }
        }
    }
    in.BcdUsb = (unsigned int)p->Conn.Dev[2] | ((unsigned int)p->Conn.Dev[3] << 8);
    in.HsQual = tr_fast_wants_qual(&in) ? fast_qual(k, ask) : -1;
    if (!in.Ours && in.Connected && !in.IsHub) {
        /* Every plug present keeps its answer (item 11), asked or not and
         * whether the option is on or off now, so a plug is asked once. */
        char fk[TR_FAST_KEY];
        char key[TR_FAST_KEY];
        int v;
        fast_key_of(k, fk, sizeof(fk));
        tr_wbos_key(key, sizeof(key), fk, p->Conn.Address);
        v = tr_wbos_get(&wbosCache, key);
        if (tr_fast_wants_bos(&in)) {
            if (v == -2 && ask && tr_wbos_room(&wbosCache, key)) {
                v = fast_win_bos(p);
                if (!p->DescBusy) {
                    tr_wbos_put(&wbosCache, key, v);
                }
            }
            in.WinBos = v >= TR_SPEED_SUPER ? v : -1;
        }
    }
    *in0 = in;
}

/* Port k as tr_fast_check reads it; 1 when it counts, with *f. */
static int fast_port(int k, TR_FAST *f, int ask)
{
    TR_FAST_IN in;

    fast_in(k, &in, ask);
    return tr_fast_check(&in, f);
}

static unsigned int fast_vid(const UPORT *p)
{
    return (unsigned int)p->Conn.Dev[8] | ((unsigned int)p->Conn.Dev[9] << 8);
}

static unsigned int fast_pid(const UPORT *p)
{
    return (unsigned int)p->Conn.Dev[10] | ((unsigned int)p->Conn.Dev[11] << 8);
}

/* A device's name, the tree's label and the notice's alike (section 7.7
 * item 4): its devnode's, else its product string (the scan's, or the
 * details pane's), else its VID:PID. */
static void fast_name(int k, char *out, size_t cap)
{
    const UPORT *p = &up[k];
    char label[160];

    label[0] = '\0';
    if (p->Dn >= 0) {
        usb_label(p->Dn, label, sizeof(label));
    }
    tr_fast_name(out, cap, label,
                 p->Prod[0] ? p->Prod : (p->HaveStr[1] ? p->Str[1] : NULL),
                 fast_vid(p), fast_pid(p), label_lead);
}

/* 1 when port k's device is behind a TT: below High Speed, with a hub
 * further up at High Speed or faster or not read. A request it never
 * answers costs the controller there (section 7.7 item 1). */
static int fast_tt(int k)
{
    int a;

    if (up[k].Conn.Speed >= TR_SPEED_HIGH) {
        return 0;
    }
    for (a = up[k].ParentUp; a >= 0; a = up[a].ParentUp) {
        if (!up[a].HaveConn || up[a].Conn.Speed >= TR_SPEED_HIGH) {
            return 1;
        }
    }
    return 0;
}

/* The product strings the last scan read, by key (item 4): one request
 * pair per counted device without a devnode while it stays, kept whether
 * answered or not. */
static char fastProdKey[TR_FAST_MAX][TR_FAST_KEY];
static char fastProd[TR_FAST_MAX][128];
static int fastProdN;

/* Port k's product string into up[k].Prod when it has no devnode for the
 * tree to name it by (its driver still being installed: the driver key the
 * tree matches by is written then) or only a class name of Windows'
 * (tr_name_generic), from the last scan's or asked; kept in nk/np for the
 * next scan. */
static void fast_product(int k, const char *key, char (*nk)[TR_FAST_KEY],
                         char (*np)[128], int *nn)
{
    UPORT *p = &up[k];
    unsigned char *b;
    unsigned int lang = 0x0409;
    unsigned int idx = p->Conn.Dev[15];
    DWORD n;
    int i;

    if (*nn >= TR_FAST_MAX) {
        return;
    }
    for (i = 0; i < fastProdN; i++) {
        if (strcmp(fastProdKey[i], key) == 0) {
            tr_copy(p->Prod, fastProd[i], sizeof(p->Prod));
            break;
        }
    }
    if (i == fastProdN) {
        /* Kept while the key stays even once a devnode names it, so a
         * devnode lost again later does not ask again. */
        char label[160];
        label[0] = '\0';
        if (p->Dn >= 0) {
            usb_label(p->Dn, label, sizeof(label));
        }
        /* Asked only where no specific devnode name serves. */
        if ((p->Dn >= 0 && label[0] != '\0' && !tr_name_generic(label)) ||
            idx == 0 || fast_tt(k)) {
            return;
        }
        n = usb_desc(p->Hub, p->Conn.Port, 3, 0, 0, 255, &b, &p->DescBusy);
        if (n >= 4) {
            lang = (unsigned int)b[2] | ((unsigned int)b[3] << 8);
        }
        free(b);
        n = usb_desc(p->Hub, p->Conn.Port, 3, idx, lang, 255, &b, &p->DescBusy);
        (void)tr_dec_string(b, n, p->Prod, sizeof(p->Prod));
        free(b);
        if (p->DescBusy) {
            return;
        }
    }
    tr_copy(nk[*nn], key, TR_FAST_KEY);
    tr_copy(np[*nn], p->Prod, 128);
    (*nn)++;
}

/* Item 4's hold (task 43.78): a balloon whose first device has no devnode
 * yet (Windows still installing its driver) waits for one, and then
 * FAST_SETTLE_MS from the arrival for its disks and letters, so it names
 * the device as the tree, the list and the tooltip then do; FAST_HOLD_MS
 * at most, then it goes with the name it has. */
#define FAST_SETTLE_MS  3000UL
#define FAST_HOLD_MS    15000UL
static int fastHold;            /* fastText waits for its device's devnode */
static DWORD fastHoldTick;      /* when the hold began                      */
static TR_FAST fastHoldF;       /* fastText's first device, as counted      */
static int fastHoldCount;       /* the new devices fastText counts          */

/* The port fastTextKey names in the model, or -1. */
static int fast_text_port(void)
{
    char key[TR_FAST_KEY];
    int k;

    for (k = 0; k < upCount; k++) {
        if (!up[k].HaveConn || up[k].Conn.Status != TR_CS_CONNECTED) {
            continue;
        }
        fast_key_of(k, key, sizeof(key));
        if (strcmp(key, fastTextKey) == 0) {
            return k;
        }
    }
    return -1;
}

/* fastText from its first device's name in the model as it is now. */
static void fast_text(void)
{
    char name[160];
    int k = fast_text_port();

    if (k < 0) {
        return;                 /* kept as it was */
    }
    fast_name(k, name, sizeof(name));
    tr_fast_balloon(fastText, sizeof(fastText), name, &fastHoldF,
                    fastHoldCount,
                    tr_fast_click_balloon(envNt, envMajor, envMinor));
}

static void fast_announce(void);

/* Each second's tick: the held balloon goes once its device has a
 * devnode and has settled, or the hold is up. */
static void fast_hold_tick(void)
{
    DWORD el;
    int k;

    if (!fastHold) {
        fast_announce();        /* one released while the icon was away */
        return;
    }
    if (!fastPending) {
        fastHold = 0;
        return;
    }
    el = GetTickCount() - fastHoldTick;
    k = fast_text_port();
    if ((k >= 0 && up[k].Dn >= 0 && el >= FAST_SETTLE_MS) ||
        el >= FAST_HOLD_MS) {
        fastHold = 0;
        fast_text();
        fast_announce();
    }
}

/* The owed balloon, once the icon is there and no hold is on. */
static void fast_announce(void)
{
    if (!fastPending || !iconAdded || fastHold) {
        return;
    }
    fastPending = 0;
    if (!fastOn) {
        return;
    }
    tray_balloon_as(TR_FAST_TITLE, fastText, 0, TRAY_BK_FAST);
}

/* Item 9 (task 43.66): what the shell said of the notice's balloon, or the
 * second's tick; a balloon it did not show is sent again, once. */
static int balloonAnswers;      /* the shell has sent a NIN_BALLOON* message */
/* A shell that answers: one heard from in this session, or Vista and
 * later, whose shell was read answering (7, task 43.66) and drops a
 * balloon queued behind its own without a word. */
static int balloon_answers(void)
{
    return balloonAnswers || (envNt && envMajor >= 6);
}

static void fast_balloon_event(int ev)
{
    int answers = balloon_answers();

    if (tr_bsend_step(&fastSend, ev, GetTickCount(), answers)) {
        /* Not while a balloon is held: fastText is the held one's now,
         * and the hold sends it (item 4). */
        if (iconAdded && fastOn && fastCount > 0 && !fastHold) {
            /* The one still queued, if any, taken away first: an empty
             * szInfo with NIF_INFO removes the icon's balloon (the
             * documented way), so the re-send cannot show beside it. */
            tray_balloon_clear();
            (void)tray_balloon_send(TR_FAST_TITLE, fastText, 0, TRAY_BK_FAST);
        } else {
            (void)tr_bsend_step(&fastSend, TR_BE_DROP, GetTickCount(),
                                answers);
        }
    }
}

/* After every model refresh (section 7.7 items 3 and 4): the counted set,
 * the balloon for the devices new to it, and the icon. */
static void fast_scan(void)
{
    char keys[TR_FAST_MAX][TR_FAST_KEY];
    char prodKeys[TR_FAST_MAX][TR_FAST_KEY];
    char prods[TR_FAST_MAX][128];
    int prodN = 0;
    int n = 0;
    int fresh = 0;
    int first = -1;
    TR_FAST firstF;
    int k;

    fastOn = fast_setting();
    fastWin = fastOn && fast_win_setting();
    fast_top_read();
    fastCount = 0;
    memset(&firstF, 0, sizeof(firstF));
    /* The candidates present marked first, so the answers of those gone
     * are dropped before any new one is asked (section 7.7 items 1 and
     * 11). */
    tr_qual_begin(&qualCache);
    tr_wbos_begin(&wbosCache);
    for (k = 0; k < upCount; k++) {
        TR_FAST f;
        (void)fast_port(k, &f, 0);
    }
    tr_qual_end(&qualCache);
    tr_wbos_end(&wbosCache);
    for (k = 0; k < upCount; k++) {
        TR_FAST f;
        char key[TR_FAST_KEY];
        if (!fast_port(k, &f, 1)) {
            continue;
        }
        fastCount++;
        if (n >= TR_FAST_MAX) {
            continue;
        }
        fast_key_of(k, key, sizeof(key));
        fast_product(k, key, prodKeys, prods, &prodN);
        if (tr_fast_new((const char (*)[TR_FAST_KEY])fastKeys, fastKeyN, key)) {
            if (fresh == 0) {
                first = k;
                firstF = f;
            }
            fresh++;
        }
        tr_copy(keys[n], key, TR_FAST_KEY);
        n++;
    }
    memcpy(fastKeys, keys, sizeof(keys));
    fastKeyN = n;
    memcpy(fastProdKey, prodKeys, sizeof(prodKeys));
    memcpy(fastProd, prods, sizeof(prods));
    fastProdN = prodN;
    /* A balloon still owed (item 9), or not yet sent for want of the icon,
     * that names a device gone, or with the notice off, is not sent. */
    if (!fastOn ||
        tr_fast_new((const char (*)[TR_FAST_KEY])fastKeys, fastKeyN,
                    fastTextKey)) {
        fastPending = 0;
        fastHold = 0;
        fast_balloon_event(TR_BE_DROP);
    }
    if (fresh > 0 && first >= 0 && !fastQuiet) {
        if (fastHold && fastPending) {
            /* Held for the first device's devnode: these join it. */
            fastHoldCount += fresh;
        } else {
            fastHoldF = firstF;
            fastHoldCount = fresh;
            fast_key_of(first, fastTextKey, sizeof(fastTextKey));
            fastHold = up[first].Dn < 0;
            fastHoldTick = GetTickCount();
        }
        fast_text();
        fastPending = 1;
    }
    /* The icon follows in refresh_model's tray_red, which reads this set
     * (section 7.2.1 items 2 and 5). */
    fast_announce();
}

/* ---- The USB drive notice (record 25 section 7.8, task 48.17) ------------ */

static TR_STOR_SET storSet;     /* the drives kept (item 7)                 */
static TR_STOR_Q storQ;         /* the notices queued (item 8)              */
static TR_STOR_OBS storObs[TR_STOR_MAX * 2];
static int storFirst = 1;       /* the next scan only records (item 6)      */
static char storCtrlOk[TR_STOR_MAX][TR_FAST_KEY];   /* answered last scan */
static int storCtrlOkN;
static DWORD storScanAt;        /* the last scan's tick                     */
static char storTitle[64];
static char storText[256];      /* the last drive balloon, for its re-send  */
static TR_STOR_GRP storSent;    /* its drives, by key                       */
static int storSentArr;         /* it was the arrivals'                     */
static TR_STOR_POLL storPoll;   /* the last tick's reading (item 3)         */

/* The user's setting (item 1). */
static int stor_setting(void)
{
    DWORD v;
    int have = fast_dword(HKEY_CURRENT_USER, TR_SETTINGS_KEY, TR_STOR_VALUE,
                          &v);

    return tr_stor_on(have, v);
}

static void stor_set(int on)
{
    HKEY k;
    DWORD disp;
    DWORD v = on ? 1UL : 0UL;

    if (RegCreateKeyExA(HKEY_CURRENT_USER, TR_SETTINGS_KEY, 0, NULL, 0,
                        KEY_WRITE, NULL, &k, &disp) != ERROR_SUCCESS) {
        return;
    }
    RegSetValueExA(k, TR_STOR_VALUE, 0, REG_DWORD, (const BYTE *)&v, sizeof(v));
    RegCloseKey(k);
    /* toggled while the Settings window holds the poll: its first tick
     * after the close has no baseline, and refreshes (item 3) */
    storPoll.N = 0;
}

/* Task 50.7, the owner's decision: the tray's hold watch, the
 * user's switch, off unless ticked (tr_hold_watch_on). */
static int hold_watch_setting(void)
{
    DWORD v;
    int have = fast_dword(HKEY_CURRENT_USER, TR_SETTINGS_KEY, TR_HOLD_VALUE,
                          &v);

    return tr_hold_watch_on(have, v);
}

static void hold_watch_set(int on)
{
    HKEY k;
    DWORD disp;
    DWORD v = on ? 1UL : 0UL;

    if (RegCreateKeyExA(HKEY_CURRENT_USER, TR_SETTINGS_KEY, 0, NULL, 0,
                        KEY_WRITE, NULL, &k, &disp) != ERROR_SUCCESS) {
        return;
    }
    RegSetValueExA(k, TR_HOLD_VALUE, 0, REG_DWORD, (const BYTE *)&v,
                   sizeof(v));
    RegCloseKey(k);
}

/* Turned off, or a suspend: nothing kept owed. */
static void stor_drop_all(void)
{
    tr_stor_q_clear(&storQ);
    (void)tr_bsend_step(&storSend, TR_BE_DROP, GetTickCount(), 0);
}

static void stor_clear(void)
{
    storPoll.N = 0;
    storSet.N = 0;
    storCtrlOkN = 0;
    storFirst = 1;
    stor_drop_all();
}

static void stor_ctrl_key(int c, char *out)
{
    tr_copy(out, uc[c].DrvKey[0] ? uc[c].DrvKey : uc[c].Path, TR_FAST_KEY);
}

/* Controller c's query answered in this refresh (fast_top_read asked it). */
static int stor_ctrl_ok(int c)
{
    return uc[c].Ours && uc[c].XqState == 1;
}

static int stor_find_ctrl(const char *key)
{
    char k[TR_FAST_KEY];
    int c;

    for (c = 0; c < ucCount; c++) {
        stor_ctrl_key(c, k);
        if (strcmp(k, key) == 0) {
            return c;
        }
    }
    return -1;
}

static int stor_find_port(int c, const char *path)
{
    int k;

    for (k = 0; k < upCount; k++) {
        if (up[k].Ctrl == c && strcmp(up[k].Path, path) == 0) {
            return k;
        }
    }
    return -1;
}

/* Item 2: 1 a drive (with its record's Slot ID, 0 for the version 1
 * answer's class-08 case), 0 not one, or no record yet. */
static int stor_record(int k, TR_U32 *slot)
{
    TR_XPORT r;
    int v = uport_xport(&up[k], &r);

    *slot = 0;
    if (v == 1) {
        *slot = r.Slot;
        return 1;
    }
    if (v < 0 && up[k].Conn.Dev[4] == 0x08) {
        return 1;
    }
    return 0;
}

/* Port k counts (item 2), its controller answering. */
static int stor_port(int k, TR_U32 *slot)
{
    const UPORT *p = &up[k];

    if (!stor_ctrl_ok(p->Ctrl) || !p->HaveConn ||
        p->Conn.Status != TR_CS_CONNECTED || p->Conn.IsHub) {
        return 0;
    }
    return stor_record(k, slot);
}

/* The port whose drive has this key in the model, or -1. */
static int stor_port_of_key(const char *key)
{
    char ck[TR_FAST_KEY];
    char k2[TR_FAST_KEY];
    TR_U32 slot;
    int k;

    for (k = 0; k < upCount; k++) {
        if (!stor_port(k, &slot)) {
            continue;
        }
        stor_ctrl_key(up[k].Ctrl, ck);
        tr_stor_key(k2, sizeof(k2), ck, up[k].Path, fast_vid(&up[k]),
                    fast_pid(&up[k]), slot);
        if (strcmp(k2, key) == 0) {
            return k;
        }
    }
    return -1;
}

/* Item 5: 1 gone, 0 unknown, for a kept drive not counted in this refresh. */
static int stor_gone(const TR_STOR_ENT *e)
{
    char path[TR_STOR_PATH];
    char *dot;
    const UPORT *p;
    TR_U32 slot;
    int c = stor_find_ctrl(e->Ctrl);
    int k;

    if (c < 0 || !stor_ctrl_ok(c)) {
        return 0;
    }
    k = stor_find_port(c, e->Path);
    if (k >= 0) {
        p = &up[k];
        if (!p->HaveConn) {
            return 0;
        }
        if (p->Conn.Status != TR_CS_CONNECTED || p->Conn.IsHub ||
            fast_vid(p) != e->Vid || fast_pid(p) != e->Pid) {
            return 1;
        }
        if (stor_record(k, &slot) == 1) {
            return slot != e->Slot;
        }
        return 0;               /* the same device, no record (yet) */
    }
    tr_copy(path, e->Path, sizeof(path));
    while ((dot = strrchr(path, '.')) != NULL) {
        *dot = '\0';
        k = stor_find_port(c, path);
        if (k < 0) {
            continue;
        }
        p = &up[k];
        if (!p->HaveConn) {
            return 0;
        }
        return p->Conn.Status != TR_CS_CONNECTED || !p->Conn.IsHub;
    }
    return 0;
}

/* Port k's name for the notice (item 9), its product string asked once
 * per key where the devnode gives no specific name. */
static void stor_name(int k, TR_STOR_OBS *o)
{
    UPORT *p = &up[k];
    char label[160];
    const char *prod = NULL;
    int i;

    label[0] = '\0';
    if (p->Dn >= 0) {
        usb_label(p->Dn, label, sizeof(label));
    }
    for (i = 0; i < storSet.N; i++) {
        if (strcmp(storSet.E[i].Key, o->Key) == 0 && storSet.E[i].Asked) {
            o->Asked = 1;
            tr_copy(o->Prod, storSet.E[i].Prod, sizeof(o->Prod));
            break;
        }
    }
    if (p->Prod[0] != '\0') {
        prod = p->Prod;
    } else if (p->HaveStr[1]) {
        prod = p->Str[1];
    } else if (o->Asked) {
        prod = o->Prod;
    } else if ((label[0] == '\0' || tr_name_generic(label)) &&
               p->Conn.Dev[15] != 0 && !fast_tt(k)) {
        /* string 0 for the first language, then iProduct, as section 7.7
         * item 4's request */
        unsigned char *b = NULL;
        unsigned int lang = 0x0409;
        DWORD n = usb_desc(p->Hub, p->Conn.Port, 3, 0, 0, 255, &b, &p->DescBusy);

        if (n >= 4) {
            lang = (unsigned int)b[2] | ((unsigned int)b[3] << 8);
        }
        free(b);
        b = NULL;
        n = usb_desc(p->Hub, p->Conn.Port, 3, p->Conn.Dev[15], lang, 255, &b, &p->DescBusy);
        (void)tr_dec_string(b, n, o->Prod, sizeof(o->Prod));
        free(b);
        o->Asked = !p->DescBusy;
        prod = o->Prod;
    }
    o->Rank = tr_stor_name(o->Name, sizeof(o->Name), label, prod, o->Vid,
                           o->Pid);
}

static void stor_try_send(void);

/* At the end of every model refresh (item 3). */
static void stor_scan(void)
{
    static char quiet[TR_STOR_MAX][TR_FAST_KEY];
    static char okNow[TR_STOR_MAX][TR_FAST_KEY];
    static int gone[TR_STOR_MAX];
    DWORD now = GetTickCount();
    int quietAll;
    int nq = 0;
    int nOk = 0;
    int n = 0;
    int c;
    int i;
    int k;

    if (hTray == NULL) {
        return;
    }
    if (!stor_setting()) {
        if (storSet.N > 0 || !storFirst || storQ.Rm.N > 0 || storQ.Arr.N > 0) {
            stor_clear();
        }
        return;
    }
    if (storResumeQuiet && now - storResumeTick >= TR_STOR_RESUME_MS) {
        storResumeQuiet = 0;
    }
    quietAll = storFirst || storSuspended || storResumeQuiet;
    for (c = 0; c < ucCount && nOk < TR_STOR_MAX; c++) {
        if (!stor_ctrl_ok(c)) {
            continue;
        }
        stor_ctrl_key(c, okNow[nOk]);
        for (i = 0; i < storCtrlOkN; i++) {
            if (strcmp(storCtrlOk[i], okNow[nOk]) == 0) {
                break;
            }
        }
        if (i == storCtrlOkN && nq < TR_STOR_MAX) {
            /* answering again (or first seen): taken silently */
            tr_copy(quiet[nq], okNow[nOk], TR_FAST_KEY);
            tr_stor_q_drop_ctrl(&storQ, okNow[nOk]);
            /* an arrival balloon of its drives is not sent again */
            for (i = 0; storSentArr && i < storSent.Kept; i++) {
                if (strcmp(storSent.Ctrl[i], okNow[nOk]) == 0) {
                    (void)tr_bsend_step(&storSend, TR_BE_DROP, now, 0);
                    break;
                }
            }
            nq++;
        }
        nOk++;
    }
    for (k = 0; k < upCount && n < (int)(sizeof(storObs) / sizeof(storObs[0]));
         k++) {
        TR_STOR_OBS *o = &storObs[n];
        TR_U32 slot;

        if (!stor_port(k, &slot)) {
            continue;
        }
        memset(o, 0, sizeof(*o));
        stor_ctrl_key(up[k].Ctrl, o->Ctrl);
        tr_copy(o->Path, up[k].Path, sizeof(o->Path));
        o->Vid = fast_vid(&up[k]);
        o->Pid = fast_pid(&up[k]);
        o->Slot = slot;
        tr_stor_key(o->Key, sizeof(o->Key), o->Ctrl, o->Path, o->Vid, o->Pid,
                    slot);
        stor_name(k, o);
        n++;
    }
    for (i = 0; i < storSet.N; i++) {
        gone[i] = stor_gone(&storSet.E[i]);
    }
    (void)tr_stor_step(&storSet, gone, storObs, n,
                       (const char (*)[TR_FAST_KEY])quiet, nq, quietAll,
                       &storQ, now);
    memcpy(storCtrlOk, okNow, sizeof(okNow));
    storCtrlOkN = nOk;
    storFirst = 0;
    /* Sent from the tick, never from inside the refresh that is still
     * building the model (stor_try_send may refresh). */
    storScanAt = GetTickCount();
}

/* Item 3's trigger where Windows gives none: each second, while the notice
 * is on, each xhci98 controller's query header alone (no device request);
 * a storage part whose size changed asks for a refresh, as a devnode change
 * does. 98 SE broadcasts no devnode change for a device with no driver (a
 * stick's plug only once the Add New Hardware wizard is dismissed, its
 * unplug not at all), which is the notice's main case. */
static void stor_poll(void)
{
    static TR_STOR_POLL now;
    int c;

    if (setOpen || rstBusy) {
        /* The baseline kept: the first tick after it compares; and no
         * handle on a controller during a restart's settle (task 50.32). */
        return;
    }
    if (hTray == NULL || !stor_setting()) {
        storPoll.N = 0;
        return;
    }
    now.N = 0;
    for (c = 0; c < ucCount && now.N < TR_STOR_MAX; c++) {
        unsigned char b[XHQ_HDR_BYTES];
        DWORD got = 0;
        HANDLE h;

        if (!uc[c].Ours) {
            continue;
        }
        stor_ctrl_key(c, now.Key[now.N]);
        now.Bytes[now.N] = TR_STOR_POLL_NONE;
        h = open_device(uc[c].Path);
        if (h != INVALID_HANDLE_VALUE) {
            memset(b, 0, sizeof(b));
            if (DeviceIoControl(h, XHQ_IOCTL, NULL, 0, b, sizeof(b), &got,
                                NULL) && got >= XHQ_HDR_BYTES_V2) {
                now.Bytes[now.N] = inst_get32(b, XHQ_O_XPORT_BYTES);
            }
            CloseHandle(h);
        }
        now.N++;
    }
    if (tr_stor_poll_step(&storPoll, &now)) {
        SetTimer(hTray, TIMER_CHANGE, 500, NULL);
    }
}

/* Every queued arrival has its devnode in the model (item 8's hold). */
static int stor_named(void)
{
    int i;
    int k;

    for (i = 0; i < storQ.Arr.Kept; i++) {
        k = stor_port_of_key(storQ.Arr.Key[i]);
        if (k < 0 || up[k].Dn < 0) {
            return 0;
        }
    }
    return 1;
}

static int stor_due(void)
{
    TR_STOR_GATE g;

    memset(&g, 0, sizeof(g));
    g.Now = GetTickCount();
    g.Ready = iconAdded && hTray != NULL && stor_setting();
    g.Quiet = storSuspended ||
              (storResumeQuiet && g.Now - storResumeTick < TR_STOR_RESUME_MS);
    g.HaveOther = storHaveOther;
    g.OtherAt = storOtherAt;
    g.FastOwed = fastPending || fastHold;
    g.FastWatch = fastSend.State != TR_BS_IDLE;
    g.FastAt = fastSentAt;
    g.ArrNamed = stor_named();
    return tr_stor_due(&storQ, &g);
}

/* A queued group sent when it is due (item 8): the removals first; the
 * arrivals after the model is read again, their names the set's. */
static void stor_try_send(void)
{
    static TR_STOR_GRP arr;
    TR_STOR_GRP *grp;
    int due = stor_due();
    int i;
    int j;

    if (due == TR_SQ_NONE) {
        return;
    }
    if (due == TR_SQ_ARR) {
        if (setOpen) {
            return;             /* sent after the Settings window closes */
        }
        if (GetTickCount() - storScanAt > 500UL) {
            refresh_window();
            due = stor_due();
            if (due != TR_SQ_ARR) {
                return;
            }
        }
        /* Only the arrivals counted in the model now go, named as the
         * set has them; one whose controller stopped answering stays
         * queued, unknown, and is dropped silently if it answers again
         * (item 6). */
        grp = &arr;
        memset(grp, 0, sizeof(*grp));
        for (i = storQ.Arr.Kept - 1; i >= 0; i--) {
            if (stor_port_of_key(storQ.Arr.Key[i]) < 0) {
                continue;
            }
            for (j = 0; j < storSet.N; j++) {
                if (strcmp(storSet.E[j].Key, storQ.Arr.Key[i]) == 0) {
                    tr_copy(storQ.Arr.Name[i], storSet.E[j].Name,
                            TR_STOR_NAME);
                    break;
                }
            }
            tr_copy(grp->Key[grp->Kept], storQ.Arr.Key[i], TR_FAST_KEY);
            tr_copy(grp->Ctrl[grp->Kept], storQ.Arr.Ctrl[i], TR_FAST_KEY);
            tr_copy(grp->Name[grp->Kept], storQ.Arr.Name[i], TR_STOR_NAME);
            grp->Kept++;
            grp->N++;
            tr_stor_grp_del(&storQ.Arr, i);
        }
        if (storQ.Arr.Kept == 0) {
            storQ.Arr.N = 0;    /* those past the kept are not placed */
        }
        if (grp->N == 0) {
            /* every one unknown: asked again after another hold, not at
             * every tick */
            storQ.Arr.First = GetTickCount();
            return;
        }
        /* the queue's order, oldest first, for the names shown */
        for (i = 0, j = grp->Kept - 1; i < j; i++, j--) {
            char t[TR_STOR_NAME];
            tr_copy(t, grp->Name[i], TR_STOR_NAME);
            tr_copy(grp->Name[i], grp->Name[j], TR_STOR_NAME);
            tr_copy(grp->Name[j], t, TR_STOR_NAME);
        }
    } else {
        grp = &storQ.Rm;
    }
    tr_stor_text(storTitle, sizeof(storTitle), storText, sizeof(storText),
                 grp, due == TR_SQ_RM, label_lead);
    storSent = *grp;
    storSentArr = due == TR_SQ_ARR;
    grp->N = 0;
    grp->Kept = 0;
    tray_balloon_as(storTitle, storText, 0, TRAY_BK_DRIVE);
}

/* The drive balloon's re-send (item 10), by section 7.7 item 9's rule. */
/* An arrival balloon is sent again only while each of its drives is
 * counted in the model: one gone or unknown is not announced again. */
static int stor_sent_present(void)
{
    int i;

    for (i = 0; storSentArr && i < storSent.Kept; i++) {
        if (stor_port_of_key(storSent.Key[i]) < 0) {
            return 0;
        }
    }
    return 1;
}

static int stor_answers(void)
{
    return tr_stor_answers(balloonAnswers, envNt, envMajor, envMinor);
}

/* Task 50.7: the hold notice's watch at one event; a re-send it says is due
 * is owed, and made at the next watch's results on a fresh reading
 * (hold_done), never on the reading of the first send. */
static void hold_balloon_event(int ev)
{
    if (tr_bsend_step(&holdSend, ev, GetTickCount(), stor_answers())) {
        holdOwed = 1;
        holdOwedAt = GetTickCount();
    }
}

/* While the Settings window holds the model a tick waits (item 10): an
 * arrival's drives are counted again in the model its close reads. */
static void stor_balloon_event(int ev)
{
    if (tr_stor_resend_due(&storSend, ev, GetTickCount(), stor_answers(),
                           setOpen)) {
        if (iconAdded && stor_setting() && !storSuspended &&
            storText[0] != '\0' && stor_sent_present()) {
            tray_balloon_clear();
            (void)tray_balloon_send(storTitle, storText, 0, TRAY_BK_DRIVE);
        } else {
            (void)tr_bsend_step(&storSend, TR_BE_DROP, GetTickCount(),
                                stor_answers());
        }
    }
}

/* The list of section 7.7 item 6 into t, an entry whole or not at all,
 * with room kept for the closing line; returns the devices left out. */
static int fast_list(TR_TEXT *t)
{
    int k;
    int shown = 0;
    int left = 0;
    size_t cap = t->Cap;

    t->Cap = cap > 256 ? cap - 256 : cap;
    for (k = 0; k < upCount; k++) {
        TR_FAST f;
        char name[160];
        char port[TR_NAME_CHARS + 96];
        char hub[200];
        const UCTRL *c;
        size_t mark;
        if (!fast_port(k, &f, 0)) {
            continue;
        }
        if (left > 0) {
            left++;
            continue;
        }
        mark = t->Len;
        c = &uc[up[k].Ctrl];
        fast_name(k, name, sizeof(name));
        tr_sprintf(port, sizeof(port), "Port %s of %s", up[k].Path,
                   c->Dn >= 0 ? dn_name(&gw.N[c->Dn]) : "a USB host controller");
        if (up[k].ParentUp >= 0) {
            fast_name(up[k].ParentUp, hub, sizeof(hub));
        }
        if (shown > 0) {
            tr_put(t, "\n");
        }
        tr_fast_entry(t, name, fast_vid(&up[k]), fast_pid(&up[k]), port,
                      up[k].ParentUp >= 0 ? hub : NULL, &f, label_lead);
        if (t->Overflow) {
            t->Len = mark;
            t->Buf[mark] = '\0';
            t->Overflow = 0;
            left = 1;
            continue;
        }
        shown++;
    }
    t->Cap = cap;
    if (shown == 0 && left == 0) {
        tr_put(t, "Every USB device runs at the speed it declares.\n");
    }
    return left;
}

static void fast_layout(HWND w)
{
    RECT r;
    const int m = 8;
    const int bw = 88;
    const int bh = 26;

    GetClientRect(w, &r);
    MoveWindow(hFastEdit, m, m, r.right - 2 * m,
               r.bottom - 3 * m - bh > 0 ? r.bottom - 3 * m - bh : 0, TRUE);
    MoveWindow(hFastOk, r.right - m - bw, r.bottom - m - bh, bw, bh, TRUE);
}

static LRESULT CALLBACK fast_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_SIZE:
        fast_layout(w);
        return 0;
    case WM_SETFOCUS:
        SetFocus(hFastOk);
        return 0;
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL) {
            DestroyWindow(w);
            return 0;
        }
        break;
    case WM_DESTROY:
        hFastWnd = NULL;
        hFastEdit = NULL;
        hFastOk = NULL;
        return 0;
    }
    return DefWindowProcA(w, msg, wp, lp);
}

/* The window's size: 80 columns of the fixed font, two thirds of the work
 * area's height, neither past the work area. */
static void fast_size(int *cx, int *cy)
{
    RECT wa;
    HDC dc;
    TEXTMETRICA tm;
    int col = 8;

    dc = GetDC(NULL);
    if (dc != NULL) {
        HGDIOBJ old = SelectObject(dc, hFixed != NULL
                                           ? (HGDIOBJ)hFixed
                                           : GetStockObject(ANSI_FIXED_FONT));
        if (GetTextMetricsA(dc, &tm) && tm.tmAveCharWidth > 0) {
            col = tm.tmAveCharWidth;
        }
        SelectObject(dc, old);
        ReleaseDC(NULL, dc);
    }
    *cx = 80 * col + GetSystemMetrics(SM_CXVSCROLL) + 16 +
          2 * GetSystemMetrics(SM_CXSIZEFRAME) + 8;
    *cy = 400;
    if (SystemParametersInfoA(SPI_GETWORKAREA, 0, &wa, 0)) {
        *cy = (wa.bottom - wa.top) * 2 / 3;
        if (*cx > wa.right - wa.left) {
            *cx = wa.right - wa.left;
        }
    }
}

/* The window of section 7.7 item 6: the list in a text box that scrolls,
 * built in a buffer that grows until it fits (60 KiB at most on 98 SE and
 * ME, whose edit control holds 64 KiB; 1 MiB elsewhere). */
static void fast_box(HWND owner)
{
    char *buf = NULL;
    TR_TEXT t;
    size_t cap;
    size_t most = envNt ? 1048576UL : 61440UL;
    int left = 0;
    int cx;
    int cy;

    for (cap = 16384;; cap *= 2) {
        if (cap > most) {
            cap = most;
        }
        buf = (char *)malloc(cap);
        if (buf == NULL) {
            MessageBoxA(owner, "There is not enough memory to list the devices.",
                        TR_FAST_TITLE, MB_OK | MB_ICONWARNING | MB_SETFOREGROUND);
            return;
        }
        tr_text_init(&t, buf, cap);
        left = fast_list(&t);
        if (left == 0 || cap >= most) {
            break;
        }
        free(buf);
    }
    if (left > 0) {
        tr_printf(&t, "\n%d more device%s not listed.\n", left,
                  left == 1 ? " is" : "s are");
    }
    if (hFastWnd == NULL) {
        fast_size(&cx, &cy);
        hFastWnd = CreateWindowExA(0, "RdcuTrFast", TR_FAST_TITLE,
                                   WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                   CW_USEDEFAULT, CW_USEDEFAULT, cx, cy, owner,
                                   NULL, hInst, NULL);
        if (hFastWnd == NULL) {
            free(buf);
            return;
        }
        hFastEdit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "",
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                                        WS_VSCROLL | WS_HSCROLL | ES_MULTILINE |
                                        ES_READONLY | ES_AUTOVSCROLL |
                                        ES_AUTOHSCROLL,
                                    0, 0, 10, 10, hFastWnd, (HMENU)3, hInst,
                                    NULL);
        hFastOk = CreateWindowExA(0, "BUTTON", "Close",
                                  WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                                      BS_DEFPUSHBUTTON,
                                  0, 0, 10, 10, hFastWnd, (HMENU)IDOK, hInst,
                                  NULL);
        if (hFastEdit == NULL || hFastOk == NULL) {
            DestroyWindow(hFastWnd);
            free(buf);
            return;
        }
        SendMessageA(hFastEdit, WM_SETFONT,
                     (WPARAM)(hFixed != NULL ? (HGDIOBJ)hFixed
                                             : GetStockObject(ANSI_FIXED_FONT)),
                     0);
        SendMessageA(hFastEdit, EM_LIMITTEXT, 0, 0);
        SendMessageA(hFastOk, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT),
                     0);
        fast_layout(hFastWnd);
    }
    SetWindowTextA(hFastEdit, buf);
    free(buf);
    ShowWindow(hFastWnd, IsIconic(hFastWnd) ? SW_RESTORE : SW_SHOWNORMAL);
    SetForegroundWindow(hFastWnd);
    SetFocus(hFastOk);
}

/* The item in a menu, checked as the setting in force. */
static void fast_item(HMENU m, int append)
{
    UINT flags = MF_STRING | (fast_setting() ? MF_CHECKED : MF_UNCHECKED);
    const char *text = "Warn when a device can run &faster";

    if (append) {
        AppendMenuA(m, flags, IDM_FAST, text);
    } else {
        ModifyMenuA(m, IDM_FAST, MF_BYCOMMAND | flags, IDM_FAST, text);
    }
}

/* Item 11's option, under the notice's item; greyed while the notice is
 * off, which turns it off too. */
static void fast_win_item(HMENU m, int append)
{
    UINT flags = MF_STRING | (fast_win_setting() ? MF_CHECKED : MF_UNCHECKED) |
                 (fast_setting() ? MF_ENABLED : MF_GRAYED);
    const char *text = "Watch Windows' own USB &ports too";

    if (append) {
        AppendMenuA(m, flags, IDM_FAST_WIN, text);
    } else {
        ModifyMenuA(m, IDM_FAST_WIN, MF_BYCOMMAND | flags, IDM_FAST_WIN, text);
    }
}

/* Item 11's option turned over: a refresh, so the ports are read at once
 * (or let go). */
static void fast_win_toggle(void)
{
    fast_win_set(!fast_win_setting());
    refresh_window();
}

/* The Settings window's own tab (owner): the options the icon's
 * menu had, each saved and in force at the click, as the menus' items are;
 * a notice option's scan waits for the window to close (its model is held
 * while it is open). */
static void set_tool_fill(HWND dlg)
{
    int machine = login_machine();

    CheckDlgButton(dlg, IDC_S_LOGIN, login_on() ? BST_CHECKED : BST_UNCHECKED);
    SetDlgItemTextA(dlg, IDC_S_LOGIN, machine ? "Start at log&in"
                    : "Start at login (off for this computer)");
    EnableWindow(GetDlgItem(dlg, IDC_S_LOGIN), machine);
    CheckDlgButton(dlg, IDC_S_WARN, warn_on() ? BST_CHECKED : BST_UNCHECKED);
    ShowWindow(GetDlgItem(dlg, IDC_S_WARN), envNt ? SW_SHOW : SW_HIDE);
    CheckDlgButton(dlg, IDC_S_FAST, fast_setting() ? BST_CHECKED
                                                   : BST_UNCHECKED);
    CheckDlgButton(dlg, IDC_S_FASTWIN, fast_win_setting() ? BST_CHECKED
                                                          : BST_UNCHECKED);
    EnableWindow(GetDlgItem(dlg, IDC_S_FASTWIN), fast_setting());
    CheckDlgButton(dlg, IDC_S_STOR, stor_setting() ? BST_CHECKED
                                                   : BST_UNCHECKED);
    CheckDlgButton(dlg, IDC_S_HOLD, hold_watch_setting() ? BST_CHECKED
                                                         : BST_UNCHECKED);
}

static void set_tool_option(HWND dlg, int id)
{
    int on = IsDlgButtonChecked(dlg, id) == BST_CHECKED;

    if (id == IDC_S_LOGIN && on != login_on()) {
        login_set(on);
    } else if (id == IDC_S_WARN && on != warn_on()) {
        warn_set(on);
    } else if (id == IDC_S_FAST && on != fast_setting()) {
        fast_set(on);
        fastOn = fast_setting();
        fastPending = 0;
        fast_balloon_event(TR_BE_DROP);
        setToolRefresh = 1;
        if (hTray != NULL) {
            tray_red();
        }
    } else if (id == IDC_S_FASTWIN && on != fast_win_setting()) {
        fast_win_set(on);
        setToolRefresh = 1;
    } else if (id == IDC_S_STOR && on != stor_setting()) {
        /* On: the next scan only records the drives there (record 25
         * section 7.8 item 6); off: nothing kept or owed. */
        stor_set(on);
        stor_clear();
        setToolRefresh = 1;
    } else if (id == IDC_S_HOLD && on != hold_watch_setting()) {
        /* Off: nothing read, kept or owed from now on; on: the next watch
         * reads, and a hold already there is announced once. */
        hold_watch_set(on);
        hold_notice_off();
    }
    set_tool_fill(dlg);
}

/* The menu item chosen: the user's value turned over, the icon at once. */
static void fast_toggle(void)
{
    fast_set(!fast_setting());
    fastOn = fast_setting();
    fastPending = 0;
    fast_balloon_event(TR_BE_DROP);
    if (fastOn && fast_win_setting()) {
        /* Item 11's ports are read only by a scan: one now, with no
         * balloon, as turning the notice on gives none (item 7). Nothing
         * is owed by then, so the scan's announcement sends nothing. */
        fastQuiet = 1;
        refresh_window();
        fastQuiet = 0;
    }
    if (hTray != NULL) {
        tray_red();             /* the icon at once (section 7.2.1 item 2) */
    }
}

/* ======================================================================== */
/* The window (record 25 section 3)                                          */
/* ======================================================================== */

static int tree_selected(void)
{
#ifdef RDCU_TREE_EARLY
    int row;
    if (hTree == NULL) {
        return -1;
    }
    row = (int)SendMessageA(hTree, LB_GETCURSEL, 0, 0);
    return row >= 0 && row < earlyRowCount ? earlyRows[row].Node : -1;
#else
    HTREEITEM it;
    TVITEMA tvi;

    if (hTree == NULL) {
        return -1;
    }
    it = TreeView_GetSelection(hTree);
    if (it == NULL) {
        return -1;
    }
    memset(&tvi, 0, sizeof(tvi));
    tvi.mask = TVIF_PARAM;
    tvi.hItem = it;
    if (!TreeView_GetItem(hTree, &tvi) || (int)tvi.lParam < 0 ||
        (int)tvi.lParam >= tnCount) {
        return -1;
    }
    return (int)tvi.lParam;
#endif
}

/* The unit or the USB device (section 6.5) a tree node stops, or -1. */
static int unit_of_node(int i)
{
    const TNODE *n;

    if (i < 0) {
        return -1;
    }
    n = &tn[i];
    if (n->Dn >= 0 &&
        (n->Kind == K_DEV || n->Kind == K_UPORT || n->Kind == K_CTRL)) {
        int d = n->Dn;

        /* A listed USB device stops by itself, even behind a dock. */
        return tr_eject_target(d, usb_port_device(d), usb_listed(d),
                               gw.N[d].UsbOf, gw.N[d].UnitOf);
    }
    if (n->Kind == K_ROUTER || n->Kind == K_TUNNEL) {
        const unsigned char *e = router_entry(n->A, n->B);
        TR_U32 bdf;
        int k;
        int found = -1;
        if (e == NULL) {
            return -1;
        }
        bdf = inst_get32(e, CM_ST_E_BRIDGE);
        for (k = 0; k < gw.Count; k++) {
            if (gw.N[k].PortNhi == n->A && port_bdf(&gw, nhi, k) == bdf) {
                int c;
                for (c = k + 1; c < gw.Count; c++) {
                    if (gw.N[c].Parent == k && gw.N[c].UnitOf == c) {
                        if (found >= 0) {
                            return -1;
                        }
                        found = c;
                    }
                }
            }
        }
        return found;
    }
    return -1;
}

static void show_details(void)
{
    TR_TEXT t;
    int i = tree_selected();

    if (usbJob != NULL) {
        return;
    }
    tr_text_init(&t, detail, sizeof(detail));
    if (i >= 0) {
        details_of(&t, i, (viewFlags & TR_V_DESC) ? 1 : 0);
        tr_text_mark_cut(&t);
    }
    tr_text_init(&t, detailFit, sizeof(detailFit));
    tr_fit_text(&t, detail, TR_TEXT_COLS);
    tr_text_mark_cut(&t);
    SetWindowTextA(hEdit, detailFit);
}

static void status_text(const char *text)
{
    if (hStatus != NULL) {
#ifdef RDCU_TREE_EARLY
        if (statusStatic) {
            SetWindowTextA(hStatus, text);
            return;
        }
#endif
        SendMessageA(hStatus, SB_SETTEXTA, 0, (LPARAM)text);
    }
}

static void update_status(void)
{
    char text[192];

    if (usbJob != NULL) {
        status_text("Stopping the USB device...");
        return;
    }
    tr_sprintf(text, sizeof(text), "%d USB device%s, %d Thunderbolt/USB4 device%s%s%s",
               usbDevices, tr_plural(usbDevices), tbDevices, tr_plural(tbDevices),
               viewStale ? " - changed, press F5" : "",
               verWarn ? " - restart Windows to finish the driver update" : "");
    status_text(text);
}

/* The keys of the expanded nodes and the selection, kept across a
 * rebuild (record 25 section 3.4). */
static char *keepKeys;
static size_t keepLen;
static char keepSel[280];

static void keep_state(void)
{
    int i;
    int sel = tree_selected();
    size_t need = 1;

    free(keepKeys);
    keepKeys = NULL;
    keepLen = 0;
    keepSel[0] = '\0';
    if (sel >= 0) {
        tr_copy(keepSel, tn[sel].Key, sizeof(keepSel));
    }
    for (i = 0; i < tnCount; i++) {
        need += strlen(tn[i].Key) + 1;
    }
    keepKeys = (char *)malloc(need);
    if (keepKeys == NULL) {
        return;
    }
    for (i = 0; i < tnCount; i++) {
#ifdef RDCU_TREE_EARLY
        if (earlyNodes[i].Expanded && earlyNodes[i].FirstChild >= 0) {
#else
        TVITEMA tvi;
        memset(&tvi, 0, sizeof(tvi));
        tvi.mask = TVIF_STATE;
        tvi.hItem = tn[i].Item;
        tvi.stateMask = TVIS_EXPANDED;
        if (tn[i].Item != NULL && TreeView_GetItem(hTree, &tvi) &&
            (tvi.state & TVIS_EXPANDED)) {
#endif
            size_t l = strlen(tn[i].Key);
            memcpy(keepKeys + keepLen, tn[i].Key, l + 1);
            keepLen += l + 1;
        }
    }
}

static int was_expanded(const char *key)
{
    size_t o = 0;

    while (keepKeys != NULL && o < keepLen) {
        if (strcmp(keepKeys + o, key) == 0) {
            return 1;
        }
        o += strlen(keepKeys + o) + 1;
    }
    return 0;
}

#ifdef RDCU_TREE_EARLY
static void early_fill_rows(int selected)
{
    char line[sizeof(tn[0].Label) + 83];
    int i;
    int top = (int)SendMessageA(hTree, LB_GETTOPINDEX, 0, 0);
    int extent = 0;
    HDC dc = GetDC(hTree);
    HGDIOBJ old = dc != NULL ? SelectObject(dc, hFixed) : NULL;

    earlyRowCount = tr_tree_rows(earlyNodes, tnCount, earlyRows);
    SendMessageA(hTree, WM_SETREDRAW, FALSE, 0);
    SendMessageA(hTree, LB_RESETCONTENT, 0, 0);
    for (i = 0; i < earlyRowCount; i++) {
        const TR_TREE_ROW *row = &earlyRows[i];
        int indent = row->Depth > 40 ? 80 : row->Depth * 2;
        SIZE size;

        memset(line, ' ', indent);
        line[indent] = row->Mark;
        line[indent + 1] = ' ';
        tr_copy(line + indent + 2, tn[row->Node].Label,
                sizeof(line) - indent - 2);
        if (SendMessageA(hTree, LB_ADDSTRING, 0, (LPARAM)line) < 0) {
            break;
        }
        if (dc != NULL &&
            GetTextExtentPoint32A(dc, line, (int)strlen(line), &size) &&
            size.cx > extent) {
            extent = size.cx;
        }
    }
    if (dc != NULL) {
        if (old != NULL) {
            SelectObject(dc, old);
        }
        ReleaseDC(hTree, dc);
    }
    earlyRowCount = i;
    SendMessageA(hTree, LB_SETHORIZONTALEXTENT, extent + 8, 0);
    if (top >= 0 && top < earlyRowCount) {
        SendMessageA(hTree, LB_SETTOPINDEX, top, 0);
    }
    SendMessageA(hTree, LB_SETCURSEL,
                 tr_tree_row_for_node(earlyRows, earlyRowCount, selected), 0);
    SendMessageA(hTree, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(hTree, NULL, TRUE);
    show_details();
}
#endif

/* Select item and scroll it into view, then back to the left edge
 * (TRSCROLL.1): the tree-view scrolls sideways to show a deep item's text,
 * which leaves the start of every node name cut off. SB_LEFT is a plain
 * WM_HSCROLL, the same on 98 SE's comctl32 4.72 and on NT. */
static void tree_select_shown(int node)
{
#ifdef RDCU_TREE_EARLY
    tr_tree_reveal(earlyNodes, node);
    early_fill_rows(node);
#else
    HTREEITEM item = tn[node].Item;
    TreeView_SelectItem(hTree, item);
    TreeView_EnsureVisible(hTree, item);
    SendMessageA(hTree, WM_HSCROLL, SB_LEFT, 0);
#endif
}

static void fill_tree(void)
{
    int i;
#ifdef RDCU_TREE_EARLY
    for (i = 0; i < tnCount; i++) {
        earlyNodes[i].Key = tn[i].Key;
        earlyNodes[i].Parent = tn[i].Parent;
        earlyNodes[i].Expanded = firstBuild || was_expanded(tn[i].Key);
    }
    firstBuild = 0;
    tree_select_shown(tr_tree_restore(earlyNodes, tnCount, keepSel));
#else
    int select = -1;

    SendMessageA(hTree, WM_SETREDRAW, FALSE, 0);
    TreeView_DeleteAllItems(hTree);
    for (i = 0; i < tnCount; i++) {
        TVINSERTSTRUCTA ins;
        memset(&ins, 0, sizeof(ins));
        ins.hParent = tn[i].Parent >= 0 ? tn[tn[i].Parent].Item : TVI_ROOT;
        ins.hInsertAfter = TVI_LAST;
        ins.item.mask = TVIF_TEXT | TVIF_PARAM;
        ins.item.pszText = tn[i].Label;
        ins.item.lParam = (LPARAM)i;
        tn[i].Item = (HTREEITEM)SendMessageA(hTree, TVM_INSERTITEMA, 0,
                                             (LPARAM)&ins);
        if (keepSel[0] != '\0' && strcmp(tn[i].Key, keepSel) == 0) {
            select = tn[i].Item != NULL ? i : -1;
        }
    }
    for (i = 0; i < tnCount; i++) {
        if (tn[i].Item != NULL && (firstBuild || was_expanded(tn[i].Key))) {
            TreeView_Expand(hTree, tn[i].Item, TVE_EXPAND);
        }
    }
    firstBuild = 0;
    if (select < 0 && tnCount > 0 && tn[0].Item != NULL) {
        select = 0;
    }
    if (select >= 0) {
        tree_select_shown(select);
    }
    SendMessageA(hTree, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(hTree, NULL, TRUE);
    show_details();
#endif
    update_status();
}

static void refresh_window(void)
{
    HCURSOR old;

    if (usbJob != NULL) {
        if (hStatus != NULL) {
            update_status();
        }
        return;
    }
    if (rstBusy) {
        /* A restart's settle: no new reading of its controller until it
         * ends (record 25 section 27 item 4); the restart refreshes the
         * window itself when it has answered. */
        return;
    }
    old = SetCursor(LoadCursor(NULL, IDC_WAIT));
    if (hMain != NULL) {
        keep_state();
    }
    viewStale = 0;
    refresh_model(hMain != NULL);
    if (hMain != NULL) {
        fill_tree();
    }
    SetCursor(old);
}

static void layout(void)
{
    RECT rc;
    RECT sb;
    int h;

    if (hMain == NULL) {
        return;
    }
    GetClientRect(hMain, &rc);
    if (IsIconic(hMain) || rc.right < 130) {
        /* Minimised (width 0): nothing to lay out, and splitX is kept. */
        return;
    }
    h = rc.bottom;
    if (hStatus != NULL) {
#ifdef RDCU_TREE_EARLY
        if (statusStatic) {
            int height = GetSystemMetrics(SM_CYHSCROLL) + 4;
            h = tr_tree_pane_height(rc.bottom, height);
            MoveWindow(hStatus, 0, h, rc.right, rc.bottom - h, TRUE);
        } else
#endif
        {
            SendMessageA(hStatus, WM_SIZE, 0, 0);
            if (GetWindowRect(hStatus, &sb)) {
                h = tr_tree_pane_height(rc.bottom, sb.bottom - sb.top);
            }
        }
    }
    drawnSplit = splitX;
    if (drawnSplit > rc.right - 60) {
        drawnSplit = rc.right - 60;
    }
    if (drawnSplit < 60) {
        drawnSplit = 60;
    }
    MoveWindow(hTree, 0, 0, drawnSplit, h, TRUE);
    MoveWindow(hEdit, drawnSplit + 4, 0, rc.right - drawnSplit - 4, h, TRUE);
}

static void copy_details(void)
{
    DWORD s = 0;
    DWORD e = 0;
    HGLOBAL g;
    size_t n;

    SendMessageA(hEdit, EM_GETSEL, (WPARAM)&s, (LPARAM)&e);
    if (e > s) {
        SendMessageA(hEdit, WM_COPY, 0, 0);
        return;
    }
    n = strlen(detailFit) + 1;
    g = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, n);
    if (g == NULL) {
        return;
    }
    memcpy(GlobalLock(g), detailFit, n);
    GlobalUnlock(g);
    if (OpenClipboard(hMain)) {
        EmptyClipboard();
        if (SetClipboardData(CF_TEXT, g) == NULL) {
            GlobalFree(g);
        }
        CloseClipboard();
    } else {
        GlobalFree(g);
    }
}

typedef int (WINAPI *PFN_DEVPROPS)(HWND, LPCSTR, LPCSTR, BOOL);

/* Device Manager's properties of a devnode (2000 and later). */
static void properties(int i)
{
    int dn = i >= 0 ? tn[i].Dn : -1;
    HMODULE dm;
    char cmd[INST_ID_CHARS + 3 * MAX_PATH + 96];
    char start[MAX_PATH];
    char seen[MAX_PATH];
    char rundll[MAX_PATH];
    char lib[MAX_PATH];
    char shortLib[MAX_PATH];
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    DWORD n;

    if (dn < 0 || !envNt) {
        return;
    }
    dm = inst_sys_load("devmgr.dll");
    if (dm == NULL) {
        return;
    }
    if (GetProcAddress(dm, "DeviceProperties_RunDLLA") != NULL) {
        /* rundll32 and devmgr.dll by their full paths in the system
         * directory (the native one under WOW64 where it can be reached),
         * rundll32 given as the program to start: a bare name would be
         * looked for in this program's own folder first (design record
         * 0002, section 9.2). The library's path as rundll32 itself sees
         * it, in its short form where the long one has a space. */
        cmd[0] = '\0';
        if (inst_native_sys_dirs(start, sizeof(start), seen, sizeof(seen)) &&
            strlen(start) + 14 < sizeof(rundll) &&
            strlen(seen) + 12 < sizeof(lib)) {
            tr_sprintf(rundll, sizeof(rundll), "%s\\rundll32.exe", start);
            tr_sprintf(lib, sizeof(lib), "%s\\devmgr.dll", seen);
            if (strchr(lib, ' ') != NULL) {
                n = GetShortPathNameA(lib, shortLib, sizeof(shortLib));
                if (n != 0 && n < sizeof(shortLib)) {
                    tr_copy(lib, shortLib, sizeof(lib));
                }
            }
            if (!inst_props_cmd(cmd, sizeof(cmd), rundll, lib, gw.N[dn].Id)) {
                cmd[0] = '\0';
            }
        }
        memset(&si, 0, sizeof(si));
        si.cb = sizeof(si);
        if (cmd[0] != '\0' &&
            CreateProcessA(rundll, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
    } else {
        PFN_DEVPROPS props = (PFN_DEVPROPS)GetProcAddress(dm, "DevicePropertiesA");
        if (props != NULL) {
            props(hMain, NULL, gw.N[dn].Id, FALSE);
        }
    }
    FreeLibrary(dm);
}

static BOOL CALLBACK about_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    char text[512];

    (void)lp;
    switch (msg) {
    case WM_INITDIALOG:
        tr_sprintf(text, sizeof(text),
                   "RDC USB Tree\r\nversion %s, part of the RDC USB %s release\r\n\r\n"
                   "Shows every USB and Thunderbolt/USB4 controller and device, "
                   "and stops a USB storage device or a device behind a "
                   "Thunderbolt or USB4 port safely.\r\n\r\n"
                   "Free software under the GNU GPL, version 2 or later.",
                   XHCITR_VERSION, XHCI_VER_STR);
        SetDlgItemTextA(dlg, IDC_ABOUT_TEXT, text);
        SendDlgItemMessageA(dlg, IDC_ABOUT_ICON, STM_SETICON, (WPARAM)hIconBig, 0);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL) {
            EndDialog(dlg, 0);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

static void about(HWND owner)
{
    DialogBoxA(hInst, MAKEINTRESOURCEA(IDD_ABOUT), owner, (DLGPROC)about_proc);
}

/* ======================================================================== */
/* Restarting a controller (record 25 section 27)                            */
/* ======================================================================== */

/*
 * Roadmap-usb4 task 50.32. On 2000 and later the controller's restart is
 * Windows' single stop-and-restart request, DIF_PROPERTYCHANGE with
 * DICS_PROPCHANGE, through the seven SetupAPI routines load_routines finds
 * at run time; the start is told from the recovery-status answer's lifetime
 * part (tr_rst.c). On 98 SE and ME (stage 2) it is a query-remove, a
 * removal and a rescan of the parent, under item 7's rules: no restart
 * while a local drive letter is unclaimed (owner), while a
 * placed letter or USB storage is on the controller, or while a network
 * letter exists beside a network adapter on it; a controller stopped after
 * repeated failures is not offered it there. Every user-visible string is
 * a DRAFT (tr_rst.h).
 */

#define TR_RST_SETTLE_MS    30000UL
#define TR_RST_POLL_MS      500UL
#define TR_RST_DN_NEED_RESTART 0x00000100UL
#define TR_RST_CR_NO_SUCH_DEVNODE 0x0000000DUL
#define TR_RST_ERROR_NO_SUCH_DEVINST 0xE000020BUL
#define TR_RST_MAX_IDS      512
#define TR_RST_LINE_BYTES   320     /* room for one line of the list       */
#define TR_RST_TRAY_MAX     64      /* the tray's M2 items (tr_res.h)      */
#define TR_RST_MAX_PORTS    256     /* 98 SE and ME: the ports item 7 reads */
#define TR_RST_CR_REMOVE_VETOED 0x00000017UL
#define TR_RST_STOPPED9X    9       /* 98 SE and ME: terminal 2 or 3        */

/* The controllers the tray's M2 items stand for, by instance id: the
 * model may be read again while the menu is open. */
static char trayRstIds[TR_RST_TRAY_MAX][INST_ID_CHARS];

/* The confirmed request: the controller, its subtree's ids and the list. */
typedef struct _RSTREQ {
    char Id[INST_ID_CHARS];
    char DrvKey[128];
    char Name[160];
    char Digest[TR_DIGEST_CHARS];
    int Count;
    char (*Ids)[TR_ID_CHARS];
    char *List;                 /* the whole list, never cut (C2)           */
    size_t ListCap;
    int StoppedEmpty;           /* nothing below it but the root hub (C3)   */
    int HasDisk;                /* C4                                       */
    int Kbd;                    /* a keyboard on it (C7)                    */
    int Mouse;
    int KbdElsewhere;           /* -1 not known, 0 none, 1 one              */
    int MouseElsewhere;
} RSTREQ;

static void rst_free(RSTREQ *q)
{
    if (q != NULL) {
        free(q->Ids);
        q->Ids = NULL;
        free(q->List);
        q->List = NULL;
        q->ListCap = 0;
    }
}

/* 1 when every routine of the restart was found: SetupAPI's on 2000 and
 * later, the configuration manager's on 98 SE and ME. */
static int rst_routines(void)
{
    if (!envNt) {
        return api.QueryRemove != NULL && api.Remove != NULL &&
               api.Parent != NULL && api.Reenumerate != NULL &&
               api.Locate != NULL && api.Status != NULL;
    }
    return api.CreateList != NULL && api.OpenInfo != NULL &&
           api.GetDiParams != NULL && api.SetDiParams != NULL &&
           api.SetCiParams != NULL && api.CallCi != NULL &&
           api.Destroy != NULL && api.Locate != NULL && api.Status != NULL;
}

/* 1 when controller c is offered the action (M1): this driver's, with its
 * devnode; on 98 SE and ME not one stopped after repeated failures
 * (section 27 item 3). */
static int rst_offered(int c)
{
    return c >= 0 && c < ucCount && uc[c].Ours && uc[c].Dn >= 0 &&
           tr_rst_offered(envNt, uc[c].RecState, uc[c].Rec.Terminal);
}

/* 1 when the action is offered but cannot be made (R2, R3, R4, R8): the
 * menu item shown disabled. */
static int rst_blocked(int c)
{
    const UCTRL *u = &uc[c];

    if (!rst_routines() || trWow64Limited) {
        return 1;
    }
    if (u->RecState == 1 && (u->Rec.Terminal == 4 || u->Rec.Terminal == 5)) {
        return 1;
    }
    return u->RecState != 1 && u->RecFailed;
}

/* The door of the controller whose driver key is key, found by its name
 * (XHCI98HC<k>: a new start can bring a new k), read as rec_read reads
 * it: 1 the recovery-status answer parsed into x; 0 not served (a driver
 * before it), *failed then the query header's XHQ_F_FAILED; -1 the door
 * not found or the request failed otherwise. No handle stays open. */
static int rst_door_read(const char *key, TR_XHR *x, int *failed)
{
    unsigned char b[XHR_LIFE_BYTES + 16];
    char name[16];
    char k[128];
    HANDLE h;
    DWORD got;
    int n;

    *failed = 0;
    for (n = 0; n < 64; n++) {
        int state = -1;
        /* XHCI98HC<k> on NT, HCD<n> on 98 SE and ME. */
        tr_sprintf(name, sizeof(name), "%s%d", tr_door_stem(), n);
        h = open_device(name);
        if (h == INVALID_HANDLE_VALUE) {
            continue;
        }
        if (!usb_name(h, TR_IOCTL_GET_HCD_DRIVERKEY_NAME, 0, k, sizeof(k)) ||
            !tr_eq(k, key)) {
            CloseHandle(h);
            continue;
        }
        memset(b, 0, sizeof(b));
        got = 0;
        if (DeviceIoControl(h, XHR_IOCTL, NULL, 0, b, sizeof(b), &got,
                            NULL) &&
            tr_xhr_parse(b, got, x) == 1) {
            state = 1;
        } else {
            memset(b, 0, sizeof(b));
            got = 0;
            if (DeviceIoControl(h, XHQ_IOCTL, NULL, 0, b, XHQ_HDR_BYTES, &got,
                                NULL) &&
                got >= XHQ_HDR_BYTES_V1 &&
                inst_get32(b, XHQ_O_MAGIC) == XHQ_MAGIC) {
                state = 0;
                *failed = (inst_get32(b, XHQ_O_FLAGS) & XHQ_F_FAILED) != 0;
            }
        }
        CloseHandle(h);
        return state;
    }
    return -1;
}

/* The recovery-status answer alone: 1 read and parsed, 0 not. */
static int rst_xhr_read(const char *key, TR_XHR *x)
{
    int failed;

    return rst_door_read(key, x, &failed) == 1;
}

/* The devnode of id now: TR_RST_DN_*, its problem, DN_NEED_RESTART
 * (TR_RST_YES, _NO, _UNKNOWN) and the failing CONFIGRET. */
static int rst_dn_state(const char *id, TR_U32 *problem, int *mark,
                        TR_U32 *code)
{
    char buf[INST_ID_CHARS];
    DWORD dn = 0;
    ULONG st = 0;
    ULONG pr = 0;
    DWORD cr;

    *problem = 0;
    *mark = TR_RST_UNKNOWN;
    *code = 0;
    tr_copy(buf, id, sizeof(buf));
    cr = api.Locate(&dn, buf, 0);
    if (cr == TR_RST_CR_NO_SUCH_DEVNODE) {
        *mark = TR_RST_NO;
        return TR_RST_DN_GONE;
    }
    if (cr != TR_CR_SUCCESS) {
        *code = cr;
        return TR_RST_DN_UNREAD;
    }
    cr = api.Status(&st, &pr, dn, 0);
    if (cr != TR_CR_SUCCESS) {
        *code = cr;
        return TR_RST_DN_UNREAD;
    }
    *mark = (st & TR_RST_DN_NEED_RESTART) != 0 ? TR_RST_YES : TR_RST_NO;
    if ((st & INST_DN_STARTED) == 0 || (st & INST_DN_HAS_PROBLEM) != 0) {
        *problem = (st & INST_DN_HAS_PROBLEM) != 0 ? pr : 0;
        return TR_RST_DN_STOPPED;
    }
    return TR_RST_DN_STARTED;
}

/* The devnode's DN_NEED_RESTART now (TR_RST_YES, _NO, _UNKNOWN). */
static int rst_mark(const char *id)
{
    TR_U32 problem;
    TR_U32 code;
    int mark;

    if (api.Locate == NULL || api.Status == NULL) {
        return TR_RST_UNKNOWN;
    }
    (void)rst_dn_state(id, &problem, &mark, &code);
    return mark;
}

/* An item 5 refusal of q's controller into msg, with W5 where Windows
 * has marked the controller (item 8); its exit code. */
static int rst_refuse(const char *id, const char *name, const char *why,
                      char *msg, size_t cap)
{
    TR_TEXT t;

    tr_text_init(&t, msg, cap);
    return tr_rst_refused(why, rst_mark(id), name, &t);
}

/* 1 when devnode i is where USB devices hang: the root hub or a hub's
 * FDO devnode of this driver. */
static int rst_is_hubnode(const WALK *w, int i)
{
    return tr_rst_is_hubnode(w->N[i].Id, w->N[i].Service, w->N[i].IsHubId);
}

/* The place the window's model knows for the device of id: "port 3",
 * "port 2 of the hub at port 4"; "" where it does not. */
static void rst_place(const char *id, char *out, size_t cap)
{
    TR_U32 root;
    TR_U32 route;
    int g = walk_find_id(&gw, id);

    out[0] = '\0';
    if (g < 0 || gw.N[g].UPort < 0 ||
        !tr_path_route(up[gw.N[g].UPort].Path, &root, &route)) {
        return;
    }
    tr_place_words(root, route, out, cap);
}

/* ---- 98 SE and ME: item 7's readings (stage 2) ----------------------- */

/* The CurrentDriveLetterAssignment of a devnode from its Enum key, as
 * TR_RST_LET_*: absent is a reading; a key that does not open or a read
 * that fails is not. Only the letters A to Z are kept. */
static int rst_let9x(const char *id, char *out, size_t cap)
{
    char path[INST_ID_CHARS + 16];
    char raw[64];
    HKEY k;
    DWORD type;
    DWORD n = sizeof(raw) - 1;
    LONG r;
    size_t o = 0;
    DWORD i;

    out[0] = '\0';
    tr_sprintf(path, sizeof(path), "Enum\\%s", id);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &k) !=
        ERROR_SUCCESS) {
        return TR_RST_LET_FAILED;
    }
    memset(raw, 0, sizeof(raw));
    r = RegQueryValueExA(k, "CurrentDriveLetterAssignment", NULL, &type,
                         (LPBYTE)raw, &n);
    RegCloseKey(k);
    if (r == ERROR_FILE_NOT_FOUND) {
        return TR_RST_LET_ABSENT;
    }
    if (r != ERROR_SUCCESS) {
        return TR_RST_LET_FAILED;
    }
    for (i = 0; i < n && i < sizeof(raw) && o + 1 < cap; i++) {
        char c = raw[i];
        if (c >= 'a' && c <= 'z') {
            c = (char)(c - 'a' + 'A');
        }
        if (c >= 'A' && c <= 'Z') {
            out[o++] = c;
        }
    }
    out[o] = '\0';
    return TR_RST_LET_READ;
}

/* Item 7 steps 1 and 2: the Windows and system directories, the letters
 * and their types. win and sys hold MAX_PATH bytes each. */
static void rst_drives9x(TR_RST_DRIVES *d, char *win, char *sys)
{
    UINT r;
    UINT old;
    int L;

    memset(d, 0, sizeof(*d));
    r = GetWindowsDirectoryA(win, MAX_PATH);
    d->WinDir = r == 0 || r >= MAX_PATH ? NULL : win;
    r = GetSystemDirectoryA(sys, MAX_PATH);
    d->SysDir = r == 0 || r >= MAX_PATH ? NULL : sys;
    old = SetErrorMode(SEM_FAILCRITICALERRORS);
    d->Mask = (TR_U32)GetLogicalDrives();
    for (L = 0; L < 26; L++) {
        char root[4];
        if ((d->Mask & (1UL << L)) == 0) {
            continue;
        }
        root[0] = (char)('A' + L);
        root[1] = ':';
        root[2] = '\\';
        root[3] = '\0';
        d->Type[L] = GetDriveTypeA(root);
    }
    SetErrorMode(old);
}

/* The ports of the controller and of its hubs, read with the walk (item
 * 7's storage rule): every port's connection answer, and for each device
 * its descriptor and its active configuration's. */
typedef struct _RSTPORTS {
    TR_RST_PORT P[TR_RST_MAX_PORTS];
    unsigned char Dev[TR_RST_MAX_PORTS][18];
    unsigned char *Cfg[TR_RST_MAX_PORTS];
    char Name[TR_RST_MAX_PORTS][96];
    int N;
    int Bound;              /* more ports than it holds                   */
    int RootRead;           /* the root hub's ports read                  */
} RSTPORTS;

static void rst_ports_free(RSTPORTS *s)
{
    int i;

    for (i = 0; i < s->N; i++) {
        free(s->Cfg[i]);
        s->Cfg[i] = NULL;
    }
}

/* Reads the ports of hub (its path in the tree's form) into s; 1 when the
 * hub answered its node information. */
static int rst_scan9x(RSTPORTS *s, const WALK *w, const char *hub,
                      const char *path, int depth)
{
    HANDLE h;
    unsigned char ni[TR_NI_BYTES];
    DWORD got = 0;
    unsigned int ports = 0;
    int bus;
    unsigned int i;

    h = open_device(hub);
    if (h == INVALID_HANDLE_VALUE) {
        return 0;
    }
    memset(ni, 0, sizeof(ni));
    if (!usb_ioctl(h, TR_IOCTL_USB_GET_NODE_INFORMATION, ni, sizeof(ni), ni,
                   sizeof(ni), &got) ||
        !tr_node_parse(ni, got, &ports, &bus)) {
        CloseHandle(h);
        return 0;
    }
    for (i = 1; i <= ports && i <= 255; i++) {
        unsigned char buf[TR_CI_BYTES + TR_MAX_PIPES * TR_CI_PIPE_BYTES];
        TR_CONN conn;
        TR_RST_PORT *p;
        char key[128];
        char child[TR_NAME_LEN];
        char here[64];
        int me;
        int read = 0;

        if (s->N >= TR_RST_MAX_PORTS) {
            s->Bound = 1;
            break;
        }
        me = s->N++;
        p = &s->P[me];
        memset(p, 0, sizeof(*p));
        p->Node = -1;
        s->Name[me][0] = '\0';
        p->Name = s->Name[me];
        tr_port_path(here, sizeof(here), path, i);
        memset(&conn, 0, sizeof(conn));
        memset(buf, 0, sizeof(buf));
        buf[0] = (unsigned char)i;
        if (usb_ioctl(h, TR_IOCTL_USB_GET_NODE_CONNECTION_INFORMATION_EX, buf,
                      sizeof(buf), buf, sizeof(buf), &got) &&
            tr_conn_parse(buf, got, 1, &conn)) {
            read = 1;
        } else {
            memset(buf, 0, sizeof(buf));
            buf[0] = (unsigned char)i;
            if (usb_ioctl(h, TR_IOCTL_USB_GET_NODE_CONNECTION_INFORMATION, buf,
                          sizeof(buf), buf, sizeof(buf), &got)) {
                read = tr_conn_parse(buf, got, 0, &conn);
            }
        }
        p->Read = read;
        if (!read || conn.Status != TR_CS_CONNECTED) {
            continue;
        }
        p->Connected = 1;
        p->IsHub = conn.IsHub;
        memcpy(s->Dev[me], conn.Dev, sizeof(s->Dev[me]));
        p->Dev = s->Dev[me];
        if (usb_name(h, TR_IOCTL_USB_GET_NODE_CONNECTION_DRIVERKEY_NAME, i,
                     key, sizeof(key))) {
            p->Node = walk_find_driver(w, key);
        }
        {
            TR_U32 root;
            TR_U32 route;
            char place[64];
            place[0] = '\0';
            if (tr_path_route(here, &root, &route)) {
                tr_place_words(root, route, place, sizeof(place));
            }
            tr_sprintf(s->Name[me], sizeof(s->Name[me]),
                       "USB device %02X%02X:%02X%02X%s%s",
                       conn.Dev[9], conn.Dev[8], conn.Dev[11], conn.Dev[10],
                       place[0] ? ", " : "", place);
        }
        {
            /* The active configuration: the one whose bConfigurationValue
             * is the connection answer's; none active, or none found,
             * leaves Cfg NULL (R16). */
            unsigned int idx;
            unsigned int count = conn.Dev[17];
            int busy = 0;
            for (idx = 0; !busy && conn.Config != 0 && idx < count && idx < 8;
                 idx++) {
                unsigned char *c9 = NULL;
                DWORD n = usb_desc(hub, i, 2, idx, 0, 9, &c9, &busy);
                if (n >= 9 && c9[5] == conn.Config) {
                    unsigned int total = (unsigned int)c9[2] |
                                         ((unsigned int)c9[3] << 8);
                    if (total >= 9 && total <= 4096) {
                        unsigned char *all = NULL;
                        DWORD m = usb_desc(hub, i, 2, idx, 0, total, &all, &busy);
                        if (m == total) {
                            s->Cfg[me] = all;
                            p->Cfg = all;
                            p->CfgN = m;
                        } else {
                            free(all);
                        }
                    }
                    free(c9);
                    break;
                }
                free(c9);
            }
        }
        if (p->IsHub && depth < 6 &&
            usb_name(h, TR_IOCTL_USB_GET_NODE_CONNECTION_NAME, i, child,
                     sizeof(child))) {
            p->HubRead = rst_scan9x(s, w, child, here, depth + 1);
        }
    }
    CloseHandle(h);
    return 1;
}

/* The root hub's name of the controller whose driver key is key; 1 found. */
static int rst_root_hub(const char *key, char *out, size_t cap)
{
    char name[16];
    char k[128];
    HANDLE h;
    int n;

    for (n = 0; n < 64; n++) {
        tr_sprintf(name, sizeof(name), "%s%d", tr_door_stem(), n);
        h = open_device(name);
        if (h == INVALID_HANDLE_VALUE) {
            continue;
        }
        if (usb_name(h, TR_IOCTL_GET_HCD_DRIVERKEY_NAME, 0, k, sizeof(k)) &&
            tr_eq(k, key)) {
            int ok = usb_name(h, TR_IOCTL_USB_GET_ROOT_HUB_NAME, 0, out, cap);
            CloseHandle(h);
            return ok && out[0] != '\0';
        }
        CloseHandle(h);
    }
    return 0;
}

/* Item 7's rules for the controller w->N[top] (its name), from the walk w
 * and the nodes n built from it; 0 or the refusal's id, its text in why. */
static int rst_rules9x(const WALK *w, TR_RST_NODE *n, int top,
                       const char *name, char *why, size_t cap)
{
    TR_RST_DRIVES d;
    char (*lets)[32];
    char win[MAX_PATH];
    char sys[MAX_PATH];
    char hub[TR_NAME_LEN];
    RSTPORTS *s;
    int i;
    int r;

    lets = (char (*)[32])calloc((size_t)w->Count + 1, 32);
    s = (RSTPORTS *)calloc(1, sizeof(RSTPORTS));
    if (lets == NULL || s == NULL) {
        free(lets);
        free(s);
        tr_sprintf(why, cap, "The tool could not read what is plugged into "
                   "%s, so it does not restart it. Try again, or restart "
                   "Windows.", name);
        return 16;
    }
    for (i = 0; i < w->Count; i++) {
        n[i].Hw = w->N[i].Hw;
        n[i].HwBytes = w->N[i].HwBytes;
        n[i].Compat = w->N[i].Compat;
        n[i].CompatBytes = w->N[i].CompatBytes;
        n[i].Service = w->N[i].Service;
        n[i].LetState = rst_let9x(w->N[i].Id, lets[i], sizeof(lets[i]));
        n[i].DrvLetters = lets[i];
    }
    rst_drives9x(&d, win, sys);
    if (rst_root_hub(w->N[top].Driver, hub, sizeof(hub))) {
        s->RootRead = rst_scan9x(s, w, hub, "", 0);
    }
    r = tr_rst_rules9x(&d, n, w->Count, top, w->Bad, w->Count >= TR_MAX_DEVS,
                       s->P, s->N, s->Bound || !s->RootRead, name, why, cap,
                       label_lead);
    rst_ports_free(s);
    free(s);
    free(lets);
    return r;
}

/* A fresh, complete walk of controller id's subtree into q (section 27
 * item 6): every devnode's id for the digest, the list a line a device
 * (tr_rst_list), its disks' letters read again; on 98 SE and ME then item
 * 7's rules on the same walk. Returns 0 done, else a refusal's text in why
 * (R10, R11; on 98 SE and ME R13, R5, R18, R12, R16, R15). */
static int rst_collect(const char *id, RSTREQ *q, char *why, size_t cap)
{
    WALK w;
    TR_RST_NODE *n = NULL;
    char (*places)[64] = NULL;
    TR_RST_LIST l;
    TR_TEXT t;
    int top;
    int i;
    int r = TR_RST_LIST_INCOMPLETE;

    memset(&w, 0, sizeof(w));
    why[0] = '\0';
    rst_free(q);
    if (!walk(&w)) {
        tr_rst_r11(why, cap, q->Name);
        free(w.N);
        return 1;
    }
    top = walk_find_id(&w, id);
    if (top < 0) {
        tr_rst_r10(why, cap, q->Name);
        free(w.N);
        return 1;
    }
    tr_copy(q->DrvKey, w.N[top].Driver, sizeof(q->DrvKey));
    if (envNt) {
        disk_letters_nt(&w, top);
    }
    q->Ids = (char (*)[TR_ID_CHARS])calloc(TR_RST_MAX_IDS, TR_ID_CHARS);
    q->ListCap = (size_t)(TR_RST_MAX_IDS + 1) * TR_RST_LINE_BYTES;
    q->List = (char *)malloc(q->ListCap);
    n = (TR_RST_NODE *)calloc((size_t)w.Count + 1, sizeof(TR_RST_NODE));
    places = (char (*)[64])calloc((size_t)w.Count + 1, 64);
    if (q->Ids != NULL && q->List != NULL && n != NULL && places != NULL) {
        for (i = 0; i < w.Count; i++) {
            const DNODE *d = &w.N[i];
            n[i].Parent = d->Parent;
            n[i].Id = d->Id;
            n[i].Cls = d->Cls;
            n[i].Name = dn_name(d);
            n[i].Letters = d->Letters;
            n[i].IsDisk = d->IsDisk;
            n[i].IsHubNode = rst_is_hubnode(&w, i);
            n[i].IsRootHub = strncmp(d->Id, "USB\\RDCUXHCI_ROOT_HUB", 21) == 0;
            n[i].ReadOk = d->ReadOk;
            n[i].Incomplete = d->Incomplete;
            n[i].Started = (d->Status & INST_DN_STARTED) != 0 &&
                           d->Problem == 0;
            if (i != top && walk_below(&w, i, top)) {
                rst_place(d->Id, places[i], sizeof(places[i]));
            }
            n[i].Place = places[i];
        }
        memset(&l, 0, sizeof(l));
        l.Ids = q->Ids;
        l.Cap = TR_RST_MAX_IDS;
        tr_text_init(&t, q->List, q->ListCap);
        r = tr_rst_list(n, w.Count, top, w.Bad, w.Count >= TR_MAX_DEVS, id,
                        &l, &t);
        q->Count = l.Count;
        q->StoppedEmpty = l.StoppedEmpty;
        q->HasDisk = l.HasDisk;
        q->Kbd = l.Kbd;
        q->Mouse = l.Mouse;
        q->KbdElsewhere = l.KbdElsewhere;
        q->MouseElsewhere = l.MouseElsewhere;
        tr_copy(q->Digest, l.Digest, sizeof(q->Digest));
        if (r == TR_RST_LIST_OK && !envNt &&
            rst_rules9x(&w, n, top, q->Name, why, cap) != 0) {
            r = -1;
        }
    }
    free(n);
    free(places);
    free(w.N);
    if (r == -1) {
        return 1;
    }
    if (r != TR_RST_LIST_OK) {
        tr_rst_r11(why, cap, q->Name);
        return 1;
    }
    return 0;
}

/* ---- the confirmation (section 27 item 6) ---------------------------- */

#define TR_RST_MODE_PLAIN   0
#define TR_RST_MODE_SHIELD  1       /* Vista and later, not elevated      */
#define TR_RST_MODE_RUNAS   2       /* 2000 and XP, not an administrator  */

typedef struct _RSTDLG {
    const RSTREQ *Q;
    int Mode;
} RSTDLG;

static BOOL CALLBACK rst_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG: {
        const RSTDLG *d = (const RSTDLG *)lp;
        const char *list = d->Q->StoppedEmpty || d->Q->List == NULL
                               ? "" : d->Q->List;
        char head[600];
        char note[1200];
        TR_TEXT t;
        tr_text_init(&t, head, sizeof(head));
        if (d->Mode == TR_RST_MODE_RUNAS) {
            tr_put(&t, TR_RST_R1);
            tr_put(&t, "\n");
        }
        {
            char c1[220];
            tr_rst_c1(c1, sizeof(c1), d->Q->Name);
            tr_put(&t, c1);
        }
        tr_put(&t, "\n");
        tr_put(&t, d->Q->StoppedEmpty ? TR_RST_C3 : TR_RST_C2);
        SetDlgItemTextA(dlg, IDC_RST_HEAD, head);
        /* The whole list, whatever its length (C2): the box's limit raised
         * to it first. */
        SendDlgItemMessageA(dlg, IDC_RST_LIST, EM_LIMITTEXT,
                            (WPARAM)(strlen(list) + 16), 0);
        SetDlgItemTextA(dlg, IDC_RST_LIST, list);
        tr_text_init(&t, note, sizeof(note));
        if (d->Q->HasDisk) {
            tr_put(&t, TR_RST_C4);
            tr_put(&t, " ");
        }
        if (d->Q->Kbd || d->Q->Mouse) {
            tr_put(&t, TR_RST_C7);
            tr_put(&t, " ");
            if (d->Q->Kbd) {
                tr_put(&t, d->Q->KbdElsewhere < 0 ? TR_RST_C8AK
                           : d->Q->KbdElsewhere == 0 ? TR_RST_C8K : "");
                tr_put(&t, " ");
            }
            if (d->Q->Mouse) {
                tr_put(&t, d->Q->MouseElsewhere < 0 ? TR_RST_C8AM
                           : d->Q->MouseElsewhere == 0 ? TR_RST_C8M : "");
            }
        }
        SetDlgItemTextA(dlg, IDC_RST_NOTE, note);
        if (d->Mode == TR_RST_MODE_SHIELD) {
            /* BCM_SETSHIELD: the button starts an elevation. */
            SendDlgItemMessageA(dlg, IDOK, 0x160C, 0, 1);
        } else if (d->Mode == TR_RST_MODE_RUNAS) {
            SetDlgItemTextA(dlg, IDOK, TR_RST_RUNAS);
        }
        SetForegroundWindow(dlg);
        /* The focus on Cancel, the default button, not on the list (whose
         * text the first tab stop would show selected). */
        SetFocus(GetDlgItem(dlg, IDCANCEL));
        return FALSE;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL) {
            EndDialog(dlg, LOWORD(wp));
            return TRUE;
        }
        break;
    }
    return FALSE;
}

static int rst_confirm(HWND owner, const RSTREQ *q, int mode)
{
    RSTDLG d;

    d.Q = q;
    d.Mode = mode;
    return DialogBoxParamA(hInst, MAKEINTRESOURCEA(IDD_RESTART), owner,
                           (DLGPROC)rst_proc, (LPARAM)&d) == IDOK;
}

/* ---- the call and the settle (section 27 items 2, 4, 5 and 8) -------- */

/* Waits ms, the window answering when pump is set. */
static void rst_wait(DWORD ms, int pump)
{
    DWORD start = GetTickCount();

    if (!pump) {
        Sleep(ms);
        return;
    }
    for (;;) {
        MSG m;
        DWORD spent = GetTickCount() - start;
        if (spent >= ms) {
            return;
        }
        (void)MsgWaitForMultipleObjects(0, NULL, FALSE, ms - spent,
                                        QS_ALLINPUT);
        while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT) {
                PostQuitMessage((int)m.wParam);
                return;
            }
            TranslateMessage(&m);
            DispatchMessageA(&m);
        }
    }
}

/* Called with rstBusy set: waits for a hold job's controller read under
 * way to end (none begins after it). 1 done, 0 not within 10 s. */
static int rst_hold_quiet(void)
{
    DWORD r;

    if (holdGate == NULL) {
        return 1;
    }
    r = WaitForSingleObject(holdGate, 10000);
    if (r != WAIT_OBJECT_0 && r != WAIT_ABANDONED) {
        return 0;
    }
    ReleaseMutex(holdGate);
    return 1;
}

/* Item 5's refusal for its id r into why ("" for none). */
static void rst_why(int r, char *why, size_t cap)
{
    why[0] = '\0';
    switch (r) {
    case TR_RST_NO_ROUTINE:
        tr_copy(why, TR_RST_R3, cap);
        break;
    case TR_RST_WOW64:
        tr_copy(why, TR_RST_R4, cap);
        break;
    case TR_RST_CONTAINED:
        tr_copy(why, "Closed off. This controller was closed off because it "
                     "stopped answering. Restarting it could stop Windows "
                     "responding: save your work and restart Windows.", cap);
        break;
    case TR_RST_UNKNOWN_FAILED:
        tr_copy(why, TR_RST_R8, cap);
        break;
    case TR_RST_NEED_ADMIN:
        tr_copy(why, TR_RST_R1, cap);
        break;
    case TR_RST_SETUP:
        tr_copy(why, TR_RST_R6, cap);
        break;
    case TR_RST_STOPPED9X:
        /* 98 SE and ME: a controller stopped after repeated failures is
         * not offered the restart (section 27 item 3). */
        tr_copy(why, TR_RST_DM, cap);
        break;
    }
}

/* ---- 98 SE and ME: the call and the settle (section 27 items 3, 4) --- */

/* The context of the 9x sequence's calls (tr_rst_seq9x). */
typedef struct _RST9XCTX {
    const RSTREQ *Q;
    int Pump;
} RST9XCTX;

static TR_U32 rst9x_locate(void *ctx, TR_U32 *dn, const char *id)
{
    char buf[INST_ID_CHARS];
    DWORD d = 0;
    DWORD cr;

    (void)ctx;
    if (id == NULL) {
        cr = api.Locate(&d, NULL, 0);
    } else {
        tr_copy(buf, id, sizeof(buf));
        cr = api.Locate(&d, buf, 0);
    }
    *dn = cr == TR_CR_SUCCESS ? (TR_U32)d : 0;
    return (TR_U32)cr;
}

static TR_U32 rst9x_parent(void *ctx, TR_U32 *parent, TR_U32 dn)
{
    DWORD p = 0;
    DWORD cr;

    (void)ctx;
    cr = api.Parent(&p, (DWORD)dn, 0);
    *parent = cr == TR_CR_SUCCESS ? (TR_U32)p : 0;
    return (TR_U32)cr;
}

static TR_U32 rst9x_query(void *ctx, TR_U32 dn)
{
    (void)ctx;
    return (TR_U32)api.QueryRemove((DWORD)dn, 0x1UL); /* CM_QUERY_REMOVE_UI_NOT_OK */
}

static TR_U32 rst9x_remove(void *ctx, TR_U32 dn)
{
    (void)ctx;
    return (TR_U32)api.Remove((DWORD)dn, 0x1UL);      /* CM_REMOVE_UI_NOT_OK */
}

static TR_U32 rst9x_rescan(void *ctx, TR_U32 dn)
{
    (void)ctx;
    return (TR_U32)api.Reenumerate((DWORD)dn, 0);     /* CM_REENUMERATE_NORMAL */
}

/* The settle after a 9x removal or rescan: a sample every 500 ms for at
 * most 30 s. A located devnode of the id is found; started with no
 * problem, seen; a locate that answers another error than no such devnode
 * makes the reading unsure. It ends early once the devnode reads started,
 * the driver answers started and, where the removal is no evidence (gone
 * clear), a new start was seen. */
static void rst9x_settle(void *ctx, TR_RST_HIST *h, int gone, TR_RST_SEEN *s)
{
    const RST9XCTX *c = (const RST9XCTX *)ctx;
    DWORD start = GetTickCount();

    for (;;) {
        char buf[INST_ID_CHARS];
        TR_XHR x;
        DWORD dn = 0;
        DWORD cr;
        ULONG st = 0;
        ULONG pr = 0;
        int started = 0;
        int ok;
        rst_wait(TR_RST_POLL_MS, c->Pump);
        ok = rst_xhr_read(c->Q->DrvKey, &x);
        tr_rst_hist_add(h, ok ? &x : NULL);
        tr_copy(buf, c->Q->Id, sizeof(buf));
        cr = api.Locate(&dn, buf, 0);
        if (cr == TR_CR_SUCCESS) {
            s->Found = 1;
            if (api.Status(&st, &pr, dn, 0) == TR_CR_SUCCESS &&
                (st & INST_DN_STARTED) != 0 && (st & INST_DN_HAS_PROBLEM) == 0) {
                s->Seen = 1;
                started = 1;
            }
        } else if (cr != TR_RST_CR_NO_SUCH_DEVNODE) {
            s->Unsure = 1;
        }
        if (started && ok && (x.Flags & XHR_F_STARTED) != 0 &&
            (gone || tr_rst_start(h) == TR_RST_S1)) {
            return;
        }
        if (GetTickCount() - start >= TR_RST_SETTLE_MS) {
            return;
        }
    }
}

/* Section 27 item 3's sequence on 98 SE and ME (tr_rst_seq9x) through the
 * configuration manager's routines. */
static void rst_seq9x(const RSTREQ *q, TR_RST_IN *in, TR_RST_HIST *h,
                      int pump)
{
    TR_RST_OPS9X ops;
    RST9XCTX c;

    c.Q = q;
    c.Pump = pump;
    ops.Ctx = &c;
    ops.Locate = rst9x_locate;
    ops.Parent = rst9x_parent;
    ops.QueryRemove = rst9x_query;
    ops.Remove = rst9x_remove;
    ops.Reenumerate = rst9x_rescan;
    ops.Settle = rst9x_settle;
    tr_rst_seq9x(&ops, q->Id, in, h);
}

/* The restart of q's controller, its answer into msg: the shared mutex;
 * then, immediately before the call, checks 2 and 5 again and the digest
 * against the confirmed one (item 5: a change is R9, *changed set); the
 * baseline, the seven calls, the settle, the four-part answer. The
 * one-shot run's exit code. */
static int rst_call(RSTREQ *q, char *msg, size_t cap, int pump, int *changed)
{
    TR_RST_IN in;
    TR_RST_HIST h;
    TR_RST_CHECK k;
    TR_XHR base;
    TR_XHR x;
    TR_TEXT t;
    HDEVINFO set;
    SP_DEVINFO_DATA data;
    SP_DEVINSTALL_PARAMS_A ip;
    SP_PROPCHANGE_PARAMS p;
    RSTREQ *fresh;
    HANDLE m;
    char buf[INST_ID_CHARS];
    char why[600];
    TR_U32 dummyProblem;
    TR_U32 dummyCode;
    int state;
    int failed;
    int r;
    int code;
    DWORD start;

    *changed = 0;
    tr_text_init(&t, msg, cap);
    memset(&in, 0, sizeof(in));
    in.Name = q->Name;
    in.F = TR_RST_NOTREAD;
    in.P = TR_RST_NOTREAD;
    m = ej_lock();
    if (m == NULL) {
        return rst_refuse(q->Id, q->Name, TR_RST_R7, msg, cap);
    }
    rstBusy = 1;
    if (!rst_hold_quiet()) {
        rstBusy = 0;
        ej_unlock(m);
        return rst_refuse(q->Id, q->Name, TR_RST_R7, msg, cap);
    }
    /* Immediately before the call, by the process that calls: check 2 on
     * a fresh read of the driver (R2, R8), then check 5, a fresh complete
     * walk (R10, R11), and its digest against the confirmed one (R9). */
    memset(&base, 0, sizeof(base));
    state = rst_door_read(q->DrvKey, &base, &failed);
    memset(&k, 0, sizeof(k));
    k.Routines = rst_routines();
    k.Wow64Limited = trWow64Limited;
    k.RecState = state;
    k.Terminal = state == 1 ? base.Terminal : 0;
    k.QueryFailed = failed;
    k.Admin = 1;            /* the call itself answers R1 (item 8) */
    k.WalkComplete = 1;
    r = tr_rst_check(&k);
    if (r == TR_RST_OK && !tr_rst_offered(envNt, state, base.Terminal)) {
        r = TR_RST_STOPPED9X;
    }
    if (r != TR_RST_OK) {
        ej_unlock(m);
        rstBusy = 0;
        rst_why(r, why, sizeof(why));
        return rst_refuse(q->Id, q->Name, why, msg, cap);
    }
    fresh = (RSTREQ *)calloc(1, sizeof(RSTREQ));
    if (fresh == NULL) {
        ej_unlock(m);
        rstBusy = 0;
        tr_rst_r11(why, sizeof(why), q->Name);
        return rst_refuse(q->Id, q->Name, why, msg, cap);
    }
    tr_copy(fresh->Id, q->Id, sizeof(fresh->Id));
    tr_copy(fresh->Name, q->Name, sizeof(fresh->Name));
    if (rst_collect(fresh->Id, fresh, why, sizeof(why)) != 0) {
        ej_unlock(m);
        rstBusy = 0;
        rst_free(fresh);
        free(fresh);
        return rst_refuse(q->Id, q->Name, why, msg, cap);
    }
    if (strcmp(fresh->Digest, q->Digest) != 0) {
        ej_unlock(m);
        rstBusy = 0;
        rst_free(fresh);
        free(fresh);
        *changed = 1;
        tr_rst_r9(why, sizeof(why), q->Name);
        return rst_refuse(q->Id, q->Name, why, msg, cap);
    }
    tr_copy(q->DrvKey, fresh->DrvKey, sizeof(q->DrvKey));
    rst_free(fresh);
    free(fresh);
    /* The baseline: the lifetime identity I0 just read, and the mark. */
    (void)rst_dn_state(q->Id, &dummyProblem, &in.MarkBase, &dummyCode);
    tr_rst_hist_init(&h, state == 1 ? &base : NULL);
    rstBusy = 1;
    if (!envNt) {
        /* 98 SE and ME (section 27 item 3): F and P are NT's alone. */
        rst_seq9x(q, &in, &h, pump);
        goto settled;
    }
    set = api.CreateList(NULL, NULL);
    if (set == INVALID_HANDLE_VALUE) {
        in.Request = TR_RST_REQ_PREP;
        in.Error = GetLastError();
    } else {
        memset(&data, 0, sizeof(data));
        data.cbSize = sizeof(SP_DEVINFO_DATA);
        tr_copy(buf, q->Id, sizeof(buf));
        if (!api.OpenInfo(set, buf, NULL, 0, &data)) {
            in.Error = GetLastError();
            in.Request = in.Error == TR_RST_ERROR_NO_SUCH_DEVINST
                             ? TR_RST_REQ_NODEV : TR_RST_REQ_PREP;
        } else {
            memset(&ip, 0, sizeof(ip));
            ip.cbSize = sizeof(SP_DEVINSTALL_PARAMS_A);
            if (api.GetDiParams(set, &data, &ip)) {
                in.P = (ip.Flags & (DI_NEEDREBOOT | DI_NEEDRESTART)) != 0
                           ? TR_RST_YES : TR_RST_NO;
                if (in.P == TR_RST_YES) {
                    /* Cleared on this element alone, so the read after the
                     * call is the call's own; P is kept for line 4. */
                    ip.Flags &= ~(DWORD)(DI_NEEDREBOOT | DI_NEEDRESTART);
                    (void)api.SetDiParams(set, &data, &ip);
                }
            } else {
                in.P = TR_RST_UNKNOWN;
            }
            memset(&p, 0, sizeof(p));
            p.ClassInstallHeader.cbSize = sizeof(SP_CLASSINSTALL_HEADER);
            p.ClassInstallHeader.InstallFunction = DIF_PROPERTYCHANGE;
            p.StateChange = DICS_PROPCHANGE;
            p.Scope = DICS_FLAG_GLOBAL;
            p.HwProfile = 0;
            if (!api.SetCiParams(set, &data, &p.ClassInstallHeader,
                                 sizeof(SP_PROPCHANGE_PARAMS))) {
                in.Request = TR_RST_REQ_PREP;
                in.Error = GetLastError();
            } else {
                if (api.CallCi(DIF_PROPERTYCHANGE, set, &data)) {
                    in.Request = TR_RST_REQ_OK;
                } else {
                    in.Error = GetLastError();
                    in.Request = in.Error == ERROR_ACCESS_DENIED
                                     ? TR_RST_REQ_DENIED : TR_RST_REQ_FAILED;
                }
                memset(&ip, 0, sizeof(ip));
                ip.cbSize = sizeof(SP_DEVINSTALL_PARAMS_A);
                if (api.GetDiParams(set, &data, &ip)) {
                    in.F = (ip.Flags & (DI_NEEDREBOOT | DI_NEEDRESTART)) != 0
                               ? TR_RST_YES : TR_RST_NO;
                } else {
                    in.F = TR_RST_UNKNOWN;
                }
            }
        }
        api.Destroy(set);
    }
    /* The settle: a sample every 500 ms for at most 30 s, ending once a
     * completed start is seen and the devnode reads started. */
    start = GetTickCount();
    if (in.Request == TR_RST_REQ_OK || in.Request == TR_RST_REQ_FAILED) {
        for (;;) {
            int ok;
            int dnNow;
            rst_wait(TR_RST_POLL_MS, pump);
            ok = rst_xhr_read(q->DrvKey, &x);
            tr_rst_hist_add(&h, ok ? &x : NULL);
            dnNow = rst_dn_state(q->Id, &in.Problem, &in.MarkEnd, &in.DnCode);
            if (tr_rst_start(&h) == TR_RST_S1 && dnNow == TR_RST_DN_STARTED) {
                break;
            }
            if (GetTickCount() - start >= TR_RST_SETTLE_MS) {
                break;
            }
        }
    }
    in.Start = tr_rst_start(&h);
settled:
    ej_unlock(m);
    rstBusy = 0;
    in.Dn = rst_dn_state(q->Id, &in.Problem, &in.MarkEnd, &in.DnCode);
    in.XhrOk = rst_xhr_read(q->DrvKey, &in.Xhr);
    code = tr_rst_answer(&in, &t);
    if (in.Dn == TR_RST_DN_STARTED && in.XhrOk &&
        (in.Xhr.Flags & XHR_F_STARTED) != 0 &&
        (in.Xhr.Terminal == 2 || in.Xhr.Terminal == 3)) {
        char name[96];
        name[0] = '\0';
        if (in.Xhr.Records > 0) {
            rec_name(in.Xhr.Rec[0][5], name, sizeof(name));
        }
        (void)tr_xhr_details(&t, &in.Xhr, 1, name[0] ? name : NULL,
                             label_lead);
    }
    return code;
}

/* ---- the action, from the window or the tray ------------------------- */

/* The checks before the question (section 27 item 5) for controller c of
 * the model, into why; TR_RST_* (0 none). */
static int rst_checks(int c, char *why, size_t cap)
{
    TR_RST_CHECK k;
    int r;

    memset(&k, 0, sizeof(k));
    k.Routines = rst_routines();
    k.Wow64Limited = trWow64Limited;
    k.RecState = uc[c].RecState;
    k.Terminal = uc[c].Rec.Terminal;
    k.QueryFailed = uc[c].RecFailed;
    k.Admin = ej_is_admin();
    k.Elevates = envMajor >= 6;
    k.RunAsOffered = envMajor == 5;
    k.SetupRunning = set_setup_running();
    k.WalkComplete = 1;     /* the walk is the next step's (R11) */
    r = tr_rst_check(&k);
    if (r == TR_RST_OK &&
        !tr_rst_offered(envNt, uc[c].RecState, uc[c].Rec.Terminal)) {
        r = TR_RST_STOPPED9X;
    }
    rst_why(r, why, cap);
    return r;
}

/* The elevated (Vista and later) or Run As (2000, XP) run of q; the
 * answer into msg, the exit code returned (section 27 item 9). */
static int rst_elev_run(HWND owner, const RSTREQ *q, char *msg, size_t cap)
{
    static ELEVRUN r;
    char pre[INST_ID_CHARS + 32];
    char post[TR_DIGEST_CHARS + 16];
    TR_TEXT t;
    int outcome;

    tr_sprintf(pre, sizeof(pre), "/restart \"id=%s\"", q->Id);
    tr_sprintf(post, sizeof(post), " /confirmed %s", q->Digest);
    elev_launch(owner, pre, post, &r);
    tr_text_init(&t, msg, cap);
    if (ejElevQuit) {
        msg[0] = '\0';
        return INST_EXIT_REFUSED;
    }
    outcome = tr_rst_child(r.Launched, r.Err, r.Finished, r.Finished,
                           r.ExitCode, r.HaveAnswer);
    switch (outcome) {
    case TR_RST_CH_ANSWER:
        /* The run's answer as written: its line ends are already CR LF, and
         * tr_put would double each CR (a blank line between the parts). */
        tr_copy(msg, r.Msg, cap);
        return r.AnswerCode;
    case TR_RST_CH_A14:
        tr_put(&t, TR_RST_A14);
        break;
    case TR_RST_CH_A16:
        tr_rst_a16(msg, cap, r.Err);
        break;
    case TR_RST_CH_A23:
        /* The run could not open the answer section (a Run As account
         * that is not an administrator, or a restricted token): it did
         * nothing and exited 1 at once. */
        tr_put(&t, TR_RST_A23);
        break;
    default: {
        TR_RST_IN in;
        tr_put(&t, TR_RST_A15);
        tr_put(&t, "\n");
        memset(&in, 0, sizeof(in));
        in.Name = q->Name;
        in.Dn = rst_dn_state(q->Id, &in.Problem, &in.MarkEnd, &in.DnCode);
        in.XhrOk = rst_xhr_read(q->DrvKey, &in.Xhr);
        tr_rst_state(&in, &t);
        break;
    }
    }
    return tr_rst_child_exit(outcome);
}

/* Shows the answer: a box from the window, a balloon from the tray. */
static void rst_show(HWND owner, int fromTray, int code, const char *msg)
{
    const char *title = code == INST_EXIT_DONE ? TR_RST_B1 : TR_RST_B2;

    if (fromTray && shellV5 && tr_rst_in_balloon(msg)) {
        tray_balloon(title, msg, code != INST_EXIT_DONE);
    } else {
        MessageBoxA(owner, msg, title,
                    MB_OK | (code == INST_EXIT_DONE ? MB_ICONINFORMATION
                                                    : MB_ICONWARNING));
    }
}

/* The whole action for controller c of the model. */
static void rst_ui(HWND owner, int c, int fromTray)
{
    RSTREQ *q;
    char why[600];
    char msg[4096];
    int r;
    int mode = TR_RST_MODE_PLAIN;
    int code;
    HCURSOR old;

    if (!rst_offered(c)) {
        return;
    }
    if (trActionBusy) {
        rst_show(owner, fromTray, INST_EXIT_REFUSED, TR_RST_R7);
        return;
    }
    q = (RSTREQ *)calloc(1, sizeof(RSTREQ));
    if (q == NULL) {
        return;
    }
    trActionBusy = 1;
    tr_copy(q->Id, gw.N[uc[c].Dn].Id, sizeof(q->Id));
    tr_copy(q->Name, dn_name(&gw.N[uc[c].Dn]), sizeof(q->Name));
    r = rst_checks(c, why, sizeof(why));
    if (r == TR_RST_NEED_ADMIN && envMajor == 5) {
        mode = TR_RST_MODE_RUNAS;
    } else if (r != TR_RST_OK) {
        code = rst_refuse(q->Id, q->Name, why, msg, sizeof(msg));
        rst_show(owner, fromTray, code, msg);
        free(q);
        trActionBusy = 0;
        return;
    } else if (!ej_is_admin()) {
        mode = TR_RST_MODE_SHIELD;
    }
    for (;;) {
        int changed = 0;
        if (rst_collect(q->Id, q, why, sizeof(why)) != 0) {
            code = rst_refuse(q->Id, q->Name, why, msg, sizeof(msg));
            rst_show(owner, fromTray, code, msg);
            break;
        }
        if (!rst_confirm(owner, q, mode)) {
            break;
        }
        old = SetCursor(LoadCursor(NULL, IDC_WAIT));
        if (mode == TR_RST_MODE_PLAIN) {
            code = rst_call(q, msg, sizeof(msg), 1, &changed);
        } else {
            /* The run makes the call and the settle: the window reads
             * nothing of the controller until it has answered. */
            rstBusy = 1;
            if (!rst_hold_quiet()) {
                code = rst_refuse(q->Id, q->Name, TR_RST_R7, msg,
                                  sizeof(msg));
            } else {
                code = rst_elev_run(owner, q, msg, sizeof(msg));
            }
            rstBusy = 0;
            /* The run's own R9 (a device changed during the prompt): the
             * window asks again, as for its own call. */
            changed = code == INST_EXIT_REFUSED && tr_rst_is_r9(msg, q->Name);
        }
        SetCursor(old);
        if (msg[0] != '\0') {
            rst_show(owner, fromTray, code, msg);
        }
        if (!changed) {
            break;
        }
        /* R9: the devices changed since the question; the window asks
         * again with the new list (item 6). */
    }
    rst_free(q);
    free(q);
    trActionBusy = 0;
    if (hMain != NULL) {
        refresh_window();
    } else {
        refresh_model(0);
    }
}

/* /restart "id=<instance id>": the whole action once, then exit. Run as
 * the elevated or Run As child (/result), its first step is to open the
 * answer section for writing: a run that cannot does nothing and exits 1
 * (section 27 item 9). A run given /confirmed whose fresh walk has
 * another digest refuses with R9 (item 6: a digest can spare a question,
 * never add a device). */
static int run_restart(void)
{
    RSTREQ *q = NULL;
    char why[600];
    char msg[4096];
    int code = INST_EXIT_REFUSED;
    int changed = 0;
    int c;
    int d;
    int r;

    if (opts.Result) {
        HANDLE sec = OpenFileMappingA(FILE_MAP_WRITE, FALSE, opts.ResultName);
        if (sec == NULL) {
            return INST_EXIT_REFUSED;
        }
        CloseHandle(sec);
    }
    msg[0] = '\0';
    q = (RSTREQ *)calloc(1, sizeof(RSTREQ));
    if (q == NULL) {
        return INST_EXIT_FAILED;
    }
    refresh_model(0);
    d = walk_find_id(&gw, opts.RestartId);
    for (c = 0; c < ucCount; c++) {
        if (uc[c].Dn == d && d >= 0 && uc[c].Ours) {
            break;
        }
    }
    if (d < 0 || c >= ucCount) {
        code = tr_rst_a17(msg, sizeof(msg), opts.RestartId);
        goto answer;
    }
    rec_read(c);
    tr_copy(q->Id, gw.N[d].Id, sizeof(q->Id));
    tr_copy(q->Name, dn_name(&gw.N[d]), sizeof(q->Name));
    r = rst_checks(c, why, sizeof(why));
    if ((r == TR_RST_NEED_ADMIN && opts.Result) ||
        (r != TR_RST_OK && r != TR_RST_NEED_ADMIN)) {
        code = rst_refuse(q->Id, q->Name, why, msg, sizeof(msg));
        goto answer;
    }
    if (rst_collect(q->Id, q, why, sizeof(why)) != 0) {
        code = rst_refuse(q->Id, q->Name, why, msg, sizeof(msg));
        goto answer;
    }
    if (opts.Confirmed && strcmp(q->Digest, opts.ConfirmedDigest) != 0) {
        tr_rst_r9(why, sizeof(why), q->Name);
        code = rst_refuse(q->Id, q->Name, why, msg, sizeof(msg));
        goto answer;
    }
    if (!opts.Confirmed) {
        int mode = r == TR_RST_NEED_ADMIN && envMajor == 5 ? TR_RST_MODE_RUNAS
                   : !ej_is_admin() ? TR_RST_MODE_SHIELD : TR_RST_MODE_PLAIN;
        if (!rst_confirm(NULL, q, mode)) {
            tr_copy(msg, "Cancelled; nothing was restarted.", sizeof(msg));
            code = INST_EXIT_REFUSED;
            goto answer;
        }
        if (mode != TR_RST_MODE_PLAIN) {
            code = rst_elev_run(NULL, q, msg, sizeof(msg));
            goto answer;
        }
    }
    if (!ej_is_admin()) {
        code = rst_refuse(q->Id, q->Name, TR_RST_R1, msg, sizeof(msg));
    } else {
        code = rst_call(q, msg, sizeof(msg), 0, &changed);
    }
answer:
    if (q != NULL) {
        rst_free(q);
        free(q);
    }
    if (opts.Result) {
        (void)elev_child_answer(code, msg);
        return code;
    }
    if (!quit_asked() && msg[0] != '\0') {
        say_titled(msg, code != INST_EXIT_DONE,
                   code == INST_EXIT_DONE ? TR_RST_B1 : TR_RST_B2);
    }
    return code;
}

static const struct {
    UINT Id;
    DWORD Flag;
} viewMenu[] = {
    { IDM_V_TB, TR_V_TB },
    { IDM_V_USB, TR_V_USB },
    { IDM_V_WINUSB, TR_V_WINUSB },
    { IDM_V_EMPTY, TR_V_EMPTY },
    { IDM_V_DESC, TR_V_DESC },
    { IDM_V_BEHIND, TR_V_BEHIND },
    { IDM_V_AUTO, TR_V_AUTO }
};

static void init_menu(HMENU m)
{
    int i;
    int sel = tree_selected();
    int u = unit_of_node(sel);

    for (i = 0; i < (int)(sizeof(viewMenu) / sizeof(viewMenu[0])); i++) {
        CheckMenuItem(m, viewMenu[i].Id,
                      MF_BYCOMMAND | ((viewFlags & viewMenu[i].Flag) ? MF_CHECKED
                                                                    : MF_UNCHECKED));
    }
    EnableMenuItem(m, IDM_SAVE, MF_BYCOMMAND |
                   (colWindowProcess == NULL ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(m, IDM_EJECT, MF_BYCOMMAND |
                                     (u >= 0 && (usb_port_device(u) ? usb_why(u) == NULL
                                                               : ej_offered(u))
                                          ? MF_ENABLED : MF_GRAYED));
    if (GetMenuState(m, IDM_LOGIN, MF_BYCOMMAND) != (UINT)-1) {
        login_item(m, 0);
    }
    if (GetMenuState(m, IDM_RMWARN, MF_BYCOMMAND) != (UINT)-1) {
        warn_item(m, 0);
    }
    if (GetMenuState(m, IDM_FAST, MF_BYCOMMAND) != (UINT)-1) {
        fast_item(m, 0);
    }
    if (GetMenuState(m, IDM_FAST_WIN, MF_BYCOMMAND) != (UINT)-1) {
        fast_win_item(m, 0);
    }
    if (GetMenuState(m, IDM_RESTART, MF_BYCOMMAND) != (UINT)-1) {
        int c = sel >= 0 && tn[sel].Kind == K_CTRL ? tn[sel].A : -1;
        EnableMenuItem(m, IDM_RESTART, MF_BYCOMMAND |
                       (rst_offered(c) && !rst_blocked(c) ? MF_ENABLED
                                                         : MF_GRAYED));
    }
    EnableMenuItem(m, IDM_PROPS, MF_BYCOMMAND |
                                     (envNt && sel >= 0 && tn[sel].Dn >= 0
                                          ? MF_ENABLED : MF_GRAYED));
}

static void open_window(void);
static void quit_all(void);

static int command(HWND w, UINT id)
{
    int i;

    for (i = 0; i < (int)(sizeof(viewMenu) / sizeof(viewMenu[0])); i++) {
        if (viewMenu[i].Id == id) {
            viewFlags ^= viewMenu[i].Flag;
            settings_save();
            if (viewMenu[i].Flag == TR_V_DESC) {
                show_details();
            } else if (viewMenu[i].Flag != TR_V_AUTO) {
                refresh_window();
            }
            return 1;
        }
    }
    switch (id) {
    case IDM_REFRESH:
        refresh_window();
        return 1;
    case IDM_LOGIN:
        login_set(!login_on());
        return 1;
    case IDM_RMWARN:
        warn_set(!warn_on());
        return 1;
    case IDM_FAST:
        fast_toggle();
        return 1;
    case IDM_FAST_WIN:
        fast_win_toggle();
        return 1;
    case IDM_LEVEL:
        level_dialog(w, lv_driver_of_node(tree_selected()));
        return 1;
    case IDM_SETTINGS: {
        int sel = tree_selected();
        int lvd = lv_driver_of_node(sel);
        /* An rdcuehci controller opens its own tab (design record 0255;
         * while rdcuehci had no rows it opened as from the View menu). */
        if (lvd < 0 && sel >= 0 && set_uas_node(sel)) {
            settings_dialog(w, TRS_TAB_USB, tn[sel].Dn);
            return 1;
        }
        settings_dialog(w, lvd < 0 ? -1 : lvd == TR_LV_XHCICM ? TRS_TAB_CM
                                    : lvd == TR_LV_EHCI ? TRS_TAB_EHCI
                                                        : TRS_TAB_USB,
                        lvd >= 0 && sel >= 0 ? tn[sel].Dn : -1);
        return 1;
    }
    case IDM_SAVE:
        save_report_dialog();
        return 1;
    case IDM_SNAPSHOT:
        save_snapshot_dialog();
        return 1;
    case IDM_ACPI:
        save_acpi_dialog();
        return 1;
    case IDM_EXIT:
        quit_all();
        return 1;
    case IDM_COPY:
        copy_details();
        return 1;
    case IDM_SELALL:
        SetFocus(hEdit);
        SendMessageA(hEdit, EM_SETSEL, 0, -1);
        return 1;
    case IDM_EJECT: {
        int u = unit_of_node(tree_selected());
        if (u >= 0) {
            ej_unit(w, u, 0);
            refresh_window();
        }
        return 1;
    }
    case IDM_PROPS:
        properties(tree_selected());
        return 1;
    case IDM_RESTART: {
        int sel = tree_selected();
        if (sel >= 0 && tn[sel].Kind == K_CTRL) {
            rst_ui(w, tn[sel].A, 0);
        }
        return 1;
    }
    case IDM_ABOUT:
        about(w);
        return 1;
    }
    return 0;
}

static void tree_context(HWND w, POINT p)
{
    HMENU bar = GetMenu(w);

    if (bar != NULL) {
        HMENU action = GetSubMenu(bar, 3);
        /* A controller's or an NHI's menu also opens its
         * driver's logging level (section 7.5). */
        int lvd = lv_driver_of_node(tree_selected());
        int uas = set_uas_node(tree_selected());
        init_menu(action);
        if (uas && lvd < 0) {
            /* A UAS drive's own two values (task 49.38). */
            AppendMenuA(action, MF_SEPARATOR, 0, NULL);
            AppendMenuA(action, MF_STRING, IDM_SETTINGS,
                        "Setti&ngs...");
        }
        if (lvd >= 0) {
            AppendMenuA(action, MF_SEPARATOR, 0, NULL);
            AppendMenuA(action, MF_STRING, IDM_LEVEL,
                        "Logging le&vel...");
            /* rdcuehci's own tab where its controllers' driver keys are
             * found (design record 0255; not on NT 3.5 to 4.0). */
            if (lvd != TR_LV_EHCI || lv_any_device(TR_LV_EHCI)) {
                AppendMenuA(action, MF_STRING, IDM_SETTINGS,
                            "Setti&ngs...");
            }
        }
        TrackPopupMenu(action, TPM_RIGHTBUTTON, p.x, p.y, 0, w, NULL);
        if (uas && lvd < 0) {
            DeleteMenu(action, IDM_SETTINGS, MF_BYCOMMAND);
            DeleteMenu(action, GetMenuItemCount(action) - 1,
                       MF_BYPOSITION);
        }
        if (lvd >= 0) {
            DeleteMenu(action, IDM_SETTINGS, MF_BYCOMMAND);
            DeleteMenu(action, IDM_LEVEL, MF_BYCOMMAND);
            DeleteMenu(action, GetMenuItemCount(action) - 1,
                       MF_BYPOSITION);
        }
    }
}

#ifdef RDCU_TREE_EARLY
/* The NT 3.1 list box predates LB_ITEMFROMPOINT. Its rows are fixed-height. */
static int early_tree_message(const MSG *msg)
{
    int action;
    int row;
    RECT rc;
    POINT p;

    if (hTree == NULL || msg->hwnd != hTree) {
        return 0;
    }
    if (msg->message == WM_RBUTTONUP) {
        int top = (int)SendMessageA(hTree, LB_GETTOPINDEX, 0, 0);
        int height = (int)SendMessageA(hTree, LB_GETITEMHEIGHT, 0, 0);
        p.x = (short)LOWORD(msg->lParam);
        p.y = (short)HIWORD(msg->lParam);
        GetClientRect(hTree, &rc);
        if (top >= 0 && height > 0 && PtInRect(&rc, p)) {
            row = top + p.y / height;
            if (row < earlyRowCount) {
                SendMessageA(hTree, LB_SETCURSEL, row, 0);
                show_details();
            }
        }
        ClientToScreen(hTree, &p);
        tree_context(hMain, p);
        return 1;
    }
    /* The character path also handles Plus and Minus on non-US keyboards. */
    if (msg->message == WM_CHAR && (msg->wParam == '+' || msg->wParam == '-')) {
        action = msg->wParam == '+' ? TR_TREE_EXPAND : TR_TREE_COLLAPSE;
        early_fill_rows(tr_tree_step(earlyNodes, tree_selected(), action));
        return 1;
    }
    if (msg->message != WM_KEYDOWN &&
        !(msg->message == WM_SYSKEYDOWN && msg->wParam == VK_F10)) {
        return 0;
    }
    switch (msg->wParam) {
    case VK_APPS:
    case VK_F10:
        if (msg->wParam == VK_F10 && GetKeyState(VK_SHIFT) >= 0) {
            return 0;
        }
        row = (int)SendMessageA(hTree, LB_GETCURSEL, 0, 0);
        p.x = 0;
        p.y = 0;
        if (row >= 0 && SendMessageA(hTree, LB_GETITEMRECT, row, (LPARAM)&rc)
                        != LB_ERR) {
            p.y = rc.bottom;
        }
        ClientToScreen(hTree, &p);
        tree_context(hMain, p);
        return 1;
    case VK_RETURN:
        properties(tree_selected());
        return 1;
    case VK_LEFT:
        action = TR_TREE_LEFT;
        break;
    case VK_RIGHT:
        action = TR_TREE_RIGHT;
        break;
    case VK_ADD:
        action = TR_TREE_EXPAND;
        break;
    case VK_SUBTRACT:
        action = TR_TREE_COLLAPSE;
        break;
    default:
        return 0;
    }
    early_fill_rows(tr_tree_step(earlyNodes, tree_selected(), action));
    return 1;
}
#endif

static LRESULT CALLBACK main_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
#ifdef RDCU_TREE_EARLY
        hTree = CreateWindowExA(0, "LISTBOX", "",
                                WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER |
                                    WS_VSCROLL | WS_HSCROLL | LBS_NOTIFY |
                                    LBS_NOINTEGRALHEIGHT,
                                0, 0, 10, 10, w, (HMENU)1, hInst, NULL);
#else
        hTree = CreateWindowExA(WS_EX_CLIENTEDGE, WC_TREEVIEWA, "",
                                WS_CHILD | WS_VISIBLE | WS_TABSTOP | TVS_HASLINES |
                                    TVS_LINESATROOT | TVS_HASBUTTONS |
                                    TVS_SHOWSELALWAYS,
                                0, 0, 10, 10, w, (HMENU)1, hInst, NULL);
#endif
        hEdit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "",
                                WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL |
                                    WS_HSCROLL | ES_MULTILINE | ES_READONLY |
                                    ES_AUTOVSCROLL | ES_AUTOHSCROLL,
                                0, 0, 10, 10, w, (HMENU)2, hInst, NULL);
        hStatus = CreateWindowExA(0, STATUSCLASSNAMEA, "",
                                  WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, 0, 0, 0, 0,
                                  w, (HMENU)3, hInst, NULL);
#ifdef RDCU_TREE_EARLY
        statusStatic = hStatus == NULL;
        if (statusStatic) {
            hStatus = CreateWindowExA(0, "STATIC", "",
                                      WS_CHILD | WS_VISIBLE | SS_LEFTNOWORDWRAP,
                                      0, 0, 0, 0, w, (HMENU)3, hInst, NULL);
        }
        SendMessageA(hTree, WM_SETFONT, (WPARAM)hFixed, 0);
#else
        SendMessageA(hTree, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), 0);
#endif
        SendMessageA(hEdit, WM_SETFONT, (WPARAM)hFixed, 0);
        SendMessageA(hEdit, EM_LIMITTEXT, 0, 0);
        return 0;
    case WM_SIZE:
        layout();
        return 0;
    case WM_SETCURSOR:
        if ((HWND)wp == w && LOWORD(lp) == HTCLIENT) {
            POINT p;
            GetCursorPos(&p);
            ScreenToClient(w, &p);
            if (p.x >= drawnSplit && p.x < drawnSplit + 4) {
                SetCursor(LoadCursor(NULL, IDC_SIZEWE));
                return TRUE;
            }
        }
        break;
    case WM_LBUTTONDOWN:
        if ((short)LOWORD(lp) >= drawnSplit - 2 &&
            (short)LOWORD(lp) < drawnSplit + 6) {
            dragging = 1;
            SetCapture(w);
        }
        return 0;
    case WM_MOUSEMOVE:
        if (dragging) {
            RECT rc;
            int x = (short)LOWORD(lp);
            GetClientRect(w, &rc);
            if (x > rc.right - 60) {
                x = rc.right - 60;
            }
            if (x < 60) {
                x = 60;
            }
            splitX = x;
            layout();
        }
        return 0;
    case WM_LBUTTONUP:
        if (dragging) {
            dragging = 0;
            ReleaseCapture();
            settings_save();
        }
        return 0;
    case WM_INITMENUPOPUP:
        init_menu((HMENU)wp);
        return 0;
    case WM_COMMAND:
#ifdef RDCU_TREE_EARLY
        if ((HWND)lp == hTree) {
            if (HIWORD(wp) == LBN_SELCHANGE) {
                show_details();
            } else if (HIWORD(wp) == LBN_DBLCLK) {
                early_fill_rows(tr_tree_step(earlyNodes, tree_selected(),
                                             TR_TREE_TOGGLE));
            }
            return 0;
        }
#endif
        if (command(w, LOWORD(wp))) {
            return 0;
        }
        break;
#ifndef RDCU_TREE_EARLY
    case WM_NOTIFY: {
        NMHDR *nh = (NMHDR *)lp;
        if (nh->hwndFrom == hTree) {
            if (nh->code == TVN_SELCHANGEDA || nh->code == TVN_SELCHANGEDW) {
                show_details();
            } else if (nh->code == NM_RCLICK) {
                TVHITTESTINFO ht;
                POINT p;
                GetCursorPos(&p);
                ht.pt = p;
                ScreenToClient(hTree, &ht.pt);
                if (TreeView_HitTest(hTree, &ht) != NULL) {
                    TreeView_SelectItem(hTree, ht.hItem);
                }
                tree_context(w, p);
                return TRUE;
            } else if (nh->code == NM_RETURN) {
                properties(tree_selected());
                return TRUE;
            }
        }
        break;
    }
#endif
    case WM_CLOSE: {
        WINDOWPLACEMENT wpl;
        memset(&wpl, 0, sizeof(wpl));
        wpl.length = sizeof(wpl);
        if (GetWindowPlacement(w, &wpl)) {
            winRect = wpl.rcNormalPosition;
            haveWinRect = 1;
        }
        settings_save();
        DestroyWindow(w);
        return 0;
    }
    case WM_DESTROY:
        usb_eject_window_closed();
        hMain = NULL;
        hTree = NULL;
        hEdit = NULL;
        hStatus = NULL;
        if (hTray == NULL || !iconAdded) {
            /* No icon to come back from: the program ends with its window. */
            quit_all();
        }
        return 0;
    }
    return DefWindowProcA(w, msg, wp, lp);
}

/* MONITORINFO and the two monitor routines, which MSVC 6.0's headers keep
 * behind WINVER 0x0500 and Windows 95 does not export: looked up at run
 * time. */
typedef struct _TR_MONINFO {
    DWORD cbSize;
    RECT rcMonitor;
    RECT rcWork;
    DWORD dwFlags;
} TR_MONINFO;
typedef HANDLE (WINAPI *PFN_MONFROMRECT)(LPCRECT, DWORD);
typedef BOOL (WINAPI *PFN_MONINFO)(HANDLE, TR_MONINFO *);
typedef BOOL (WINAPI *PFN_SETPLACEMENT)(HWND, const WINDOWPLACEMENT *);
#define TR_MONITOR_DEFAULTTONULL     0x00000000UL
#define TR_MONITOR_DEFAULTTONEAREST  0x00000002UL

/* The work area of the monitor `flags` picks for r (MonitorFromRect), or
 * the primary monitor's where the monitor routines are missing. 0 when
 * none is read: with TR_MONITOR_DEFAULTTONULL, r on no monitor. */
static int work_area(const RECT *r, DWORD flags, RECT *wa)
{
    HMODULE u32 = GetModuleHandleA("user32.dll");
    PFN_MONFROMRECT fromRect = (PFN_MONFROMRECT)proc(u32, "MonitorFromRect");
    PFN_MONINFO info = (PFN_MONINFO)proc(u32, "GetMonitorInfoA");
    TR_MONINFO mi;
    HANDLE m;

    if (fromRect == NULL || info == NULL) {
        return SystemParametersInfoA(SPI_GETWORKAREA, 0, wa, 0) != 0;
    }
    m = fromRect(r, flags);
    if (m == NULL) {
        return 0;
    }
    memset(&mi, 0, sizeof(mi));
    mi.cbSize = sizeof(mi);
    if (!info(m, &mi)) {
        return 0;
    }
    *wa = mi.rcWork;
    return 1;
}

/* The saved place of the main window is the normal position
 * GetWindowPlacement gave, in workspace coordinates, so it goes back
 * through SetWindowPlacement in the same ones. A monitor removed since, or
 * a smaller screen, can leave the title bar where no mouse reaches: then
 * the window is moved, and shrunk where it must be, into the work area of
 * the nearest monitor (the primary's where the monitor routines are
 * missing). SetWindowPlacement is looked up at run time, as the monitor
 * routines are, so the import table holds no name the 98 SE baseline
 * (xhcitr-imports.allow) does not; without it the window keeps the
 * default place. */
static void place_window(HWND w)
{
    PFN_SETPLACEMENT setPlacement =
        (PFN_SETPLACEMENT)proc(GetModuleHandleA("user32.dll"), "SetWindowPlacement");
    WINDOWPLACEMENT wpl;
    RECT r;
    RECT bar;
    RECT wa;
    RECT on;
    int cap;
    int cx;
    int cy;
    int x;
    int y;

    memset(&wpl, 0, sizeof(wpl));
    wpl.length = sizeof(wpl);
    if (setPlacement == NULL || !GetWindowPlacement(w, &wpl)) {
        return;
    }
    wpl.flags = 0;
    wpl.showCmd = SW_HIDE;
    wpl.rcNormalPosition = winRect;
    if (!setPlacement(w, &wpl) || !GetWindowRect(w, &r)) {
        return;
    }
    cap = GetSystemMetrics(SM_CYCAPTION) + GetSystemMetrics(SM_CYFRAME);
    bar = r;
    bar.bottom = r.top + cap;
    if (work_area(&bar, TR_MONITOR_DEFAULTTONULL, &wa) &&
        IntersectRect(&on, &bar, &wa) && on.right - on.left >= 64 &&
        on.bottom - on.top >= cap / 2) {
        return;
    }
    if (!work_area(&r, TR_MONITOR_DEFAULTTONEAREST, &wa)) {
        return;
    }
    cx = r.right - r.left;
    cy = r.bottom - r.top;
    if (cx > wa.right - wa.left) {
        cx = wa.right - wa.left;
    }
    if (cy > wa.bottom - wa.top) {
        cy = wa.bottom - wa.top;
    }
    x = r.left;
    y = r.top;
    if (x + cx > wa.right) {
        x = wa.right - cx;
    }
    if (y + cy > wa.bottom) {
        y = wa.bottom - cy;
    }
    if (x < wa.left) {
        x = wa.left;
    }
    if (y < wa.top) {
        y = wa.top;
    }
    SetWindowPos(w, NULL, x, y, cx, cy, SWP_NOZORDER | SWP_NOACTIVATE);
}

static void open_window(void)
{
    int cx = 820;
    int cy = 560;
    RECT wa;

    if (hMain != NULL) {
        ShowWindow(hMain, SW_RESTORE);
        SetForegroundWindow(hMain);
        return;
    }
    if (SystemParametersInfoA(SPI_GETWORKAREA, 0, &wa, 0)) {
        if (cx > wa.right - wa.left) {
            cx = wa.right - wa.left;
        }
        if (cy > wa.bottom - wa.top) {
            cy = wa.bottom - wa.top;
        }
    }
    hMain = CreateWindowExA(0, "RdcuTrMain", TR_MAIN_TITLE,
                            WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                            CW_USEDEFAULT, CW_USEDEFAULT, cx, cy,
                            NULL, LoadMenuA(hInst, MAKEINTRESOURCEA(IDR_MENU)),
                            hInst, NULL);
    if (hMain == NULL) {
        return;
    }
    if (haveWinRect) {
        place_window(hMain);
    }
    firstBuild = 1;
    ShowWindow(hMain, SW_SHOWNORMAL);
    UpdateWindow(hMain);
    refresh_window();
    SetFocus(hTree);
}

/* ======================================================================== */
/* The tray (record 25 section 7)                                            */
/* ======================================================================== */

static void tray_tip(TR_NID *n)
{
    char tip[400];

    if (trayRedOn) {
        tr_copy(n->szTip, trayRedTip, shellV5 ? sizeof(n->szTip) : 64);
        return;
    }
    if (!shellV5 && lastEvent[0] != '\0') {
        tr_sprintf(tip, sizeof(tip), "RDC USB Tree: %d TB/USB4 - %s",
                   tbDevices, lastEvent);
    } else {
        tr_sprintf(tip, sizeof(tip), "RDC USB Tree: %d Thunderbolt/USB4 device%s",
                   tbDevices, tr_plural(tbDevices));
    }
    tr_copy_lead(n->szTip, tip, shellV5 ? sizeof(n->szTip) : 64, label_lead);
}

static void tray_add(void)
{
    TR_NID n;

    memset(&n, 0, sizeof(n));
    n.cbSize = shellV5 ? TR_NID_V2 : TR_NID_V1;
    n.hWnd = hTray;
    n.uID = 1;
    n.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    n.uCallbackMessage = WM_TRAYICON;
    /* In the colour tray_red last chose: an Explorer restart re-adds it
     * as it was (record 25 section 7.2.1 item 5). */
    n.hIcon = (trayRedOn && hIconRedSmall != NULL) ? hIconRedSmall : hIconSmall;
    tray_tip(&n);
    iconAdded = Shell_NotifyIconA(NIM_ADD, (PNOTIFYICONDATAA)&n) != 0;
    if (iconAdded && shellV5) {
        TR_NID_VERSION(n) = 3;
        trayV3 = Shell_NotifyIconA(NIM_SETVERSION, (PNOTIFYICONDATAA)&n) != 0;
    }
}

static void tray_update(void)
{
    TR_NID n;

    if (!iconAdded) {
        return;
    }
    memset(&n, 0, sizeof(n));
    n.cbSize = shellV5 ? TR_NID_V2 : TR_NID_V1;
    n.hWnd = hTray;
    n.uID = 1;
    n.uFlags = NIF_TIP;
    tray_tip(&n);
    Shell_NotifyIconA(NIM_MODIFY, (PNOTIFYICONDATAA)&n);
}

/* 98 SE: the icon's tooltip after a long hover (task 43.72, tr_hover_poll):
 * the hover, the point of its last move, and whether one of the tray's
 * menus is up (its modal loop runs the poll's timer). */
static TR_HOVER trayHover;
static POINT trayHoverPt;
static int trayInMenu;

static void tray_remove(void);

/* The poll's half: the pointer away from the icon after a hover whose
 * tooltip timed out, and the icon added again so that its tooltip shows
 * again. Shell 5.0 and later (ME, 2000 and later) are not touched. */
static void tray_hover_poll(void)
{
    POINT p;
    int away;

    if (shellV5 || !iconAdded || trayInMenu || !trayHover.On) {
        return;
    }
    GetCursorPos(&p);
    away = p.x - trayHoverPt.x > GetSystemMetrics(SM_CXSMICON) ||
           trayHoverPt.x - p.x > GetSystemMetrics(SM_CXSMICON) ||
           p.y - trayHoverPt.y > GetSystemMetrics(SM_CYSMICON) ||
           trayHoverPt.y - p.y > GetSystemMetrics(SM_CYSMICON);
    if (!away) {
        /* A short jump off the taskbar's edge: out of the notification
         * area at all is away too. */
        HWND bar = FindWindowA("Shell_TrayWnd", NULL);
        HWND nfy = bar != NULL ? FindWindowExA(bar, NULL, "TrayNotifyWnd", NULL)
                               : NULL;
        RECT r;
        if (nfy != NULL && GetWindowRect(nfy, &r) && !PtInRect(&r, p)) {
            away = 1;
        }
    }
    if (tr_hover_poll(&trayHover, GetTickCount(), away, GetDoubleClickTime(),
                      TRAY_POLL_MS)) {
        tray_remove();
        tray_add();
    }
}

static void tray_remove(void)
{
    TR_NID n;

    if (!iconAdded) {
        return;
    }
    memset(&n, 0, sizeof(n));
    n.cbSize = shellV5 ? TR_NID_V2 : TR_NID_V1;
    n.hWnd = hTray;
    n.uID = 1;
    Shell_NotifyIconA(NIM_DELETE, (PNOTIFYICONDATAA)&n);
    iconAdded = 0;
}

/* fast: the "can run faster" notice, whose click opens the list. The
 * shell's messages name no balloon, and one sent while another is up may
 * replace it or wait behind it, so the kind on the screen is the one the
 * last NIN_BALLOONSHOW saw sent (fastKind, tr_bkind_step; task 43.72);
 * 98 SE's pop-up queues its notices, so there the notice carries its own
 * id (TRAY_POP_FAST), which its click reports. */
#define TRAY_POP_FAST   2
#define TRAY_POP_DRIVE  3       /* the USB drive notice's (section 7.8)     */
#define TRAY_POP_QS     16      /* 16 and on: the quick saves', by folder slot */
/* Whether the last tray_balloon_send was taken: the icon there and the
 * shell's call accepted, or on 98 SE the tool's own pop-up ready (task
 * 49.43: a held port's announcement stays owed until it is). */
static int balloonSentOk;

/* The balloon itself; 1 when the shell's was asked for. */
static int tray_balloon_send(const char *title, const char *text, int warn,
                             int kind)
{
    TR_NID n;
    int fast = kind == TRAY_BK_FAST;

    tr_copy_lead(lastEvent, text, sizeof(lastEvent), label_lead);
    balloonSentOk = 0;
    if (!iconAdded) {
        return 0;
    }
    /* A queued drive notice waits the gap after any balloon, a drive
     * balloon and its re-send included (section 7.8 item 8); another
     * kind ends the drive balloon's re-send watch. */
    storHaveOther = 1;
    storOtherAt = GetTickCount();
    if (kind != TRAY_BK_DRIVE) {
        (void)tr_bsend_step(&storSend, TR_BE_OTHER, storOtherAt, 0);
    }
    /* Task 50.7: and the hold notice's, a re-send it owed included. */
    if (kind != TRAY_BK_HOLD) {
        (void)tr_bsend_step(&holdSend, TR_BE_OTHER, storOtherAt, 0);
        holdOwed = 0;
    }
    if (!shellV5) {
        tray_update();
        balloonSentOk = tr_pop_ready(hTray);
        /* 98 SE: the tool's own pop-up in the balloon's place (record 25
         * section 16). */
        tr_pop_show(hTray, WM_TRAYICON,
                    fast ? TRAY_POP_FAST
                         : kind == TRAY_BK_DRIVE ? TRAY_POP_DRIVE
                         : qsSending && !warn
                               ? TRAY_POP_QS + (qsDirN - 1) % QS_DIRS
                                     : 1,
                    title, text,
                    warn ? TR_POP_WARNING : TR_POP_INFO);
        return 0;
    }
    memset(&n, 0, sizeof(n));
    n.cbSize = TR_NID_V2;
    n.hWnd = hTray;
    n.uID = 1;
    n.uFlags = NIF_INFO;
    tr_copy(n.szInfo, text, sizeof(n.szInfo));
    tr_copy(n.szInfoTitle, title, sizeof(n.szInfoTitle));
    TR_NID_VERSION(n) = 10000;
    n.dwInfoFlags = warn ? NIIF_WARNING : NIIF_INFO;
    if (balloonNoSound) {
        n.dwInfoFlags |= 0x10UL;            /* NIIF_NOSOUND (shell 6.0) */
    }
    balloonSentOk = Shell_NotifyIconA(NIM_MODIFY, (PNOTIFYICONDATAA)&n) != 0;
    tr_bkind_step(&fastKind, fast ? TR_BE_SENT : TR_BE_OTHER);
    tr_bkind_step(&qsKind, qsSending && kind != TRAY_BK_DRIVE ? TR_BE_SENT
                                                             : TR_BE_OTHER);
    tr_bkind_step(&storKind, kind == TRAY_BK_DRIVE ? TR_BE_SENT : TR_BE_OTHER);
    tr_bkind_step(&holdKind, kind == TRAY_BK_HOLD ? TR_BE_SENT : TR_BE_OTHER);
    return 1;
}

/* The icon's balloon taken away, shown or queued (NIF_INFO, empty szInfo;
 * Shell_NotifyIcon's documented removal). Shell 5.0 and later only. */
static void tray_balloon_clear(void)
{
    TR_NID n;

    if (!iconAdded || !shellV5) {
        return;
    }
    memset(&n, 0, sizeof(n));
    n.cbSize = TR_NID_V2;
    n.hWnd = hTray;
    n.uID = 1;
    n.uFlags = NIF_INFO;
    Shell_NotifyIconA(NIM_MODIFY, (PNOTIFYICONDATAA)&n);
    tr_bkind_step(&fastKind, TR_BE_DROP);
    tr_bkind_step(&qsKind, TR_BE_DROP);
    tr_bkind_step(&storKind, TR_BE_DROP);
    tr_bkind_step(&holdKind, TR_BE_DROP);
}

/* A balloon with new text: the notice's is watched until the shell shows
 * it (item 9); any other replaces it, and the notice's is then not owed. */
static void tray_balloon_as(const char *title, const char *text, int warn,
                            int kind)
{
    if (tray_balloon_send(title, text, warn, kind)) {
        (void)tr_bsend_step(&fastSend,
                            kind == TRAY_BK_FAST ? TR_BE_SENT : TR_BE_OTHER,
                            GetTickCount(), 0);
        if (kind == TRAY_BK_FAST) {
            fastSentAt = GetTickCount();
        } else if (kind == TRAY_BK_DRIVE) {
            (void)tr_bsend_step(&storSend, TR_BE_SENT, GetTickCount(), 0);
        } else if (kind == TRAY_BK_HOLD) {
            (void)tr_bsend_step(&holdSend, TR_BE_SENT, GetTickCount(), 0);
        }
    }
}

static void tray_balloon(const char *title, const char *text, int warn)
{
    tray_balloon_as(title, text, warn, TRAY_BK_OTHER);
}

/* ---- the red icon (record 25 section 7.2.1, task 43.57) ------------------ */

/* 43.27's set, handed over (section 7.2.1 item 2): each device of it that
 * is red - TR_RED_SLOW3 for TR_FW_PORT2, HUB2, HUB1, HUB3 and WIN2,
 * TR_RED_SLOW2
 * for TR_FW_HUBFS, never TR_FW_LINK - with its name and its port's tree
 * key, and only while 43.27's notice is in force. The model's ports read
 * as fast_scan read them, with no request sent (the device_qualifier
 * answers are the ones the scan settled). */
static int red_slow(TR_REDDEV *dev, char (*keys)[TR_RED_KEY], int cap)
{
    int n = 0;
    int k;

    if (!fastOn) {
        return 0;
    }
    for (k = 0; k < upCount && n < cap; k++) {
        TR_FAST f;
        if (!fast_port(k, &f, 0)) {
            continue;
        }
        if (f.Where == TR_FW_HUBFS) {
            dev[n].Kind = TR_RED_SLOW2;
        } else if (f.Where == TR_FW_PORT2 || f.Where == TR_FW_HUB2 ||
                   f.Where == TR_FW_HUB1 || f.Where == TR_FW_HUB3 ||
                   f.Where == TR_FW_WIN2) {
            dev[n].Kind = TR_RED_SLOW3;
        } else {
            continue;
        }
        fast_name(k, dev[n].Name, sizeof(dev[n].Name));
        /* build_usb's key for the port's node. */
        tr_key(keys[n], TR_RED_KEY, "U", uc[up[k].Ctrl].DrvKey, up[k].Path);
        n++;
    }
    return n;
}

/* Every listed xhci98 controller's failed flag (section 7.2.1 item 3): the
 * query answer's header alone. One that cannot be opened or refuses the
 * request is not failed. */
static void red_hc_read(void)
{
    int c;

    redHcCount = 0;
    for (c = 0; c < ucCount && redHcCount < TR_RED_HC_MAX; c++) {
        unsigned char b[XHQ_HDR_BYTES];
        DWORD got = 0;
        HANDLE h;
        TR_REDHC *r;
        if (!uc[c].Ours) {
            continue;
        }
        r = &redHc[redHcCount];
        memset(r, 0, sizeof(*r));
        tr_copy_lead(r->Name, uc[c].Dn >= 0 && uc[c].Dn < gw.Count
                                  ? dn_name(&gw.N[uc[c].Dn]) : "",
                     sizeof(r->Name), label_lead);
        tr_key(redHcKey[redHcCount], sizeof(redHcKey[0]), "C", uc[c].DrvKey,
               uc[c].Path);
        h = open_device(uc[c].Path);
        if (h != INVALID_HANDLE_VALUE) {
            memset(b, 0, sizeof(b));
            if (DeviceIoControl(h, XHQ_IOCTL, NULL, 0, b, sizeof(b), &got, NULL) &&
                got >= XHQ_HDR_BYTES_V1 &&
                inst_get32(b, XHQ_O_MAGIC) == XHQ_MAGIC) {
                r->Failed = (inst_get32(b, XHQ_O_FLAGS) & XHQ_F_FAILED) != 0;
            }
            CloseHandle(h);
        }
        if (hMain == NULL) {
            /* The tray alone: the recovery status, which the window's
             * refresh reads otherwise (hold_read_all), so that the menu's
             * M2 for a controller stopped after repeated failures is
             * offered without the window (record 25 section 27 item 10).
             * The poll that calls this does not run during a restart. */
            rec_read(c);
        }
        redHcCount++;
    }
}

/* The window opened on the tree node of key (section 7.2.1 item 7): read
 * again once when its model does not hold it; the top node when even that
 * one does not. */
static void open_window_at(const char *want)
{
    char key[TR_RED_KEY];
    int pass;
    int i;

    /* A copy: opening the window refreshes the model, and tray_red with
     * it, which may rewrite trayRedKey. */
    tr_copy(key, want != NULL ? want : "", sizeof(key));
    open_window();
    if (hMain == NULL) {
        return;
    }
    for (pass = 0; pass < 2 && key[0] != '\0'; pass++) {
        for (i = 0; i < tnCount; i++) {
            if (strcmp(tn[i].Key, key) == 0
#ifndef RDCU_TREE_EARLY
                && tn[i].Item != NULL
#endif
                ) {
                tree_select_shown(i);
                return;
            }
        }
        if (pass == 0) {
            refresh_window();
        }
    }
    /* Not in the tree (a view setting may hide its branch): the top node,
     * rather than whatever the refresh kept selected. */
    for (i = 0; i < tnCount; i++) {
        if (strcmp(tn[i].Key, "R:root") == 0
#ifndef RDCU_TREE_EARLY
            && tn[i].Item != NULL
#endif
            ) {
            tree_select_shown(i);
            return;
        }
    }
}

/* The one place the red state is applied (section 7.2.1 item 5): decided
 * by tr_red_state over the poll's last snapshot, the controllers' flags
 * and 43.27's set; one NIM_MODIFY when the colour or the tooltip changed. */
static void tray_red(void)
{
    static TR_REDDEV dev[TR_RED_DEV_MAX];
    static char devKey[TR_RED_DEV_MAX][TR_RED_KEY];
    TR_RED_IN in;
    TR_RED r;
    TR_NID n;
    char tip[128];
    char item[128];
    char key[TR_RED_KEY];
    int on;
    int k;
    int i;

    memset(&in, 0, sizeof(in));
    in.Snap = &snapOld;
    in.Stage = snapOld.Stage;
    in.Hc = redHc;
    in.HcCount = redHcCount;
    in.Dev = dev;
    in.DevCount = red_slow(dev, devKey, TR_RED_DEV_MAX);
    tr_red_state(&in, &r);
    on = r.Count > 0;
    tip[0] = '\0';
    item[0] = '\0';
    key[0] = '\0';
    if (on) {
        tr_red_tip(&in, &r, shellV5, label_lead, tip,
                   shellV5 ? sizeof(tip) : 64);
        tr_red_tip(&in, &r, 0, label_lead, item, sizeof(item));
        if (r.Kind == TR_RED_HC && r.Nhi) {
            for (k = 0; k < nhiCount; k++) {
                if (inst_fnv1a(INST_FNV_START, (const unsigned char *)nhi[k].Id,
                               strlen(nhi[k].Id)) == snapOld.NhiKey[r.Index]) {
                    tr_key(key, sizeof(key), "N", nhi[k].Id, NULL);
                }
            }
        } else if (r.Kind == TR_RED_HC) {
            tr_copy(key, redHcKey[r.Index], sizeof(key));
        } else if (r.Kind == TR_RED_WAIT) {
            const TR_SROUTER *e = &snapOld.R[r.Index];
            for (k = 0; k < nhiCount; k++) {
                if (inst_fnv1a(INST_FNV_START, (const unsigned char *)nhi[k].Id,
                               strlen(nhi[k].Id)) == e->Nhi) {
                    /* router_key's form for an ICM entry. */
                    tr_sprintf(key, sizeof(key), "T:%s:%08lX:i%08lX.%08lX.%08lX",
                               nhi[k].Id, (unsigned long)e->EpochLo,
                               (unsigned long)e->Place, (unsigned long)e->Ids,
                               (unsigned long)e->ShortId);
                }
            }
        } else {
            tr_copy(key, devKey[r.Index], sizeof(key));
        }
    }
    tr_copy(trayRedKey, key, sizeof(trayRedKey));
    /* A name's '&' doubled, so the menu shows it rather than underlining
     * the next letter. */
    for (k = 0, i = 0; item[k] != '\0' && i + 2 < (int)sizeof(trayRedMenu) - 3; k++) {
        if (item[k] == '&') {
            trayRedMenu[i++] = '&';
        }
        trayRedMenu[i++] = item[k];
    }
    tr_copy(trayRedMenu + i, "...", sizeof(trayRedMenu) - i);
    if (on == trayRedOn && strcmp(tip, trayRedTip) == 0) {
        return;
    }
    trayRedOn = on;
    tr_copy(trayRedTip, tip, sizeof(trayRedTip));
    if (!iconAdded) {
        return;
    }
    memset(&n, 0, sizeof(n));
    n.cbSize = shellV5 ? TR_NID_V2 : TR_NID_V1;
    n.hWnd = hTray;
    n.uID = 1;
    n.uFlags = NIF_ICON | NIF_TIP;
    n.hIcon = (on && hIconRedSmall != NULL) ? hIconRedSmall : hIconSmall;
    tray_tip(&n);
    Shell_NotifyIconA(NIM_MODIFY, (PNOTIFYICONDATAA)&n);
}

/* Task 49.43: the tray's watch of held ports, every HOLD_POLL_EVERY polls
 * (10 s). The reading runs on a thread of its own (a job, as the quick
 * save's), one at a time: a controller whose door is held by a recovery
 * can then keep that job waiting, never the tray. The job reads each
 * xhci98 controller listed when it started and posts the results back
 * (WM_TRHOLD); the tray feeds each location read to the announce-once
 * queue and shows at most one announcement a watch, the oldest still true,
 * as hold_notice_on says, and never within HOLD_GAP_MS of another balloon
 * of the tool's (a removal warning keeps the screen). With the
 * announcement off the queue is emptied unshown. The job and its buffer are
 * allocated and freed on the tray's thread alone (hold_read_path): a job
 * whose results cannot be posted is handed back through holdLost. */
#define HOLD_POLL_EVERY 10
#define HOLD_GAP_MS     10000
#define WM_TRHOLD       (WM_APP + 9)

typedef struct _HOLDJOB {
    int Count;
    char Path[TR_MAX_CTRL][TR_NAME_LEN];
    TR_U32 Key[TR_MAX_CTRL];
    char Name[TR_MAX_CTRL][96];
    HOLDRES Res[TR_MAX_CTRL];
    unsigned char *Buf;         /* TR_SNAP_BUFFER_BYTES, the door's      */
    TR_U32 Start;               /* holdStart: where its reading began    */
    TR_U32 Gen;                 /* holdGen when the job began            */
} HOLDJOB;

static TR_HOLDQ holdQ;
static int holdQInit;
/* The job's hand-over. Plain aligned stores, ordered by volatile: the
 * tray sets holdBusy before CreateThread and reads it only on its own
 * thread; the job thread stores holdLost and then holdBusy 2 and nothing
 * after (no InterlockedExchange: an import the x86 allowlist has no row
 * for). */
static LONG volatile holdBusy; /* 0 none, 1 a job out, 2 one lost      */
static HOLDJOB *volatile holdLost; /* the lost job, while holdBusy is 2 */
/* Counted on the tray's thread at every suspend, resume and device change;
 * the job thread loads it (a plain aligned load) as each controller's read
 * begins, and a reading across one is not used (tr_hold_reading_usable). */
static TR_U32 volatile holdEpoch;
/* Task 50.7: moved on the tray's thread whenever the hold watch is found
 * off (hold_notice_off); a job carries the value it began under, and
 * stops reading controllers, and its results are not used, once it
 * differs (a plain aligned load on the job's thread, as holdEpoch's). */
static TR_U32 volatile holdGen;
/* Where the next job starts its reading (tr_hold_rot_index), on the tray's
 * thread: one on from the last job's start, below the controllers' count. */
static TR_U32 holdStart;

static TR_U32 hold_key(int c)
{
    char key[280];

    tr_key(key, sizeof(key), "C", uc[c].DrvKey, uc[c].Path);
    return inst_fnv1a(INST_FNV_START, (const unsigned char *)key,
                      strlen(key));
}

static DWORD WINAPI hold_thread(LPVOID arg)
{
    HOLDJOB *job = (HOLDJOB *)arg;
    int i;

    for (i = 0; i < job->Count; i++) {
        job->Res[i].Epoch = holdEpoch;
        if (job->Gen != holdGen) {
            /* The watch was turned off meanwhile: no further controller
             * is opened (task 50.7). */
            job->Res[i].State = 0;
            job->Res[i].At = GetTickCount();
            continue;
        }
        (void)WaitForSingleObject(holdGate, INFINITE);
        if (rstBusy) {
            /* A restart is running: its controller, and every other, is
             * left unread this time (task 50.32). */
            job->Res[i].State = 0;
            job->Res[i].At = GetTickCount();
        } else {
            hold_read_path(job->Path[i], job->Buf, &job->Res[i]);
        }
        ReleaseMutex(holdGate);
    }
    if (hTray == NULL || !PostMessageA(hTray, WM_TRHOLD, 0, (LPARAM)job)) {
        holdLost = job;
        holdBusy = 2;
    }
    return 0;
}

static void hold_free(HOLDJOB *job)
{
    if (job != NULL) {
        free(job->Buf);
        free(job);
    }
}

/* The watch's start, from the poll: a job for the controllers listed now,
 * unless the last one has not come back. */
static void hold_poll(void)
{
    HOLDJOB *job;
    HANDLE th;
    DWORD id;
    int c;
    int ours[TR_MAX_CTRL];
    int nOurs = 0;
    int i;

    if (holdBusy == 2) {
        job = holdLost;
        holdLost = NULL;
        hold_free(job);
        holdBusy = 0;
    }
    if (holdBusy || rstBusy) {
        return;
    }
    if (holdGate == NULL) {
        holdGate = CreateMutexA(NULL, FALSE, NULL);
        if (holdGate == NULL) {
            return;
        }
    }
    job = (HOLDJOB *)calloc(1, sizeof(HOLDJOB));
    if (job == NULL) {
        return;
    }
    job->Buf = (unsigned char *)malloc(TR_SNAP_BUFFER_BYTES);
    if (job->Buf == NULL) {
        free(job);
        return;
    }
    job->Start = holdStart;
    job->Gen = holdGen;
    for (c = 0; c < ucCount && nOurs < TR_MAX_CTRL; c++) {
        if (uc[c].Ours) {
            ours[nOurs++] = c;
        }
    }
    /* Kept below the count, so the counter never wraps and the turn of
     * every controller comes within nOurs watches. */
    holdStart = nOurs > 0 ? job->Start % (TR_U32)nOurs + 1 : 0;
    /* Rotated, so a slow door elsewhere cannot age the same controller's
     * reading past TR_HOLD_FRESH_MS at every watch. */
    for (i = 0; i < nOurs; i++) {
        c = ours[tr_hold_rot_index(job->Start, nOurs, i)];
        tr_copy(job->Path[job->Count], uc[c].Path, sizeof(job->Path[0]));
        job->Key[job->Count] = hold_key(c);
        tr_copy_lead(job->Name[job->Count],
                     uc[c].Dn >= 0 && uc[c].Dn < gw.Count
                         ? dn_name(&gw.N[uc[c].Dn]) : "",
                     sizeof(job->Name[0]), label_lead);
        job->Count++;
    }
    if (job->Count == 0) {
        hold_free(job);
        return;
    }
    holdBusy = 1;
    th = CreateThread(NULL, 0, hold_thread, job, 0, &id);
    if (th == NULL) {
        hold_free(job);
        holdBusy = 0;
        return;
    }
    CloseHandle(th);
}

/* Task 50.7: the hold notice turned off: its queue emptied unshown, its
 * re-send watch dropped and a re-send it owed cleared. The tray's thread. */
static void hold_notice_off(void)
{
    TR_HQENT e;

    if (holdQInit) {
        while (tr_holdq_next(&holdQ, &e)) {
        }
        /* And what was seen: switched on again, a hold there then is new
         * to the queue and announced once. */
        tr_holdq_init(&holdQ);
    }
    (void)tr_bsend_step(&holdSend, TR_BE_DROP, GetTickCount(), 0);
    holdOwed = 0;
    holdGen++;
}

/* Whether the tray watches held ports and announces them: the user's
 * switch alone, on every Windows (owner; until then on 2000 and
 * later the removal warning's option, on 98 SE and ME always). */
static int hold_notice_on(void)
{
    return hold_watch_setting();
}

/* The job's results, on the tray's thread. */
static void hold_done(HOLDJOB *job)
{
    TR_HQENT e;
    TR_U32 i;
    TR_U32 readOk[TR_MAX_CTRL];
    TR_U32 now[TR_MAX_CTRL];
    int nOk = 0;
    int nNow = 0;
    int k;
    int c;
    char text[256];
    const HOLDRES *r;
    DWORD tick;

    if (!holdQInit) {
        tr_holdq_init(&holdQ);
        holdQInit = 1;
    }
    /* The controllers listed now, not when the job began: one removed
     * meanwhile is forgotten with its announcements, and its reading is
     * not taken. */
    for (c = 0; c < ucCount && nNow < TR_MAX_CTRL; c++) {
        if (uc[c].Ours) {
            now[nNow++] = hold_key(c);
        }
    }
    tr_holdq_keep_keys(&holdQ, now, nNow);
    if (job->Gen != holdGen) {
        /* Begun before the watch was turned off (task 50.7): not used. */
        goto done;
    }
    tick = GetTickCount();
    for (k = 0; k < job->Count; k++) {
        r = &job->Res[k];
        for (c = 0; c < nNow && now[c] != job->Key[k]; c++) {
        }
        /* A reading older than TR_HOLD_FRESH_MS (another controller's door
         * kept the job waiting after it), or one with a sleep or a device
         * change since its own read began, may describe a hold since
         * ended: not used, as one not read this time. */
        if (r->State != 1 || c == nNow ||
            !tr_hold_reading_usable((TR_U32)r->At, (TR_U32)tick,
                                    TR_HOLD_FRESH_MS, r->Epoch,
                                    holdEpoch)) {
            continue;
        }
        readOk[nOk++] = job->Key[k];
        /* Root ports alone: a hub's location keeps its hold after the hub
         * is unplugged (the driver clears it only when it reuses the hub
         * object or starts), so a hub's hold is not announced. */
        for (i = 0; i < r->Map.RootLocs && i < sizeof(r->Hold); i++) {
            (void)tr_holdq_observe(&holdQ, job->Key[k], i, r->Hold[i]);
        }
    }
    if (!hold_notice_on()) {
        /* Also for a change another process made. */
        hold_notice_off();
        goto done;
    }
    /* Task 50.7: a re-send owed is made only on this job's usable reading
     * of its controller still showing the same hold; otherwise dropped, or
     * left for a later watch within TR_BS_NOSHOW_MS. */
    if (holdOwed) {
        int listed = 0;
        int usable = 0;
        int holdNow = -1;
        int verdict;
        for (c = 0; c < nNow; c++) {
            if (now[c] == holdSentKey) {
                listed = 1;
            }
        }
        for (c = 0; c < nOk; c++) {
            if (readOk[c] == holdSentKey) {
                usable = 1;
            }
        }
        for (k = 0; usable && k < job->Count; k++) {
            if (job->Key[k] == holdSentKey) {
                r = &job->Res[k];
                if (holdSentLoc < r->Map.RootLocs &&
                    holdSentLoc < sizeof(r->Hold)) {
                    holdNow = r->Hold[holdSentLoc];
                }
            }
        }
        verdict = tr_hold_resend_decide(holdSend.State == TR_BS_SENT, listed,
                                        usable, holdNow, holdSentHold,
                                        (TR_U32)holdOwedAt,
                                        (TR_U32)GetTickCount(),
                                        TR_BS_NOSHOW_MS);
        if (verdict == TR_HR_SEND && iconAdded && shellV5) {
            holdOwed = 0;
            tray_balloon_clear();
            (void)tray_balloon_send(TR_HOLD_TITLE, holdSentText, 1,
                                    TRAY_BK_HOLD);
            goto done;
        }
        if (verdict != TR_HR_WAIT) {
            holdOwed = 0;
            (void)tr_bsend_step(&holdSend, TR_BE_DROP, GetTickCount(), 0);
        }
    }
    if (storHaveOther && GetTickCount() - storOtherAt < HOLD_GAP_MS) {
        goto done;      /* another balloon keeps the screen */
    }
    if (!shellV5 && !tr_pop_idle()) {
        goto done;      /* 98 SE: shown at once or not yet, never queued */
    }
    /* Owed, as the faster notice is, until the icon is there (after an
     * Explorer restart, or at login before it is added). */
    if (!iconAdded) {
        goto done;
    }
    /* Shown only from this reading of its controller; one not read this
     * time keeps its announcement for a later watch. It leaves the queue
     * only once the send is taken (tr_holdq_sent); one refused is tried
     * at a later watch while its hold stays, TR_HQ_TRIES times at most. */
    if (!tr_holdq_find(&holdQ, readOk, nOk, &e)) {
        goto done;
    }
    for (k = 0; k < job->Count && job->Key[k] != e.Key; k++) {
    }
    if (k == job->Count) {
        goto done;
    }
    r = &job->Res[k];
    tr_hold_balloon(e.Hold, 0, e.Loc + 1, job->Name[k], text, sizeof(text));
    tray_balloon_as(TR_HOLD_TITLE, text, 1, TRAY_BK_HOLD);
    if (balloonSentOk) {
        /* What a re-send repeats (task 50.7). */
        holdOwed = 0;
        holdSentKey = e.Key;
        holdSentLoc = e.Loc;
        holdSentHold = e.Hold;
        tr_copy(holdSentText, text, sizeof(holdSentText));
    }
    (void)tr_holdq_sent(&holdQ, &e, balloonSentOk);
done:
    hold_free(job);
    holdBusy = 0;
}
/* One second's poll: every NHI's query, the snapshot and its events
 * (record 25 section 7.2). */
static void poll(void)
{
    TR_SNAP *now = (TR_SNAP *)malloc(sizeof(TR_SNAP));
    TR_EVENT ev[8];
    int count;
    int k;
    int i;
    int changed = 0;
    int routers = 0;

    if (now == NULL || rstBusy) {
        /* A restart is running: no handle on its controller (record 25
         * section 27 item 4). */
        free(now);
        return;
    }
    tr_snap_init(now);
    now->Valid = 1;
    for (k = 0; k < nhiCount; k++) {
        unsigned char *b;
        TR_QUERY q;
        TR_U32 g;
        const TR_QUERY *base;
        if (pollBuf[k] != NULL && tr_eq(pollId[k], nhi[k].Id)) {
            base = &pollQ[k];
        } else {
            base = nhi[k].HaveQ ? &nhi[k].Q : NULL;
        }
        if (nhi[k].QName[0] == '\0' || !query_read(nhi[k].QName, nhi[k].Id, &b, &q, nhi[k].NameUnique, NULL)) {
            if (base != NULL) {
                changed = 1;    /* it answered before: read it all again */
            }
            free(pollBuf[k]);
            pollBuf[k] = NULL;
            continue;
        }
        g = inst_get32(q.Rec, CM_ST_O_GENERATION);
        if (base == NULL || !nhi[k].HaveQ ||
            g != inst_get32(base->Rec, CM_ST_O_GENERATION) ||
            q.ContentGen != base->ContentGen || q.Flags != base->Flags ||
            q.Live != base->Live || q.EpochLo != base->EpochLo ||
            q.EpochHi != base->EpochHi ||
            tr_query_current(&q) != tr_query_current(base)) {
            changed = 1;
        }
        routers += (int)inst_get32(q.Rec, CM_ST_O_ROUTER_COUNT);
        /* The NHI by its instance ID, not its place in the list, which a
         * reading of the tree may change. */
        tr_snap_add(now, inst_fnv1a(INST_FNV_START, (const unsigned char *)nhi[k].Id,
                                    strlen(nhi[k].Id)), &q);
        free(pollBuf[k]);
        pollBuf[k] = b;
        pollQ[k] = q;
        tr_copy(pollId[k], nhi[k].Id, sizeof(pollId[k]));
    }
    count = tr_diff(&snapOld, now, ev, 8);
    /* A warning due in this poll takes the poll's other events into its own
     * balloon, under its title: on XP and later a second balloon from this
     * icon replaces the first at once, so the departure that names the unit
     * would hide the warning (record 25 section 7.6 item 4, read by T.11). */
    for (i = 0; i < count; i++) {
        if (ev[i].Kind == TR_EV_REMOVED) {
            break;
        }
    }
    if (i < count && warn_on()) {
        char text[256];
        (void)tr_events_text(ev, count, text, sizeof(text));
        tray_balloon(tr_event_title(TR_EV_REMOVED), text, 1);
        count = 0;
    }
    for (i = 0; i < count; i++) {
        char text[256];
        /* The user's option skips the warning's balloon alone (record 25
         * section 7.6 item 8); the count still shows in the details. */
        if (ev[i].Kind == TR_EV_REMOVED) {
            continue;
        }
        tr_event_text(&ev[i], text, sizeof(text));
        tray_balloon(tr_event_title(ev[i].Kind), text,
                     ev[i].Kind == TR_EV_STOPPED || ev[i].Kind == TR_EV_FAILED);
    }
    memcpy(&snapOld, now, sizeof(*now));
    free(now);
    if (changed) {
        /* The NHIs' state is read again with the devices. */
        if (hMain != NULL && (viewFlags & TR_V_AUTO)) {
            refresh_window();
        } else if (hMain != NULL) {
            /* The model stays the one the tree shows until F5. */
            viewStale = 1;
            update_status();
        } else {
            refresh_model(0);
        }
        (void)routers;
        tray_update();
    }
    if (changed || pollCount % 5 == 0) {
        red_hc_read();
    }
    if (pollCount % HOLD_POLL_EVERY == 0) {
        /* Off (the default), no job and no door opened; found off, for a
         * change made elsewhere too, nothing kept (task 50.7). */
        if (hold_notice_on()) {
            hold_poll();
        } else {
            hold_notice_off();
        }
    }
    tray_red();
}

static void tray_unit_menu(void)
{
    HMENU m = CreatePopupMenu();
    POINT p;
    RECT at;
    RECT wa;
    int width;
    int i;
    int g;
    UINT cmd;
    char redKey[TR_RED_KEY];

    if (m == NULL) {
        return;
    }
    if (hMain == NULL) {
        refresh_model(0);
    }
    trayUnitCount = 0;
    /* The item's destination as shown: a poll while the menu is open may
     * change trayRedKey. */
    tr_copy(redKey, trayRedKey, sizeof(redKey));
    if (trayRedOn) {
        /* What turned the icon red, first (record 25 section 7.2.1 item 7). */
        AppendMenuA(m, MF_STRING, IDM_RED, trayRedMenu);
    } else if (fastOn && fastCount > 0) {
        /* Counted but not red (only TR_FW_LINK devices, section 7.2.1
         * item 2): 43.27's own line keeps its list reachable. */
        char text[64];
        tr_fast_menu(text, sizeof(text), fastCount);
        AppendMenuA(m, MF_STRING, IDM_FAST_SHOW, text);
        AppendMenuA(m, MF_SEPARATOR, 0, NULL);
    }
    /* The menu opens at this point: the labels are cut to the work area of
     * the monitor there (record 25 section 28 item 5). */
    GetCursorPos(&p);
    at.left = p.x;
    at.top = p.y;
    at.right = p.x + 1;
    at.bottom = p.y + 1;
    width = work_area(&at, TR_MONITOR_DEFAULTTONEAREST, &wa) ? wa.right - wa.left
                                                              : 0;
    /* Two groups, each under a grey heading and only when it has an entry
     * (record 25 section 6.5): USB devices, then the Thunderbolt units. */
    for (g = 0; g < 2; g++) {
        int heading = 0;
        for (i = 0; i < gw.Count && trayUnitCount < 64; i++) {
            const char *why;
            char text[256];
            char name[160];
            if (g == 0) {
                if (!usb_listed(i)) {
                    continue;
                }
                why = usb_why(i);
                usb_label_n(i, tr_tray_label_chars(width, why != NULL ?
                                                   (int)strlen(why) : 0),
                            name, sizeof(name));
            } else {
                if (gw.N[i].UnitOf != i || gw.N[i].Parent < 0 ||
                    gw.N[gw.N[i].Parent].PortNhi < 0) {
                    continue;
                }
                /* Offered when the BIOS-held check refuses it, so that
                 * choosing it shows why (record 24 section 7.6). */
                why = ej_offered(i) ? NULL : ej_why_not(i);
                unit_label_n(i, tr_tray_label_chars(width, why != NULL ?
                                                    (int)strlen(why) : 0),
                             name, sizeof(name));
            }
            if (!heading) {
                if (trayUnitCount > 0) {
                    AppendMenuA(m, MF_SEPARATOR, 0, NULL);
                }
                AppendMenuA(m, MF_STRING | MF_GRAYED, 0,
                            g == 0 ? "USB devices" : "Thunderbolt and USB4 devices");
                heading = 1;
            }
            if (why == NULL) {
                tr_sprintf(text, sizeof(text), "Safely remove %s", name);
            } else {
                tr_sprintf(text, sizeof(text), "Safely remove %s (%s)", name, why);
            }
            tr_copy(trayUnitIds[trayUnitCount], gw.N[i].Id,
                    sizeof(trayUnitIds[0]));
            AppendMenuA(m, MF_STRING | (why == NULL ? 0 : MF_GRAYED),
                        IDM_UNIT0 + trayUnitCount, text);
            trayUnitCount++;
        }
    }
    if (trayUnitCount == 0) {
        AppendMenuA(m, MF_STRING | MF_GRAYED, 0, "No device to stop");
    }
    /* Task 50.32 (record 25 section 27 item 10): M2 for each controller
     * stopped after repeated failures. */
    g = 0;
    for (i = 0; i < ucCount && g < TR_RST_TRAY_MAX; i++) {
        if (rst_offered(i) && !rst_blocked(i) && uc[i].RecState == 1 &&
            (uc[i].Rec.Terminal == 2 || uc[i].Rec.Terminal == 3)) {
            char text[200];
            tr_sprintf(text, sizeof(text), "Restart %s...",
                       dn_name(&gw.N[uc[i].Dn]));
            tr_copy(trayRstIds[g], gw.N[uc[i].Dn].Id, sizeof(trayRstIds[g]));
            AppendMenuA(m, MF_SEPARATOR, 0, NULL);
            AppendMenuA(m, MF_STRING, IDM_RESTART0 + g, text);
            g++;
        }
    }
    AppendMenuA(m, MF_SEPARATOR, 0, NULL);
    AppendMenuA(m, MF_STRING, IDM_OPEN, "Open RDC USB Tree");
    SetForegroundWindow(hTray);
    trayInMenu = 1;
    cmd = (UINT)TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0,
                               hTray, NULL);
    trayInMenu = 0;
    PostMessageA(hTray, WM_NULL, 0, 0);
    DestroyMenu(m);
    if (cmd == IDM_OPEN) {
        open_window();
    } else if (cmd == IDM_RED) {
        open_window_at(redKey);
    } else if (cmd == IDM_FAST_SHOW) {
        fast_box(NULL);
    } else if (cmd >= IDM_RESTART0 && cmd < IDM_RESTART0 + TR_RST_TRAY_MAX) {
        /* The controller found again by its instance ID. */
        const char *id = trayRstIds[cmd - IDM_RESTART0];
        for (i = 0; i < ucCount; i++) {
            if (uc[i].Dn >= 0 && tr_eq(gw.N[uc[i].Dn].Id, id)) {
                rst_ui(hTray, i, 1);
                break;
            }
        }
    } else if (cmd >= IDM_UNIT0 && cmd < (UINT)(IDM_UNIT0 + trayUnitCount)) {
        /* The tree may have been read again while the menu was open: the
         * unit is found again by its instance ID. */
        ej_unit(hTray, walk_find_id(&gw, trayUnitIds[cmd - IDM_UNIT0]), 1);
        if (hMain != NULL) {
            refresh_window();
        } else {
            refresh_model(0);
        }
    }
}

static void tray_context_menu(void)
{
    HMENU m = CreatePopupMenu();
    POINT p;
    UINT cmd;

    if (m == NULL) {
        return;
    }
    /* The owner's menu: the options are the window's View
     * menu's and the Settings window's own tab's; quick save sits by Exit. */
    {
        static const UINT ids[] = { IDM_OPEN, IDM_SETTINGS, IDM_ABOUT, 0,
                                    IDM_QUICKSAVE, 0, IDM_EXIT };
        int i;
        for (i = 0; trs_tray_item(i) != NULL &&
                    i < (int)(sizeof(ids) / sizeof(ids[0])); i++) {
            if (ids[i] == 0) {
                AppendMenuA(m, MF_SEPARATOR, 0, NULL);
            } else {
                AppendMenuA(m, MF_STRING, ids[i], trs_tray_item(i));
            }
        }
    }
    SetMenuDefaultItem(m, IDM_OPEN, FALSE);
    GetCursorPos(&p);
    SetForegroundWindow(hTray);
    trayInMenu = 1;
    cmd = (UINT)TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0,
                               hTray, NULL);
    trayInMenu = 0;
    PostMessageA(hTray, WM_NULL, 0, 0);
    DestroyMenu(m);
    switch (cmd) {
    case IDM_OPEN:
        open_window();
        break;
    case IDM_REFRESH:
        refresh_window();
        tray_update();
        break;
    case IDM_ABOUT:
        about(NULL);
        break;
    case IDM_SETTINGS:
        if (hMain == NULL) {
            refresh_model(0);
        }
        settings_dialog(hMain, -1, -1);
        break;
    case IDM_QUICKSAVE:
        quick_save();
        break;
    case IDM_LOGIN:
        login_set(!login_on());
        break;
    case IDM_RMWARN:
        warn_set(!warn_on());
        break;
    case IDM_FAST:
        fast_toggle();
        break;
    case IDM_FAST_WIN:
        fast_win_toggle();
        tray_update();
        break;
    case IDM_EXIT:
        quit_all();
        break;
    }
}

static void quit_all(void)
{
    if (quitting) {
        return;
    }
    quitting = 1;
    if (hMain != NULL) {
        SendMessageA(hMain, WM_CLOSE, 0, 0);
    }
    tray_remove();
    if (usbJob != NULL) {
        return;
    }
    if (hTray != NULL) {
        DestroyWindow(hTray);
    }
    PostQuitMessage(0);
}

static int snap_child(const char *args, const char *dir, char *outPath,
                      DWORD waitMs);
static void acpi_path(char *out, size_t cap, const char *dir,
                      const char *name);
static int snap_hcd_number(const UCTRL *c);
static int snap_hcds(int *hcds, int cap);
static int snap_all(const char *dir, const char *given, int sysinfo,
                    const int *hcds, int nh, TR_SNAP_ONE *one, char *base,
                    char *msg, size_t cap);

#define COL_WORK_MS    600000UL         /* the copy's limit (section 3.6) */
#define COL_STOP_MS      8000UL

/* What the tray's thread hands the worker and gets back: allocated and
 * freed by the tray's thread alone (XHCITR.EXE's CRT is the
 * single-threaded one, so the worker allocates nothing). Task 49.35: every
 * xhci98 controller's door number, read by the tray's thread, and the
 * worker's room for their snapshots' records. */
#define QS_TEXT_BYTES       2048
typedef struct _QSJOB {
    int Hcds[TR_MAX_CTRL];      /* the xhci98 controllers for /snapshot   */
    int HcdCount;
    TR_SNAP_ONE Snap[TR_MAX_CTRL];
    int OnOurs;                 /* task 49.39: its folder's drive is a disk
                                   under an xhci98 controller (the tray's
                                   model, read before the save starts)    */
    char Text[QS_TEXT_BYTES];   /* the outcome, for the balloon           */
    char Dir[MAX_PATH + 64];    /* the folder made, its click's            */
} QSJOB;

static int qs_flush(const char *dir, const char *name);

/* ======================================================================== */
/* Quick save and its hotkey (record 25 section 22; owner)                  */
/* ======================================================================== */

#define WM_TRQS             (WM_APP + 7)    /* a quick save ended: lp text */
#define TR_HK_VALUE         "QuickSaveKey"
#define TR_SND_VALUE        "QuickSaveSound"
typedef BOOL (WINAPI *PFN_MSGBEEP)(UINT);
typedef int (WINAPI *PFN_MSGBOXIND)(const MSGBOXPARAMSA *);
#define TR_HK_ID            0x5153

typedef BOOL (WINAPI *PFN_SHSPF)(HWND, LPSTR, int, BOOL);
typedef BOOL (WINAPI *PFN_REGHK)(HWND, int, UINT, UINT);
typedef BOOL (WINAPI *PFN_UNREGHK)(HWND, int);

static int qsBusy;          /* a quick save runs (set and cleared by the
                               tray's thread alone)                        */

/* The user's documents folder's "xHCI98 Reports" (shell32 looked up at
 * run time: no new import). 1 found. */
static int qs_docs(char *out, size_t cap)
{
    HMODULE sh = GetModuleHandleA("shell32.dll");
    PFN_SHSPF spf = (PFN_SHSPF)proc(sh, "SHGetSpecialFolderPathA");
    char docs[MAX_PATH];

    if (spf == NULL || !spf(NULL, docs, 5 /* CSIDL_PERSONAL */, FALSE) ||
        docs[0] == '\0') {
        return 0;
    }
    tr_sprintf(out, cap, "%s%sRDC USB Reports", docs,
               docs[strlen(docs) - 1] == '\\' ? "" : "\\");
    return 1;
}

/* base and base\<dated name> made; the dated folder in dir. A name already
 * there is never reused (-2, -3, ... after it). 1 made. */
static int qs_make(const char *base, const SYSTEMTIME *st, char *dir,
                   size_t cap)
{
    char name[40];
    int n;

    CreateDirectoryA(base, NULL);
    for (n = 1; n < 100; n++) {
        trs_qs_name(st->wYear, st->wMonth, st->wDay, st->wHour, st->wMinute,
                    st->wSecond, n, name, sizeof(name));
        tr_sprintf(dir, cap, "%s\\%s", base, name);
        if (CreateDirectoryA(dir, NULL)) {
            return 1;
        }
        if (GetLastError() != ERROR_ALREADY_EXISTS) {
            return 0;
        }
    }
    return 0;
}

static void snap_read_head(const char *path, char *buf, size_t cap);

/* The worker: the folder, then the report, the snapshot and the settings,
 * each by a run of this program of its own (so nothing of the window's
 * model is touched from here), then README.TXT; the outcome posted to the
 * tray's window. */
static DWORD WINAPI qs_thread(LPVOID param)
{
    QSJOB *job = (QSJOB *)param;
    char *text = job->Text;
    char snapArgs[48];
    char base[MAX_PATH];
    char dir[MAX_PATH + 64];
    char path[MAX_PATH + 96];
    char args[MAX_PATH + 128];
    char out[MAX_PATH];
    char snapHead[1024];
    char snapMsg[TR_SNAP_MSG_BYTES];
    char snapName[16];
    char snapFiles[24];
    SYSTEMTIME st;
    TR_TEXT t;
    HANDLE f;
    DWORD w;
    int where;
    int made = 0;
    int docs = 0;
    int rcReport;
    int rcSnap;
    int rcSet;
    int setOk = 0;
    int flushed;

    GetLocalTime(&st);
    tr_text_init(&t, text, QS_TEXT_BYTES);
    if (reg_text(HKEY_LOCAL_MACHINE, INST_DIR_KEY, INST_DIR_VALUE, base,
                 sizeof(base)) > 0 && base[0] != '\0') {
        char rep[MAX_PATH + 16];
        tr_sprintf(rep, sizeof(rep), "%s%sReports", base,
                   base[strlen(base) - 1] == '\\' ? "" : "\\");
        made = qs_make(rep, &st, dir, sizeof(dir));
        where = trs_qs_where(1, made, 0);
    } else {
        where = TRS_QS_NONE;
    }
    if (!made && qs_docs(base, sizeof(base))) {
        docs = qs_make(base, &st, dir, sizeof(dir));
        where = trs_qs_where(0, 0, docs);
    }
    if (where == TRS_QS_NONE) {
        tr_put(&t, "Quick save: no folder could be made, in the RDC USB Reports "
                   "folder or in your documents. Nothing was saved.");
        goto post;
    }
    tr_sprintf(args, sizeof(args), "/report \"%s\\REPORT.TXT\"", dir);
    rcReport = snap_child(args, dir, out, COL_WORK_MS + COL_STOP_MS + 30000UL);
    if (out[0] != '\0') {
        DeleteFileA(out);
    }
    /* Task 49.35: every controller's snapshot, one set each. */
    tr_copy(snapFiles, "(snapshot)", sizeof(snapFiles));
    snapMsg[0] = '\0';
    if (job->HcdCount > 0) {
        rcSnap = snap_all(dir, NULL, 1, job->Hcds, job->HcdCount, job->Snap,
                          snapName, snapMsg, sizeof(snapMsg));
        if (snapName[0] != '\0') {
            tr_sprintf(snapFiles, sizeof(snapFiles), "%s.*", snapName);
        }
    } else {
        tr_sprintf(snapArgs, sizeof(snapArgs), "/snapshot /c 0");
        rcSnap = snap_child(snapArgs, dir, out, 180000);
        if (out[0] != '\0') {
            snap_read_head(out, snapHead, sizeof(snapHead));
            if (tr_snap_named(snapHead, snapName, sizeof(snapName))) {
                tr_sprintf(snapFiles, sizeof(snapFiles), "%s.*", snapName);
            }
            DeleteFileA(out);
        }
    }
    rcSet = snap_child("/set /show", dir, out, 120000);
    if (out[0] != '\0') {
        tr_sprintf(path, sizeof(path), "%s\\RDCUSET.TXT", dir);
        setOk = MoveFileA(out, path) != 0;
        if (!setOk) {
            DeleteFileA(out);
        }
    }
    tr_sprintf(path, sizeof(path), "%s\\README.TXT", dir);
    f = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (f != INVALID_HANDLE_VALUE) {
        char r[1024];
        tr_sprintf(r, sizeof(r),
                   "RDC USB Tree %s - quick save, %04u-%02u-%02u "
                   "%02u:%02u:%02u\r\n\r\n"
                   "REPORT.TXT    the report: the USB host controllers, Setup's "
                   "log, the device tree and the snapshot's text (%s)\r\n"
                   "%-13s the driver's snapshots, a set for each "
                   "controller (%s)\r\n"
                   "RDCUSET.TXT   the settings (%s)\r\n",
                   XHCITR_VERSION, (unsigned)st.wYear, (unsigned)st.wMonth,
                   (unsigned)st.wDay, (unsigned)st.wHour, (unsigned)st.wMinute,
                   (unsigned)st.wSecond,
                   rcReport == 0 ? "saved" : "NOT complete", snapFiles,
                   rcSnap == 0 ? "saved" : "NOT complete",
                   rcSet == 0 && setOk ? "saved" : "NOT saved");
        WriteFile(f, r, (DWORD)strlen(r), &w, NULL);
        if (snapMsg[0] != '\0') {
            /* Task 49.35: each controller's set, or why it is not whole;
             * written a line at a time, each ending in CR LF. */
            const char *s = snapMsg;

            WriteFile(f, "\r\n", 2, &w, NULL);
            while (*s != '\0') {
                const char *e = strchr(s, '\n');
                size_t len = e != NULL ? (size_t)(e - s) : strlen(s);

                if (len > 0 && s[len - 1] == '\r') {
                    len--;
                }
                WriteFile(f, s, (DWORD)len, &w, NULL);
                WriteFile(f, "\r\n", 2, &w, NULL);
                if (e == NULL) {
                    break;
                }
                s = e + 1;
            }
        }
        CloseHandle(f);
    }
    /* Task 49.39: what was written, on the disk before the balloon. */
    flushed = qs_flush(dir, "REPORT.TXT") & qs_flush(dir, "RDCUSET.TXT") &
              qs_flush(dir, "README.TXT");
    if (job->HcdCount > 0 && snapName[0] != '\0') {
        /* Task 49.35's sets: BASE.D<k>, .T<k>, .B<k>, .P<k>, each the
         * parent moved into the folder. */
        static const char kinds[TR_SNAP_FILES] = { 'D', 'T', 'B', 'P' };
        char one[24];
        int k;
        int e;

        for (k = 0; k < job->HcdCount; k++) {
            for (e = 0; e < TR_SNAP_FILES; e++) {
                if (!job->Snap[k].Moved[e]) {
                    continue;
                }
                tr_sprintf(one, sizeof(one), "%s.%c%c", snapName,
                           kinds[e], tr_snap_kchar(job->Snap[k].Hcd));
                if (!qs_flush(dir, one)) {
                    flushed = 0;
                }
            }
        }
        /* Task 49.37's BASE.CT<n> and BASE.CB<n>, which the /cmonly child
         * writes into the folder itself (n one hex digit): each one there
         * flushed, none being no failure (a machine with no connection
         * manager has none). Probed by name, so the image imports nothing
         * xhcitr-imports.allow does not list. */
        {
            static const char hexd[] = "0123456789ABCDEF";
            char cm[24];
            char cmPath[MAX_PATH + 96];
            int c;
            int b;

            for (c = 0; c < 16; c++) {
                for (b = 0; b < 2; b++) {
                    tr_sprintf(cm, sizeof(cm), "%s.C%c%c", snapName,
                               b ? 'B' : 'T', hexd[c]);
                    tr_sprintf(cmPath, sizeof(cmPath), "%s\\%s", dir, cm);
                    if (GetFileAttributesA(cmPath) != 0xFFFFFFFFUL &&
                        !qs_flush(dir, cm)) {
                        flushed = 0;
                    }
                }
            }
        }
    } else if (strcmp(snapFiles, "(snapshot)") != 0) {
        static const char *const ext4[4] = { "DEV", "TXT", "BIN", "PSC" };
        char one[24];
        int e;

        for (e = 0; e < 4; e++) {
            tr_sprintf(one, sizeof(one), "%s.%s", snapName, ext4[e]);
            if (!qs_flush(dir, one)) {
                flushed = 0;
            }
        }
    } else {
        flushed = 0;
    }
    tr_copy(job->Dir, dir, sizeof(job->Dir));
    if (rcReport == 0 && rcSnap == 0 && rcSet == 0 && setOk && flushed) {
        /* Windows 2000 reports no click on a balloon (task 43.68). */
        tr_printf(&t, "Saved to %s.%s", dir,
                  tr_fast_click_balloon(envNt, envMajor, envMinor)
                      ? " Click to open the folder." : "");
    } else {
        tr_printf(&t, "Quick save did not finish everything. In\n%s\n"
                      "the report is %s, the snapshot %s and the settings "
                      "%s.", dir,
                  rcReport == 0 ? "saved" : "NOT complete",
                  rcSnap == 0 ? "saved" : "NOT complete",
                  rcSet == 0 && setOk ? "saved" : "NOT saved");
        if (rcSnap != 0 && snapMsg[0] != '\0') {
            /* Task 49.35: which controller, and where its files are; the
             * README.TXT in the folder holds the whole of it. */
            tr_put(&t, "\n");
            tr_put(&t, snapMsg);
        }
        if (!flushed) {
            tr_put(&t, " NOT all of it was written to the disk.");
        }
    }
    if (job->OnOurs) {
        tr_put(&t, "\nThis folder is on a USB drive the RDC USB driver runs: if that "
                   "drive is the one in trouble, save to another disk.");
    }
    if (where == TRS_QS_DOCS) {
        tr_put(&t, "\n(Your documents folder: the RDC USB Reports folder could not "
                   "be written.)");
    }
post:
    /* The job goes back to the tray's thread, which frees it; were the
     * window gone, it is left (the program is ending). */
    if (hTray != NULL) {
        PostMessageA(hTray, WM_TRQS, where != TRS_QS_NONE, (LPARAM)job);
    }
    return 0;
}

/* Task 49.39 (record 25 section 22 item 14): a file the quick save wrote,
 * opened again and flushed to the disk. 1 flushed, 0 not (absent, or the
 * flush refused). */
static int qs_flush(const char *dir, const char *name)
{
    char path[MAX_PATH + 96];
    HANDLE f;
    int ok;

    tr_sprintf(path, sizeof(path), "%s\\%s", dir, name);
    f = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                    NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) {
        return 0;
    }
    ok = FlushFileBuffers(f) != 0;
    CloseHandle(f);
    return ok;
}

/* Task 49.39: whether drive `letter` is a disk the tree shows under a
 * controller xhci98.sys drives. The tray's thread: gw is its model. */
static int qs_letter_ours(char letter)
{
    int i;
    int p;
    int hops;

    if (letter >= 'a' && letter <= 'z') {
        letter = (char)(letter - 'a' + 'A');
    }
    for (i = 0; i < gw.Count; i++) {
        if (strchr(gw.N[i].Letters, letter) == NULL) {
            continue;
        }
        for (p = i, hops = 0; p >= 0 && p < gw.Count && hops < 64;
             p = gw.N[p].Parent, hops++) {
            if (gw.N[p].IsUsbHc && lstrcmpiA(gw.N[p].Service, "rdcuxhci") == 0) {
                return 1;
            }
        }
    }
    return 0;
}

/* The quick save's folder's drive, as qs_thread will choose it. */
static int qs_target_ours(void)
{
    char base[MAX_PATH];

    if (reg_text(HKEY_LOCAL_MACHINE, INST_DIR_KEY, INST_DIR_VALUE, base,
                 sizeof(base)) > 0 && base[0] != '\0' && base[1] == ':') {
        return qs_letter_ours(base[0]);
    }
    if (qs_docs(base, sizeof(base)) && base[0] != '\0' && base[1] == ':') {
        return qs_letter_ours(base[0]);
    }
    return 0;
}

/* Quick save from the icon's menu or the hotkey: one at a time; nothing
 * waits for it here. */
static void quick_save(void)
{
    HANDLE th;
    DWORD id;
    QSJOB *job;
    int i;

    if (qsBusy) {
        tray_balloon("RDC USB Tree", "A quick save is already running.",
                     0);
        return;
    }
    job = (QSJOB *)calloc(1, sizeof(QSJOB));
    if (job == NULL) {
        return;
    }
    /* Task 49.35: every xhci98 controller, as Save Snapshot takes them
     * (on 98 SE and ME another stack can hold HCD0). */
    job->HcdCount = snap_hcds(job->Hcds, TR_MAX_CTRL);
    (void)i;
    job->OnOurs = qs_target_ours();
    qsBusy = 1;
    th = CreateThread(NULL, 0, qs_thread, job, 0, &id);
    if (th == NULL) {
        free(job);
        qsBusy = 0;
        MessageBoxA(NULL, "Quick save could not start.", "RDC USB Tree",
                    MB_OK | MB_ICONWARNING | MB_SETFOREGROUND);
        return;
    }
    CloseHandle(th);
}

/* The quick save's sound (owner): this user's choice, on
 * unless turned off (QuickSaveSound 0). */
static int snd_on(void)
{
    HKEY k;
    DWORD v = 1;
    DWORD n = sizeof(v);
    DWORD t = 0;

    if (RegOpenKeyExA(HKEY_CURRENT_USER, TR_SETTINGS_KEY, 0, KEY_QUERY_VALUE,
                      &k) == ERROR_SUCCESS) {
        if (RegQueryValueExA(k, TR_SND_VALUE, NULL, &t, (LPBYTE)&v, &n) !=
                ERROR_SUCCESS || t != REG_DWORD) {
            v = 1;
        }
        RegCloseKey(k);
    }
    return v != 0;
}

static void snd_save(int on)
{
    HKEY k;
    DWORD v = on ? 1UL : 0UL;

    if (RegCreateKeyExA(HKEY_CURRENT_USER, TR_SETTINGS_KEY, 0, NULL, 0,
                        KEY_SET_VALUE, NULL, &k, NULL) != ERROR_SUCCESS) {
        return;
    }
    RegSetValueExA(k, TR_SND_VALUE, 0, REG_DWORD, (const BYTE *)&v, sizeof(v));
    RegCloseKey(k);
}

/* The folder of the last quick save, in Explorer: its balloon's click. */
static void qs_open_folder(const char *dir)
{
    SHELLEXECUTEINFOA se;

    if (dir == NULL || dir[0] == '\0') {
        return;
    }
    memset(&se, 0, sizeof(se));
    se.cbSize = sizeof(se);
    se.lpVerb = "open";
    se.lpFile = dir;
    se.nShow = SW_SHOWNORMAL;
    ShellExecuteExA(&se);
}

/* The quick save's end, on the tray's thread (owner): a balloon
 * on the icon (98 SE: the tool's own pop-up), whose click opens the folder.
 * "Sound when a quick save ends" decides alone: off, no sound (NIIF_NOSOUND
 * where the balloon has one; the pop-up and 2000's and ME's balloons have
 * none); on, one sound (the balloon's own on XP and later, else Windows'
 * information or error sound). A text too long for a balloon, or no icon
 * to show it on, goes in a box. */
static void quick_save_done(int saved, QSJOB *job)
{
    const char *text = job != NULL ? job->Text : NULL;
    int good = saved && text != NULL && strstr(text, "NOT") == NULL;
    int sound = snd_on();
    HMODULE u = GetModuleHandleA("user32.dll");
    PFN_MSGBEEP beep = (PFN_MSGBEEP)proc(u, "MessageBeep");

    qsBusy = 0;
    if (text == NULL || !iconAdded || strlen(text) >= 250) {
        /* The box shows the system's icon as its own (MB_USERICON), so it
         * plays no sound of its own: the option decides alone here too. */
        PFN_MSGBOXIND box = (PFN_MSGBOXIND)proc(u, "MessageBoxIndirectA");
        MSGBOXPARAMSA mp;
        if (sound && beep != NULL) {
            beep(good ? MB_ICONASTERISK : MB_ICONHAND);
        }
        memset(&mp, 0, sizeof(mp));
        mp.cbSize = sizeof(mp);
        mp.hInstance = NULL;
        mp.lpszText = text != NULL ? text : "Quick save ended.";
        mp.lpszCaption = "RDC USB Tree - quick save";
        mp.dwStyle = MB_OK | MB_SETFOREGROUND | MB_TOPMOST | MB_USERICON;
        mp.lpszIcon = good ? (LPCSTR)IDI_ASTERISK : (LPCSTR)IDI_EXCLAMATION;
        if (box == NULL || box(&mp) == 0) {
            MessageBoxA(NULL, mp.lpszText, mp.lpszCaption,
                        MB_OK | MB_SETFOREGROUND | MB_TOPMOST |
                            (good ? MB_ICONINFORMATION : MB_ICONWARNING));
        }
        free(job);
        return;
    }
    /* Windows' own sound, where the option is on; the balloon never plays
     * one of its own (7's shell does not for an information balloon, XP's
     * does), so it is one sound on every Windows. */
    if (sound && beep != NULL) {
        beep(good ? MB_ICONASTERISK : MB_ICONHAND);
    }
    /* An earlier quick save's balloon still up or waiting is taken away
     * first: a click then always means the newest folder. */
    if (shellV5 && tr_bkind_outstanding(&qsKind)) {
        tray_balloon_clear();
    }
    balloonNoSound = 1;
    if (saved) {
        /* Its folder in its own slot first: the pop-up's id names it. */
        tr_copy(qsDirs[qsDirN % QS_DIRS], job->Dir, sizeof(qsDirs[0]));
        qsDirN++;
        qsSending = 1;
    }
    tray_balloon(good ? "Quick save done" : "Quick save not complete", text,
                 !good);
    balloonNoSound = 0;
    qsSending = 0;
    free(job);
}

/* The user's hotkey, from HKCU (0 off). */
static TR_U32 hk_load(void)
{
    HKEY k;
    DWORD v = 0;
    DWORD n = sizeof(v);
    DWORD t = 0;

    if (RegOpenKeyExA(HKEY_CURRENT_USER, TR_SETTINGS_KEY, 0, KEY_QUERY_VALUE,
                      &k) != ERROR_SUCCESS) {
        return 0;
    }
    if (RegQueryValueExA(k, TR_HK_VALUE, NULL, &t, (LPBYTE)&v, &n) !=
            ERROR_SUCCESS || t != REG_DWORD || !trs_hk_ok((TR_U32)v) ||
            trs_hk_index((TR_U32)v) < 0) {
        v = 0;
    }
    RegCloseKey(k);
    return (TR_U32)v;
}

static void hk_save(TR_U32 key)
{
    HKEY k;
    DWORD v = (DWORD)key;

    if (RegCreateKeyExA(HKEY_CURRENT_USER, TR_SETTINGS_KEY, 0, NULL, 0,
                        KEY_SET_VALUE, NULL, &k, NULL) != ERROR_SUCCESS) {
        return;
    }
    RegSetValueExA(k, TR_HK_VALUE, 0, REG_DWORD, (const BYTE *)&v, sizeof(v));
    RegCloseKey(k);
}

/* The hotkey registered for the tray's window as hkKey says: 1 registered,
 * 0 refused (another program has it), -1 off or no window. */
static int hk_apply(void)
{
    HMODULE u = GetModuleHandleA("user32.dll");
    PFN_REGHK reg = (PFN_REGHK)proc(u, "RegisterHotKey");
    PFN_UNREGHK unreg = (PFN_UNREGHK)proc(u, "UnregisterHotKey");

    if (hkRegistered && unreg != NULL && hTray != NULL) {
        unreg(hTray, TR_HK_ID);
    }
    hkRegistered = 0;
    if (hkKey == 0 || !trs_hk_ok(hkKey) || hTray == NULL || reg == NULL) {
        return -1;
    }
    hkRegistered = reg(hTray, TR_HK_ID, (UINT)((hkKey >> 16) & 0xFFFFUL),
                       (UINT)(hkKey & 0xFFFFUL)) != 0;
    return hkRegistered;
}

/* The Settings window's hotkey row from hkKey and the last registration. */
static void hk_fill(HWND dlg, int state)
{
    HWND cb = GetDlgItem(dlg, IDC_S_HKKEY);
    char text[48];
    int i;
    int sel = 0;

    SendMessageA(cb, CB_RESETCONTENT, 0, 0);
    for (i = 0; i < TRS_HK_CHOICES; i++) {
        trs_hk_text(trs_hk_choice(i), text, sizeof(text));
        SendMessageA(cb, CB_ADDSTRING, 0, (LPARAM)text);
        if (trs_hk_choice(i) == hkKey) {
            sel = i;
        }
    }
    SendMessageA(cb, CB_SETCURSEL, (WPARAM)sel, 0);
    CheckDlgButton(dlg, IDC_S_HK, hkKey != 0 ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(dlg, IDC_S_SND, snd_on() ? BST_CHECKED : BST_UNCHECKED);
    EnableWindow(cb, hkKey != 0);
    SetDlgItemTextA(dlg, IDC_S_HKNOTE,
                    hkKey == 0 ? "Off."
                    : state <= 0
                    ? "Another program has this key: choose another."
                    : trs_hk_keys(hkKey) <= 2
                    ? "On. Two keys clash with other programs more often."
                    : "On: it saves a report and snapshot.");
}

/* The row changed: saved for this user, registered again at once. */
static void hk_changed(HWND dlg)
{
    int on = IsDlgButtonChecked(dlg, IDC_S_HK) == BST_CHECKED;
    int sel = (int)SendDlgItemMessageA(dlg, IDC_S_HKKEY, CB_GETCURSEL, 0, 0);

    hkKey = on ? trs_hk_choice(sel < 0 ? 0 : sel) : 0;
    hk_save(hkKey);
    hk_fill(dlg, hk_apply());
}

/* Let system broadcasts and job replies through while the tray quits. */
static int tray_eject_exit_blocks(HWND w, UINT msg, WPARAM wp)
{
    if (!quitting || usbJob == NULL) {
        return 0;
    }
    if (msg == WM_TIMER && (wp == TIMER_CLICK || wp == TIMER_CHANGE)) {
        KillTimer(w, wp);
        return 1;
    }
    return msg == WM_TRAYICON || msg == WM_HOTKEY ||
           (msgShow != 0 && msg == msgShow) ||
           (msgTaskbarCreated != 0 && msg == msgTaskbarCreated) ||
           (msg == WM_TIMER && wp == TIMER_POLL);
}

static LRESULT CALLBACK tray_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_TREJECT || (msg == WM_TIMER && wp == TIMER_EJECT)) {
        usb_eject_collect(w);
        return 0;
    }
    if (tray_eject_exit_blocks(w, msg, wp)) {
        return 0;
    }
    if (msg == msgTaskbarCreated && msgTaskbarCreated != 0) {
        iconAdded = 0;
        tray_add();
        return 0;
    }
    if (msg == msgShow && msgShow != 0) {
        open_window();
        return 0;
    }
    switch (msg) {
    case WM_HOTKEY:
        if (wp == TR_HK_ID) {
            quick_save();
        }
        return 0;
    case WM_TRQS:
        quick_save_done((int)wp, (QSJOB *)lp);
        return 0;
    case WM_TRHOLD:
        hold_done((HOLDJOB *)lp);
        return 0;
    case WM_TRAYICON:
        if (LOWORD(lp) == WM_MOUSEMOVE) {
            tr_hover_move(&trayHover, GetTickCount());
            GetCursorPos(&trayHoverPt);
        }
        switch (LOWORD(lp)) {
        case WM_LBUTTONUP:
            if (trayNoClick) {
                /* The button-up that ends a double click opens nothing. */
                trayNoClick = 0;
                break;
            }
            SetTimer(w, TIMER_CLICK, GetDoubleClickTime(), NULL);
            break;
        case WM_LBUTTONDBLCLK:
            KillTimer(w, TIMER_CLICK);
            trayNoClick = 1;
            if (trayRedOn) {
                open_window_at(trayRedKey);
            } else {
                open_window();
            }
            break;
        case WM_USER + 1:       /* NIN_KEYSELECT: the keyboard's click */
            tray_unit_menu();
            break;
        case WM_USER + 2:       /* NIN_BALLOONSHOW */
            if (shellV5) {
                balloonAnswers = 1;
                tr_bkind_step(&fastKind, TR_BE_SHOW);
                tr_bkind_step(&qsKind, TR_BE_SHOW);
                fast_balloon_event(tr_bkind_fast(&fastKind, 1) ? TR_BE_SHOW
                                                               : TR_BE_OTHER);
                tr_bkind_step(&storKind, TR_BE_SHOW);
                stor_balloon_event(tr_bkind_fast(&storKind, 1) ? TR_BE_SHOW
                                                               : TR_BE_OTHER);
                tr_bkind_step(&holdKind, TR_BE_SHOW);
                hold_balloon_event(tr_bkind_fast(&holdKind, 1) ? TR_BE_SHOW
                                                               : TR_BE_OTHER);
            }
            break;
        case WM_USER + 3:       /* NIN_BALLOONHIDE */
            if (shellV5) {
                balloonAnswers = 1;
                tr_bkind_step(&fastKind, TR_BE_HIDE);
                tr_bkind_step(&qsKind, TR_BE_HIDE);
                fast_balloon_event(TR_BE_HIDE);
                tr_bkind_step(&storKind, TR_BE_HIDE);
                stor_balloon_event(TR_BE_HIDE);
                tr_bkind_step(&holdKind, TR_BE_HIDE);
                hold_balloon_event(TR_BE_HIDE);
            }
            break;
        case WM_USER + 4:       /* NIN_BALLOONTIMEOUT */
            if (shellV5) {
                balloonAnswers = 1;
                tr_bkind_step(&fastKind, TR_BE_TIMEOUT);
                tr_bkind_step(&qsKind, TR_BE_TIMEOUT);
                fast_balloon_event(TR_BE_TIMEOUT);
                tr_bkind_step(&storKind, TR_BE_TIMEOUT);
                stor_balloon_event(TR_BE_TIMEOUT);
                tr_bkind_step(&holdKind, TR_BE_TIMEOUT);
                hold_balloon_event(TR_BE_TIMEOUT);
            }
            break;
        case WM_USER + 5: {     /* NIN_BALLOONUSERCLICK */
            /* The balloon clicked: the one on the screen, which is not
             * always the last one sent (task 43.72). */
            int onFast = shellV5 ? tr_bkind_fast(&fastKind, balloon_answers())
                                 : wp == TRAY_POP_FAST;
            /* The quick save's: the shown one by the same tracking; on
             * 98 SE its pop-up's own id names its folder. */
            int onQs = shellV5 ? tr_bkind_fast(&qsKind, balloon_answers())
                               : (wp >= TRAY_POP_QS &&
                                  wp < TRAY_POP_QS + QS_DIRS);
            int qsSlot = shellV5 ? (qsDirN - 1) % QS_DIRS
                                 : (int)wp - TRAY_POP_QS;
            if (shellV5) {
                balloonAnswers = 1;
                tr_bkind_step(&fastKind, TR_BE_CLICK);
                tr_bkind_step(&qsKind, TR_BE_CLICK);
                fast_balloon_event(TR_BE_CLICK);
                tr_bkind_step(&storKind, TR_BE_CLICK);
                stor_balloon_event(TR_BE_CLICK);
                tr_bkind_step(&holdKind, TR_BE_CLICK);
                hold_balloon_event(TR_BE_CLICK);
            }
            if (onFast) {
                fast_box(NULL);
            } else if (onQs && qsDirN > 0 && qsSlot >= 0) {
                qs_open_folder(qsDirs[qsSlot]);
            }
            break;
        }
        case WM_RBUTTONUP:
            if (!trayV3) {
                tray_context_menu();
            }
            break;
        case WM_CONTEXTMENU:    /* version 3: after the right button's up */
            tray_context_menu();
            break;
        }
        return 0;
    case WM_TIMER:
        if (wp == TIMER_CLICK) {
            KillTimer(w, TIMER_CLICK);
            tray_unit_menu();
        } else if (wp == TIMER_POLL) {
            pollCount++;
            if (quit_asked()) {
                quit_all();
                return 0;
            }
            if (colWindowProcess != NULL) {
                collect_window_poll();
                return 0;
            }
            if (usbJob != NULL) {
                return 0;
            }
            poll();
            fast_hold_tick();
            fast_balloon_event(TR_BE_TICK);
            stor_balloon_event(TR_BE_TICK);
            hold_balloon_event(TR_BE_TICK);
            stor_poll();
            if (!rstBusy) {
                stor_try_send();
            }
            tray_hover_poll();
        } else if (wp == TIMER_CHANGE) {
            if (colWindowProcess != NULL) {
                return 0;   /* keep the refresh queued until collection ends */
            }
            KillTimer(w, TIMER_CHANGE);
            if (usbJob != NULL) {
                return 0;
            }
            if (rstBusy) {
                /* A restart's settle: no reading of its controller until
                 * it ends (record 25 section 27 item 4); asked again. */
                SetTimer(w, TIMER_CHANGE, 500, NULL);
            } else {
                refresh_window();
                tray_update();
            }
        }
        return 0;
    case WM_DEVICECHANGE:
        if (wp == DBT_DEVNODES_CHANGED) {
            holdEpoch++;
            SetTimer(w, TIMER_CHANGE, 500, NULL);
        }
        return TRUE;
    case WM_POWERBROADCAST:
        /* The USB drive notice is quiet across a sleep (record 25 section
         * 7.8 item 6): a resume may enumerate every drive again. */
        holdEpoch++;
        if (wp == PBT_APMSUSPEND) {
            storSuspended = 1;
            stor_drop_all();
        } else if (wp == PBT_APMRESUMECRITICAL || wp == PBT_APMRESUMESUSPEND ||
                   wp == 0x12) {    /* PBT_APMRESUMEAUTOMATIC */
            storSuspended = 0;
            storResumeQuiet = 1;
            storResumeTick = GetTickCount();
        }
        return TRUE;
    case WM_CLOSE:
        quit_all();
        return 0;
    case WM_DESTROY:
        tray_remove();
        hTray = NULL;
        return 0;
    }
    return DefWindowProcA(w, msg, wp, lp);
}

/* ======================================================================== */
/* The one-shot modes and the start                                          */
/* ======================================================================== */

#define COL_OUTPUT_MS 500UL

typedef struct _COLOUTPUT {
    HANDLE Out;
    const char *Line;
    DWORD Bytes;
} COLOUTPUT;

static HANDLE col_stdout(void)
{
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);

    if (out == NULL || out == INVALID_HANDLE_VALUE) {
        return NULL;
    }
    return GetFileType(out) != FILE_TYPE_UNKNOWN ? out : NULL;
}

static DWORD WINAPI col_output_thread(LPVOID param)
{
    const COLOUTPUT *output = (const COLOUTPUT *)param;
    DWORD written;

    return WriteFile(output->Out, output->Line, output->Bytes, &written, NULL) &&
           written == output->Bytes ? 0 : 1;
}

static DWORD col_output_wait(COLOUTPUT *output, HANDLE *writer)
{
    DWORD id;
    HANDLE th = CreateThread(NULL, 0, col_output_thread, output, 0, &id);
    DWORD got;

    if (writer != NULL) {
        *writer = th;
    }
    if (th == NULL) {
        return WAIT_FAILED;
    }
    got = WaitForSingleObject(th, COL_OUTPUT_MS);
    if (writer == NULL) {
        CloseHandle(th);
    }
    return got;
}

static void col_write_result(HANDLE out, const char *text)
{
    /* One result per process. A full pipe can outlive the wait and must
     * never hold up Setup, so give the writer storage until process exit. */
    static char line[TR_PATH_CHARS + 256];
    static COLOUTPUT output;
    size_t bytes;

    output.Out = out;
    if (output.Out != NULL) {
        output.Line = line;
        bytes = tr_col_result_line(line, sizeof(line), text);
        output.Bytes = (DWORD)(bytes < sizeof(line) ? bytes : sizeof(line) - 1);
        col_output_wait(&output, NULL);
    }
}

/* Where a one-shot mode's words go: the redirected standard output when
 * there is one, else a message box. */
static void say(const char *text, int warn)
{
    say_titled(text, warn, "RDC USB Tree");
}

/* As say, the box with its own title (the restart's B1 and B2). */
static void say_titled(const char *text, int warn, const char *title)
{
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD w;

    if (out != NULL && out != INVALID_HANDLE_VALUE &&
        GetFileType(out) != FILE_TYPE_UNKNOWN) {
        /* Console text: at most 79 columns (record 25 section 6.5). */
        static char wrapped[16384];
        tr_wrap(text, wrapped, sizeof(wrapped), 79, label_lead);
        WriteFile(out, wrapped, (DWORD)strlen(wrapped), &w, NULL);
        WriteFile(out, "\r\n", 2, &w, NULL);
        return;
    }
    MessageBoxA(NULL, text, title,
                MB_OK | (warn ? MB_ICONWARNING : MB_ICONINFORMATION));
}

/* ======================================================================== */
/* The report file (design record 0262)                                     */
/* ======================================================================== */

enum {
    COL_WINDOW,
    COL_NAMED
};

typedef struct _COLBOX {
    LONG Claimed;
    char Text[TR_PATH_CHARS + 256];
    int Warn;
} COLBOX;

static int col_box_claim(COLBOX *box, const char *text, int warn)
{
    /* Setup can end the wait while the box still uses this storage. */
    if (InterlockedExchange(&box->Claimed, 1) != 0) {
        return 0;
    }
    tr_copy(box->Text, text, sizeof(box->Text));
    box->Warn = warn;
    return 1;
}

static DWORD WINAPI col_result_box(LPVOID param)
{
    const COLBOX *box = (const COLBOX *)param;

    if (!quit_asked()) {
        MessageBoxA(NULL, box->Text, "RDC USB Tree",
                    MB_OK | (box->Warn ? MB_ICONWARNING : MB_ICONINFORMATION));
    }
    return 0;
}

static void col_collect_result(int source, const char *text, int warn)
{
    static COLBOX box;
    HANDLE out;
    HANDLE thread;
    DWORD id;

    if (source == COL_WINDOW || quit_asked()) {
        return;
    }
    out = col_stdout();
    if (out != NULL) {
        col_write_result(out, text);
    } else if (col_box_claim(&box, text, warn)) {
        /* Leave Setup free to close the process while the box is up. */
        thread = CreateThread(NULL, 0, col_result_box, &box, 0, &id);
        if (thread != NULL) {
            while (!quit_asked() &&
                   WaitForSingleObject(thread, 100) == WAIT_TIMEOUT) {
            }
            CloseHandle(thread);
        }
    }
}

/* Private result codes for the window's child. */
enum {
    COL_OPEN_FAILED = 10,
    COL_COLLISION,
    COL_START_FAILED,
    COL_TIMED_OUT,
    COL_SETUP_QUIT,
    COL_WAIT_FAILED,
    COL_INCOMPLETE
};

static const char colStartFailed[] =
    "The report could not be collected: the worker could not be started.";
static const char colTimedOut[] =
    "The report is not whole: the collection did not end in 10 minutes.";
static const char colSetupQuit[] =
    "The report is not whole: Setup asked the Tree to close.";
static const char colWaitFailed[] =
    "The report is not whole: the collection could not be waited for.";

static void report_snap_remove(const char *dir);

/* The worker publishes a duplicate so cancellation can take ownership
 * even when the gate is held, without racing the worker's handle close. */
static HANDLE colSnapGate;
static HANDLE volatile colSnapChild;
static HANDLE colSnapStop;
static char colSnapDir[MAX_PATH];
static char colSnapOut[MAX_PATH];
static void (*colSnapBeforePublish)(HANDLE);     /* self-test only */

static int col_snap_stopped(void)
{
    return colSnapStop != NULL &&
           WaitForSingleObject(colSnapStop, 0) == WAIT_OBJECT_0;
}

/* A text of this module's lines fitted as the report fits them, written
 * and flushed to the disk. 1 written whole. */
static int col_text_fit(HANDLE f, const char *text, int *cut)
{
    TR_TEXT d;
    DWORD w;

    tr_text_init(&d, detailFit, sizeof(detailFit));
    tr_fit_text(&d, text, TR_TEXT_COLS);
    if (cut != NULL) {
        *cut = d.Overflow;
    }
    tr_text_mark_cut(&d);
    if (!WriteFile(f, detailFit, (DWORD)d.Len, &w, NULL) || w != d.Len) {
        return 0;
    }
    return FlushFileBuffers(f) != 0;
}

static int col_text(HANDLE f, const char *text)
{
    return col_text_fit(f, text, NULL);
}

/* Both the reader and the destination check use Setup's default paths. */
static int col_log_path(int which, char *path, size_t cap)
{
    char dir[MAX_PATH];
    DWORD n;

    if (which == 0) {
        n = GetWindowsDirectoryA(dir, sizeof(dir));
        return n >= 3 && n < sizeof(dir) &&
               tr_col_root_file(dir, INST_LOG_NAME, path, cap);
    }
    n = GetTempPathA(sizeof(dir), dir);
    return n > 0 && n < sizeof(dir) && inst_log_temp_path(path, cap, dir, NULL);
}

static int col_full_path(const char *path, char full[MAX_PATH])
{
    char *part;
    DWORD n = GetFullPathNameA(path, MAX_PATH, full, &part);

    return n > 0 && n < MAX_PATH;
}

static int col_same_log(const char *dest, const char *source)
{
    /* Use Windows' case comparison as well for non-ASCII folder names. */
    return tr_col_same_path(dest, source) || lstrcmpiA(dest, source) == 0;
}

typedef BOOL (WINAPI *PFN_COL_FILE_INFO)(HANDLE, LPBY_HANDLE_FILE_INFORMATION);

static TR_COL_IDENTITY col_log_alias(HANDLE dest, char sources[2][MAX_PATH],
                                     int count)
{
    PFN_COL_FILE_INFO info = (PFN_COL_FILE_INFO)GetProcAddress(
        GetModuleHandleA("kernel32.dll"), "GetFileInformationByHandle");
    BY_HANDLE_FILE_INFORMATION d;
    TR_COL_IDENTITY result = TR_COL_DISTINCT;
    int i;

    if (info == NULL || !info(dest, &d)) {
        return TR_COL_UNVERIFIED;
    }
    if (d.nFileIndexHigh == 0 && d.nFileIndexLow == 0) {
        return TR_COL_UNVERIFIED;
    }
    for (i = 0; i < count; i++) {
        BY_HANDLE_FILE_INFORMATION s;
        HANDLE log = CreateFileA(sources[i], 0, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                 NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        BOOL got;

        if (log == INVALID_HANDLE_VALUE) {
            DWORD err = GetLastError();

            if (err != ERROR_FILE_NOT_FOUND && err != ERROR_PATH_NOT_FOUND) {
                result = TR_COL_UNVERIFIED;
            }
            continue;
        }
        got = info(log, &s);
        CloseHandle(log);
        if (!got || (s.nFileIndexHigh == 0 && s.nFileIndexLow == 0)) {
            result = TR_COL_UNVERIFIED;
        } else if (s.dwVolumeSerialNumber == d.dwVolumeSerialNumber &&
                   s.nFileIndexHigh == d.nFileIndexHigh &&
                   s.nFileIndexLow == d.nFileIndexLow) {
            return TR_COL_ALIAS;
        }
    }
    return result;
}

static const char colLogCollision[] =
    "The report cannot be written to %s because it is a Setup log.";
static const char colLogUnverified[] =
    "The report cannot be written to %s because the Tree could not verify "
    "that it is a separate file from the Setup logs.";

/* Keep the checked destination handle through truncation so an alias
 * cannot lose the Setup log before its identity has been checked. */
static HANDLE col_open(const char *path, TR_COL_IDENTITY *identity)
{
    char dest[MAX_PATH];
    char source[MAX_PATH + 32];
    char sources[2][MAX_PATH];
    int count = envNt ? 1 : 2;
    HANDLE f;
    TR_COL_IDENTITY checked;
    int i;

    *identity = TR_COL_DISTINCT;
    if (!col_full_path(path, dest)) {
        return INVALID_HANDLE_VALUE;
    }
    for (i = 0; i < count; i++) {
        if (!col_log_path(i, source, sizeof(source)) ||
            !col_full_path(source, sources[i])) {
            *identity = TR_COL_UNVERIFIED;
            return INVALID_HANDLE_VALUE;
        }
        if (col_same_log(dest, sources[i])) {
            *identity = TR_COL_ALIAS;
            return INVALID_HANDLE_VALUE;
        }
    }
    if (col_snap_stopped()) {
        return INVALID_HANDLE_VALUE;
    }
    /* A normal open lets cloud and dedup filters serve the file. */
    f = CreateFileA(dest, GENERIC_WRITE, FILE_SHARE_READ, NULL,
                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) {
        if (GetLastError() == ERROR_FILE_NOT_FOUND && !col_snap_stopped()) {
            /* CREATE_NEW also refuses a file that appeared after the open. */
            f = CreateFileA(dest, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_NEW,
                            FILE_ATTRIBUTE_NORMAL, NULL);
        }
        return f;
    }
    checked = col_log_alias(f, sources, count);
    if (!tr_col_can_overwrite(1, checked)) {
        *identity = checked;
        CloseHandle(f);
        return INVALID_HANDLE_VALUE;
    }
    if (col_snap_stopped() || !SetEndOfFile(f)) {
        CloseHandle(f);
        return INVALID_HANDLE_VALUE;
    }
    return f;
}

/* A USB host controller of section 2.2: an id of class 0C03 but not an
 * NHI (IsUsbHc) nor 0C03FE (a device controller), or either driver. */
static int col_is_hc(const DNODE *d)
{
    if (rdc_hc_driver(d) != TR_DRV_OTHER) {
        return 1;
    }
    return d->IsUsbHc && !inst_msz_has_class(d->Hw, d->HwBytes, "0C03FE") &&
           !inst_msz_has_class(d->Compat, d->CompatBytes, "0C03FE");
}

/* Section 2.1. made says what made the file. */
static int col_head(HANDLE f, const char *made)
{
    char text[512];
    SYSTEMTIME st;
    TR_TEXT t;

    GetLocalTime(&st);
    tr_text_init(&t, text, sizeof(text));
    tr_printf(&t, TR_COL_HEADING_HEAD "%s - report\nWindows %lu.%lu%s, "
                  "%04u-%02u-%02u %02u:%02u, %lu minutes since Windows "
                  "started\nMade by: %s\n",
              XHCITR_VERSION, (unsigned long)envMajor, (unsigned long)envMinor,
              envNt ? "" : " (98/ME)", (unsigned int)st.wYear,
              (unsigned int)st.wMonth, (unsigned int)st.wDay,
              (unsigned int)st.wHour, (unsigned int)st.wMinute,
              (unsigned long)(GetTickCount() / 60000UL), made);
    if (trWow64Limited) {
        /* Keep the limits notice on one line in the saved report. */
        tr_put(&t, "\001Limits: this is the 32-bit RDC USB Tree on 64-bit Windows "
                   "without RDCUTR64.EXE beside it; it reads the 32-bit view of "
                   "HKLM\\Software, does not show the devices' resources, and "
                   "Eject may fail.\n");
    }
    tr_put(&t, "\n");
    return !col_snap_stopped() && col_text(f, text);
}

/* Section 2.2: every USB host controller of the walk, in its order, each
 * matched to the controller list by its node. */
static int col_controllers(HANDLE f, int walkState)
{
    TR_TEXT t;
    TR_SFR s;
    int sharedAt = -1;
    int n = 0;
    int at = 0;
    int allOk;
    int i;
    int k;

    if (walkState == TR_COL_WALK_FAILED) {
        col_text(f, TR_COL_HEADING_CONTROLLERS_BARE "\n====================\n\n"
                    "The devices could not be read.\n\n");
        return 0;
    }
    for (i = 0; i < gw.Count; i++) {
        n += col_is_hc(&gw.N[i]);
    }
    tr_text_init(&t, detail, sizeof(detail));
    tr_printf(&t, TR_COL_HEADING_CONTROLLERS "%d)\n========================\n\n", n);
    if (walkState == TR_COL_WALK_PARTIAL) {
        tr_put(&t, "The devices could not be fully read.\n\n");
    } else if (n == 0) {
        tr_put(&t, "No USB host controller was found.\n\n");
    }
    allOk = col_text(f, detail);
    for (i = 0; i < gw.Count; i++) {
        const DNODE *d = &gw.N[i];
        int ours = rdc_hc_driver(d) != TR_DRV_OTHER;
        int c = -1;
        int entrySharedAt = sharedAt;
        int fitCut;
        int written;

        if (!col_is_hc(d)) {
            continue;
        }
        at++;
        for (k = 0; k < ucCount; k++) {
            if (uc[k].Dn == i) {
                c = k;
                break;
            }
        }
        tr_text_init(&t, detail, sizeof(detail));
        tr_printf(&t, "\001Controller %d of %d: %s\n", at, n, dn_name(d));
        details_devnode(&t, i, 0, 0);
        tr_put(&t, "\n");
        if (c >= 0 && uc[c].Down) {
            /* Its Driver log item below gives the record (log_down). */
        } else if (sfr_read_dn(i, &s)) {
            tr_sfr_text(&t, &s);
            if (dn_known_down(d)) {
                tr_put(&t, sfrEarlier);
            }
        } else if (ours && d->Driver[0] == '\0' && envNt && tr_wcm_on()) {
            tr_put(&t, "  Start failure: not read on this version of Windows.\n");
        } else if (ours) {
            tr_put(&t, "  Start failure: not recorded.\n");
        }
        tr_put(&t, "\n");
        if (c >= 0 && (uc[c].Down || uc[c].Ours || uc[c].Drv == TR_DRV_EHCI)) {
            int which = uc[c].Down ? (uc[c].DownDrv == TR_DRV_XHCI ? LOG_HCD
                                                                    : LOG_EHCI)
                        : uc[c].Ours ? LOG_HCD
                                     : LOG_EHCI;
            details_log(&t, c, which, &entrySharedAt);
        } else {
            tr_put(&t, "Driver log: not read by this tool (another driver's "
                       "controller, or one the tool could not open).\n");
        }
        tr_text_mark_cut(&t);
        tr_put(&t, "\n");
        written = col_text_fit(f, detail, &fitCut);
        /* Later entries can refer to this body only once it is on disk. */
        tr_col_entry_written(&allOk, &sharedAt, entrySharedAt, written,
                             t.Overflow || fitCut);
    }
    return allOk && walkState == TR_COL_WALK_COMPLETE;
}

/* The low word of a valid file position can equal the error sentinel. */
static int col_seek(HANDLE f, DWORD *low, LONG *high, DWORD move)
{
    SetLastError(NO_ERROR);
    *low = SetFilePointer(f, (LONG)*low, high, move);
    return *low != 0xFFFFFFFFUL || GetLastError() == NO_ERROR;
}

/* One Setup log of section 2.3. Return 0 only for an absent log.
 * An error reading this log or writing any of it clears *ok. */
static int col_one_log(HANDLE f, const char *path, int *ok)
{
    char line[MAX_PATH + 160];
    const char *problem = NULL;
    unsigned char *b = NULL;
    HANDLE h;
    DWORD size;
    DWORD highSize = 0;
    DWORD offset;
    LONG highOffset;
    TR_U32 from;
    TR_U32 fromHigh;
    TR_U32 length;
    DWORD got = 0;
    DWORD w;

    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                    NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        DWORD err = GetLastError();

        if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND) {
            return 0;
        }
        tr_sprintf(line, sizeof(line),
                   "\001%s could not be opened (error %lu).\n\n",
                   path, (unsigned long)err);
        col_text(f, line);
        *ok = 0;
        return 1;
    }
    SetLastError(NO_ERROR);
    size = GetFileSize(h, &highSize);
    if (size == 0xFFFFFFFFUL && GetLastError() != NO_ERROR) {
        tr_sprintf(line, sizeof(line),
                   "\001%s: the log's size could not be read.\n\n",
                   path);
        col_text(f, line);
        *ok = 0;
        CloseHandle(h);
        return 1;
    }
    tr_col_log_tail(size, highSize, &from, &fromHigh, &length);
    if (highSize != 0) {
        tr_sprintf(line, sizeof(line), "\001%s, 0x%lX%08lX bytes; "
                   "its start is left out, the last 256 KB follow\n",
                   path, (unsigned long)highSize, (unsigned long)size);
    } else {
        tr_sprintf(line, sizeof(line), "\001%s, %lu bytes%s\n", path,
                   (unsigned long)size,
                   from != 0 ? "; its start is left out, the last 256 KB follow" : "");
    }
    if (!col_text(f, line)) {
        *ok = 0;
    }
    offset = from;
    highOffset = (LONG)fromHigh;
    if (length != 0) {
        b = (unsigned char *)malloc(length);
        if (b == NULL) {
            problem = "  Not read: out of memory.\n\n";
        } else if ((from != 0 || fromHigh != 0) &&
                   (!col_seek(h, &offset, &highOffset, FILE_BEGIN) ||
                    offset != from || (TR_U32)highOffset != fromHigh)) {
            problem = "  The log could not be positioned for reading.\n\n";
        } else {
            int readOk = ReadFile(h, b, length, &got, NULL) != 0;

            if (!tr_col_log_read_ok(readOk, length, got)) {
                problem = readOk || GetLastError() == ERROR_HANDLE_EOF
                        ? "\n  The log shrank while it was being copied.\n\n"
                        : "  The log could not be read.\n\n";
            }
            if (readOk && got > 0 && (!WriteFile(f, b, got, &w, NULL) || w != got)) {
                *ok = 0;
            }
        }
    }
    free(b);
    CloseHandle(h);
    if (!col_text(f, problem != NULL ? problem : "\n\n") || problem != NULL) {
        *ok = 0;
    }
    return 1;
}

/* Section 2.3: the Windows drive's root and, on 98 SE and ME, GetTempPath. */
static int col_setup_logs(HANDLE f)
{
    char path[MAX_PATH + 32];
    int count = envNt ? 1 : 2;
    char root[MAX_PATH + 32] = { 0 };
    int reported = 0;
    int ok;
    int i;

    ok = col_text(f, TR_COL_HEADING_SETUP "\n===========\n\n");
    for (i = 0; i < count; i++) {
        if (col_log_path(i, path, sizeof(path))) {
            if (i == 0) {
                tr_copy(root, path, sizeof(root));
            }
            if (i == 0 || !col_same_log(root, path)) {
                reported |= col_one_log(f, path, &ok);
            }
        } else {
            reported = 1;
            col_text(f, "A location for Setup's log could not be determined.\n\n");
            ok = 0;
        }
    }
    if (!reported) {
        ok = col_text(f, "No RDCUINST.LOG was found where Setup writes it. A "
                         "log Setup wrote elsewhere with /log is not looked "
                         "for.\n\n") && ok;
    }
    return ok;
}

static int col_truncate_at(HANDLE f, DWORD low, LONG high)
{
    return col_seek(f, &low, &high, FILE_BEGIN) && SetEndOfFile(f);
}

static int col_finish(HANDLE f, int ok[TR_COL_PART_COUNT])
{
    char end[128];
    TR_TEXT t;
    DWORD markerLow = 0;
    LONG markerHigh = 0;
    int whole;

    ok[TR_COL_PART_END] = col_seek(f, &markerLow, &markerHigh, FILE_CURRENT);
    if (col_snap_stopped()) {
        ok[TR_COL_PART_REPORT] = 0;
    }
    tr_text_init(&t, end, sizeof(end));
    whole = tr_col_end(&t, ok);
    if (col_text(f, end)) {
        return whole;
    }
    /* A partial write or failed flush may have left a clean end marker. */
    if (ok[TR_COL_PART_END] && col_truncate_at(f, markerLow, markerHigh)) {
        ok[TR_COL_PART_END] = 0;
        tr_text_init(&t, end, sizeof(end));
        tr_col_end(&t, ok);
        if (!col_text(f, end) && col_truncate_at(f, markerLow, markerHigh)) {
            FlushFileBuffers(f);
        }
    }
    return 0;
}

static int col_collect(HANDLE f, int source)
{
    static const char * const made[] = {
        "File > Save Report", "/report"
    };
    int ok[TR_COL_PART_COUNT];
    int walkState;
    int reportWritten;

    if (col_snap_stopped()) {
        return 0;
    }
    ok[TR_COL_PART_HEAD] = col_head(f, made[source]);
    if (col_snap_stopped()) {
        return 0;
    }
    walkState = tr_col_walk_state(gw.Count, gw.Bad);
    model_free_usb();
    if (gw.Count > 0) {
        usb_controllers();
    }
    ok[TR_COL_PART_CONTROLLERS] = col_controllers(f, walkState);
    ok[TR_COL_PART_SETUP] = col_setup_logs(f);
    /* A port read can hang after the controller and Setup logs are saved. */
    model_from_walk(1, 1);
    collectMode = 1;
    reportWritten = col_text(f, TR_COL_HEADING_TREE "\n===============\n\n");
    if (!write_report_to(f)) {
        reportWritten = 0;
    }
    collectMode = 0;
    ok[TR_COL_PART_REPORT] = FlushFileBuffers(f) && reportWritten &&
                             walkState == TR_COL_WALK_COMPLETE;
    return col_finish(f, ok);
}

typedef struct _COLJOB {
    int Source;
    const char *Path;
    int Code;
    char Message[TR_PATH_CHARS + 160];
} COLJOB;

static void col_run(COLJOB *j)
{
    const char *path = j->Path;
    HANDLE f;
    TR_COL_IDENTITY identity = TR_COL_DISTINCT;
    int ok;

    j->Code = COL_INCOMPLETE;
    if (col_snap_stopped()) {
        return;
    }
    if (!walk(&gw)) {
        gw.Count = 0;
    }
    if (col_snap_stopped()) {
        return;
    }
    f = col_open(path, &identity);
    if (col_snap_stopped()) {
        if (f != INVALID_HANDLE_VALUE) {
            CloseHandle(f);
        }
        return;
    }
    if (f == INVALID_HANDLE_VALUE) {
        if (identity == TR_COL_ALIAS) {
            j->Code = COL_COLLISION;
            tr_sprintf(j->Message, sizeof(j->Message), colLogCollision, path);
        } else if (identity == TR_COL_UNVERIFIED) {
            j->Code = INST_EXIT_FAILED;
            tr_sprintf(j->Message, sizeof(j->Message), colLogUnverified, path);
        } else {
            j->Code = COL_OPEN_FAILED;
            tr_sprintf(j->Message, sizeof(j->Message),
                       "The report could not be written to %s.", path);
        }
        return;
    }
    ok = col_collect(f, j->Source);
    ok = CloseHandle(f) && ok;
    j->Code = ok ? INST_EXIT_DONE : COL_INCOMPLETE;
    if (!ok) {
        tr_sprintf(j->Message, sizeof(j->Message),
                   "The report in %s is not whole: "
                   "one or more parts are incomplete.", path);
    }
}

static DWORD WINAPI col_thread(LPVOID param)
{
    COLJOB *j = (COLJOB *)param;

    load_routines();
    settings_load();
    col_run(j);
    return 0;
}

static int col_snap_lock(DWORD ms)
{
    DWORD got;

    if (colSnapGate == NULL) {
        return 0;
    }
    got = WaitForSingleObject(colSnapGate, ms);
    return got == WAIT_OBJECT_0 || got == WAIT_ABANDONED;
}

static HANDLE col_snap_exchange(HANDLE child)
{
#ifdef _WIN64
    return InterlockedExchangePointer(&colSnapChild, child);
#else
    return (HANDLE)InterlockedExchange((LONG *)&colSnapChild, (LONG)child);
#endif
}

static int col_snap_duplicate(HANDLE child, HANDLE *copy)
{
    HANDLE self = GetCurrentProcess();

    return DuplicateHandle(self, child, self, copy, 0, FALSE,
                           DUPLICATE_SAME_ACCESS) != 0;
}

static int col_snap_cancel(DWORD waitMs)
{
    DWORD start = GetTickCount();
    HANDLE child;
    int locked;
    int stopped;

    if (colSnapStop != NULL) {
        SetEvent(colSnapStop);
    }
    /* Leave time for the child even if the worker never releases the gate. */
    locked = col_snap_lock(tr_col_wait_ms(0, waitMs, 1000));
    child = col_snap_exchange(NULL);
    if (locked) {
        ReleaseMutex(colSnapGate);
    }
    if (child == NULL) {
        return 1;
    }
    TerminateProcess(child, INST_EXIT_FAILED);
    waitMs = tr_col_wait_ms(GetTickCount() - start, waitMs, waitMs);
    stopped = WaitForSingleObject(child, waitMs) == WAIT_OBJECT_0;
    CloseHandle(child);
    return stopped;
}

/* A redirected TEMP can stop answering too. Keep file removal off the
 * supervisor thread, which must release the image for Setup. */
static DWORD WINAPI col_snap_cleanup(LPVOID unused)
{
    (void)unused;
    if (colSnapOut[0] != '\0') {
        DeleteFileA(colSnapOut);
    }
    if (colSnapDir[0] != '\0') {
        report_snap_remove(colSnapDir);
    }
    return 0;
}

static int run_collect_bounded(int source, const char *path)
{
    static COLJOB job;    /* still live when ExitProcess stops the worker */
    HANDLE th;
    HANDLE cleanup;
    DWORD id;
    DWORD start;
    DWORD got;
    DWORD waitMs;
    int code;
    int childStopped;
    const char *notice;

    if (quit_asked()) {
        return source == COL_WINDOW ? COL_SETUP_QUIT : INST_EXIT_FAILED;
    }
    memset(&job, 0, sizeof(job));
    job.Source = source;
    job.Path = path;
    colSnapGate = CreateMutexA(NULL, FALSE, NULL);
    colSnapStop = CreateEventA(NULL, TRUE, FALSE, NULL);
    start = GetTickCount();
    th = colSnapGate != NULL && colSnapStop != NULL
         ? CreateThread(NULL, 0, col_thread, &job, 0, &id) : NULL;
    if (th == NULL) {
        if (colSnapGate != NULL) {
            CloseHandle(colSnapGate);
        }
        if (colSnapStop != NULL) {
            CloseHandle(colSnapStop);
        }
        col_collect_result(source, colStartFailed, 1);
        return source == COL_WINDOW ? COL_START_FAILED : INST_EXIT_FAILED;
    }

    for (;;) {
        if (quit_asked()) {
            code = COL_SETUP_QUIT;
            notice = colSetupQuit;
            break;
        }
        waitMs = tr_col_wait_ms(GetTickCount() - start, COL_WORK_MS, 1000);
        got = WaitForSingleObject(th, waitMs);
        if (got == WAIT_OBJECT_0) {
            CloseHandle(th);
            CloseHandle(colSnapGate);
            CloseHandle(colSnapStop);
            if (source == COL_WINDOW) {
                return job.Code;
            }
            if (quit_asked()) {
                return INST_EXIT_FAILED;
            }
            if (job.Message[0] != '\0') {
                col_collect_result(source, job.Message, job.Code != INST_EXIT_DONE);
            }
            return job.Code == INST_EXIT_DONE ? INST_EXIT_DONE : INST_EXIT_FAILED;
        }
        if (got != WAIT_TIMEOUT) {
            code = COL_WAIT_FAILED;
            notice = colWaitFailed;
            break;
        }
        if (waitMs == 0) {
            code = COL_TIMED_OUT;
            notice = colTimedOut;
            break;
        }
    }

    /* Keep cancellation and the worker wait within the same stop budget. */
    start = GetTickCount();
    childStopped = col_snap_cancel(COL_STOP_MS);
    got = WaitForSingleObject(th, tr_col_wait_ms(GetTickCount() - start,
                                                COL_STOP_MS, COL_STOP_MS));
    CloseHandle(th);
    if (childStopped && got == WAIT_OBJECT_0 &&
        (colSnapOut[0] != '\0' || colSnapDir[0] != '\0')) {
        cleanup = CreateThread(NULL, 0, col_snap_cleanup, NULL, 0, &id);
        if (cleanup != NULL) {
            WaitForSingleObject(cleanup, 1000);
            CloseHandle(cleanup);
        }
    }
    if (source != COL_WINDOW) {
        if (code != COL_SETUP_QUIT) {
            col_collect_result(source, notice, 1);
        }
        code = INST_EXIT_FAILED;
    }
    /* The worker might still be inside a file operation or IOCTL. */
    ExitProcess(code);
    return code;
}

/* The window keeps its own model even if the collection worker is stuck
 * in a controller door. The tray timer observes the child's result. */
static char colWindowPath[MAX_PATH];

static void collect_window_result(DWORD code)
{
    char msg[MAX_PATH + 96];
    const char *fmt;

    if (hMain == NULL) {
        return;
    }
    switch (code) {
    case INST_EXIT_DONE: fmt = "The report was written to %s."; break;
    case COL_OPEN_FAILED: fmt = "The report could not be written to %s."; break;
    case COL_COLLISION: fmt = colLogCollision; break;
    case INST_EXIT_FAILED: fmt = colLogUnverified; break;
    case COL_START_FAILED: fmt = colStartFailed; break;
    case COL_TIMED_OUT: fmt = colTimedOut; break;
    case COL_SETUP_QUIT: fmt = colSetupQuit; break;
    case COL_WAIT_FAILED: fmt = colWaitFailed; break;
    default:
        fmt = "The report in %s is not whole: one or more parts are incomplete.";
        break;
    }
    tr_sprintf(msg, sizeof(msg), fmt, colWindowPath);
    MessageBoxA(hMain, msg, "RDC USB Tree",
                MB_OK | (code == INST_EXIT_DONE ? MB_ICONINFORMATION : MB_ICONWARNING));
}

static void collect_window_close(void)
{
    if (colWindowProcess != NULL) {
        CloseHandle(colWindowProcess);
        colWindowProcess = NULL;
    }
}

static void collect_window_poll(void)
{
    DWORD got;
    DWORD code;

    if (colWindowProcess == NULL) {
        return;
    }
    got = WaitForSingleObject(colWindowProcess, 0);
    if (got == WAIT_TIMEOUT) {
        return;
    }
    if (got != WAIT_OBJECT_0 || !GetExitCodeProcess(colWindowProcess, &code)) {
        code = COL_WAIT_FAILED;
    }
    collect_window_close();
    collect_window_result(code);
}

static void save_report_dialog(void)
{
    OPENFILENAMEA ofn;
    char self[MAX_PATH];
    char cmd[2 * MAX_PATH + 40];
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    DWORD n;

    if (colWindowProcess != NULL) {
        return;
    }
    tr_copy(colWindowPath, "rdcutr32-report.txt", sizeof(colWindowPath));
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hMain;
    ofn.lpstrFilter = "Text files (*.txt)\0*.txt\0All files\0*.*\0";
    ofn.lpstrFile = colWindowPath;
    ofn.nMaxFile = sizeof(colWindowPath);
    ofn.lpstrDefExt = "txt";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    if (!GetSaveFileNameA(&ofn)) {
        return;
    }
    n = GetModuleFileNameA(NULL, self, sizeof(self));
    if (n == 0 || n >= sizeof(self)) {
        collect_window_result(COL_START_FAILED);
        return;
    }
    tr_sprintf(cmd, sizeof(cmd), "\"%s\" " TR_COL_WINDOW_SWITCH " \"%s\"",
               self, colWindowPath);
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_FORCEOFFFEEDBACK;
    if (!CreateProcessA(self, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        collect_window_result(COL_START_FAILED);
        return;
    }
    CloseHandle(pi.hThread);
    colWindowProcess = pi.hProcess;
}

/* ======================================================================== */
/* XHCISNAP's reading, moved here (42-A.4; record 25 section 15)             */
/* ======================================================================== */

/* tr_snap.c: XHCISNAP's engine, its command line spelled with dashes. */
int tr_snap_main(int argc, char **argv);
/* tr_snap.c: 1 under /snaptest alone, the one route its fault injection
 * (XHCISNAP_FAULT) is honoured on. */
extern int trSnapTest;

/* The snapshot modes: /snapshot, /dump, /probe, and /snaptest for
 * snaptest.cmd. Each takes the whole command line. */
static int snap_is_mode(const char *a)
{
    return a != NULL && (lstrcmpiA(a, "/snapshot") == 0 ||
                         lstrcmpiA(a, "/dump") == 0 ||
                         lstrcmpiA(a, "/probe") == 0 ||
                         strcmp(a, "/snaptest") == 0);
}

static int stdout_redirected(void)
{
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);

    return out != NULL && out != INVALID_HANDLE_VALUE &&
           GetFileType(out) != FILE_TYPE_UNKNOWN;
}

/* A file's text, at most cap - 1 bytes of its end, NUL-terminated; with
 * more, the head is cut at a byte offset and "..." says so. Returns its
 * length. */
static size_t snap_read_tail(const char *path, char *buf, size_t cap)
{
    HANDLE f;
    DWORD size;
    DWORD got = 0;
    DWORD from = 0;

    buf[0] = '\0';
    f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                    NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) {
        return 0;
    }
    size = GetFileSize(f, NULL);
    if (size == 0xFFFFFFFFUL) {
        size = 0;
    }
    if (size > cap - 8) {
        from = size - (DWORD)(cap - 8);
        SetFilePointer(f, (LONG)from, NULL, FILE_BEGIN);
        tr_copy(buf, "...\r\n", cap);
    }
    if (ReadFile(f, buf + strlen(buf), (DWORD)(cap - 1 - strlen(buf)), &got,
                 NULL)) {
        buf[(from != 0 ? 5 : 0) + got] = '\0';
    }
    CloseHandle(f);
    return strlen(buf);
}

/* The first cap - 1 bytes of a file, terminated: the head of /snapshot's
 * output, where its "files named" line is (record 25 section 15 item 8,
 * revision 25). */
static void snap_read_head(const char *path, char *buf, size_t cap)
{
    HANDLE f;
    DWORD got = 0;

    buf[0] = '\0';
    f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                    NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) {
        return;
    }
    if (ReadFile(f, buf, (DWORD)(cap - 1), &got, NULL)) {
        buf[got] = '\0';
    }
    CloseHandle(f);
}

/* A temporary file's path in %TEMP%, made empty. */
static int snap_temp(char *path)
{
    char dir[MAX_PATH];
    DWORD n = GetTempPathA(sizeof(dir), dir);

    if (n == 0 || n >= sizeof(dir)) {
        return 0;
    }
    return GetTempFileNameA(dir, "xtr", 0, path) != 0;
}

/* The words the user typed, as tr_snap.c's command line: /snapshot is
 * -report, /dump -dump, /probe -probe, and after it /c, /o and /nosysinfo
 * their dashed forms; a word of the user's own that begins with '-' is
 * refused, so no switch of the old tool is reached by its spelling.
 * Returns the count, or 0 having said why. */
static int snap_args(int argc, char **argv, char **av, int cap)
{
    int n = 0;
    int i;

    if (argc + 2 > cap) {
        printf("Too many words on the command line.\n");
        return 0;
    }
    av[n++] = "RDCUTR32";
    if (strcmp(argv[1], "/snaptest") == 0) {
        for (i = 2; i < argc; i++) {
            av[n++] = argv[i];
        }
        av[n] = NULL;
        return n;
    }
    if (argc == 3 && strcmp(argv[2], "/?") == 0) {
        av[n++] = "-help";
        av[n] = NULL;
        return n;
    }
    av[n++] = lstrcmpiA(argv[1], "/snapshot") == 0 ? "-report"
            : lstrcmpiA(argv[1], "/dump") == 0     ? "-dump"
                                                   : "-probe";
    for (i = 2; i < argc; i++) {
        const char *a = argv[i];
        if (a[0] == '-') {
            printf("%s is not taken: %s takes /c N, /o NAME and /nosysinfo "
                   "(/snapshot also a NAME).\nNothing was written.\n", a,
                   argv[1]);
            return 0;
        }
        av[n++] = lstrcmpiA(a, "/c") == 0          ? "-c"
                : lstrcmpiA(a, "/o") == 0          ? "-o"
                : lstrcmpiA(a, "/nosysinfo") == 0  ? "-nosysinfo"
                : lstrcmpiA(a, "/nonet") == 0      ? "-nonet"
                : lstrcmpiA(a, "/nokeys") == 0     ? "-nokeys"
                : lstrcmpiA(a, "/nocm") == 0       ? "-nocm"
                : lstrcmpiA(a, "/cmonly") == 0     ? "-cmonly"
                                                   : argv[i];
    }
    av[n] = NULL;
    return n;
}

/* Task 49.35: /snapshot takes every controller when no /c is given and
 * none of its words is refused (a word beginning with '-', /?), which
 * snap_args then answers as before. */
static int snap_all_wanted(int argc, char **argv)
{
    int i;

    for (i = 2; i < argc; i++) {
        /* /cmonly (task 49.37): an all-controllers run's own child for the
         * connection managers' state, the engine's run alone. */
        if (lstrcmpiA(argv[i], "/c") == 0 || argv[i][0] == '-' ||
            strcmp(argv[i], "/?") == 0 || lstrcmpiA(argv[i], "/cmonly") == 0) {
            return 0;
        }
    }
    return 1;
}

/* /snapshot [NAME] [/nosysinfo] with no /c: every controller into the
 * current directory, the message to the redirected output, else in a box;
 * with no xhci98 controller, the run for controller 0 as before, whose
 * device report says so. */
static int snap_all_cli(int argc, char **argv)
{
    static TR_SNAP_ONE cliSnap[TR_MAX_CTRL];
    static char msg[TR_SNAP_MSG_BYTES];
    int hcds[TR_MAX_CTRL];
    char cwd[MAX_PATH];
    char base[16];
    const char *given = NULL;
    int sysinfo = 1;
    int nh;
    int rc;
    int i;

    for (i = 2; i < argc; i++) {
        const char *name = NULL;

        if (lstrcmpiA(argv[i], "/nosysinfo") == 0) {
            sysinfo = 0;
            continue;
        }
        if (lstrcmpiA(argv[i], "/o") == 0) {
            /* /o NAME, as the engine takes it (record 25 section 15). */
            if (i + 1 >= argc) {
                printf("/o takes a NAME.%sNothing was written.%s", "\n", "\n");
                return 2;
            }
            name = argv[++i];
        } else if (argv[i][0] == '/') {
            printf("%s is not taken: /snapshot takes /c N, /o NAME and "
                   "/nosysinfo (also a NAME).%sNothing was written.%s",
                   argv[i], "\n", "\n");
            return 2;
        } else {
            name = argv[i];
        }
        if (given != NULL) {
            printf("/snapshot takes one NAME.%sNothing was written.%s", "\n",
                   "\n");
            return 2;
        }
        given = name;
    }
    if (given != NULL && !tr_snap_name_ok(given)) {
        printf("%s is not a name /snapshot takes (1 to 8 letters, digits, _ "
               "and -).%sNothing was written.%s", given, "\n", "\n");
        return 2;
    }
    if (GetCurrentDirectoryA(sizeof(cwd), cwd) == 0) {
        tr_copy(cwd, ".", sizeof(cwd));
    }
    /* This branch runs before WinMain has built the model: the tables and
     * the device tree first, so the controllers' Ours is known. */
    if (uc == NULL) {
        load_routines();
        uc = (UCTRL *)calloc(TR_MAX_CTRL, sizeof(UCTRL));
        up = (UPORT *)calloc(TR_MAX_UPORTS, sizeof(UPORT));
        tn = (TNODE *)calloc(TR_MAX_TNODES, sizeof(TNODE));
        if (uc == NULL || up == NULL || tn == NULL) {
            printf("Out of memory.%sNothing was written.%s", "\n", "\n");
            return 2;
        }
    }
    refresh_model(1);
    nh = snap_hcds(hcds, TR_MAX_CTRL);
    if (nh == 0) {
        char out[MAX_PATH];
        char args[96];
        static char said[2048];
        size_t j;

        tr_sprintf(args, sizeof(args), "/snapshot%s%s /c 0%s",
                   given != NULL ? " " : "", given != NULL ? given : "",
                   sysinfo ? "" : " /nosysinfo");
        rc = snap_child(args, cwd, out, 120000);
        said[0] = '\0';
        if (out[0] != '\0') {
            /* The child's own words: what it saved, or why it saved
             * nothing (a NAME already there, a directory not writable). */
            snap_read_tail(out, said, sizeof(said));
            DeleteFileA(out);
            /* Its CR LF to LF, as the rest of msg; printf adds the CR. */
            for (i = 0, j = 0; said[i] != '\0'; i++) {
                if (said[i] != '\r') {
                    said[j++] = said[i];
                }
            }
            said[j] = '\0';
        }
        if (rc == 0) {
            tr_sprintf(msg, sizeof(msg), "No controller here is driven by "
                       "rdcuxhci.sys: the device report alone was taken for "
                       "controller 0.\n%s", said);
        } else {
            tr_sprintf(msg, sizeof(msg), "No controller here is driven by "
                       "rdcuxhci.sys, and the device report for controller 0 "
                       "did not end well (exit %d).\n%s", rc,
                       said[0] != '\0' ? said : "It said nothing.");
        }
    } else {
        rc = snap_all(cwd, given, sysinfo, hcds, nh, cliSnap, base, msg,
                      sizeof(msg));
    }
    /* To the output, which run_snap shows in a box when it captured it.
     * The message's lines end in CR LF (tr_core.c's text); the output is
     * a text stream, which adds the CR itself. */
    {
        size_t r;
        size_t s = 0;

        for (r = 0; msg[r] != '\0'; r++) {
            if (msg[r] != '\r') {
                msg[s++] = msg[r];
            }
        }
        msg[s] = '\0';
    }
    printf("%s\n", msg);
    return rc;
}

/* A snapshot mode: its text to the redirected output, else, captured, to
 * a message box with the directory the files went to (shown on this
 * machine only; the files never name it). */
static int run_snap(int argc, char **argv)
{
    static char *av[72];
    static char text[6144];
    char tmp[MAX_PATH];
    char cwd[MAX_PATH];
    char *box;
    int capture = !stdout_redirected();
    int n;
    int rc;

    if (capture) {
        if (!snap_temp(tmp) || freopen(tmp, "w", stdout) == NULL) {
            say("The snapshot's text has nowhere to go: no temporary file "
                "could be made. Run it from a command prompt with its output "
                "redirected to a file.", 1);
            return 2;
        }
    }
    trSnapTest = strcmp(argv[1], "/snaptest") == 0;
    /* Task 49.35 (record 25 section 15 item 12): /snapshot with no /c, every
     * xhci98 controller, one set each, in the current directory. */
    if (!trSnapTest && lstrcmpiA(argv[1], "/snapshot") == 0 &&
        snap_all_wanted(argc, argv)) {
        rc = snap_all_cli(argc, argv);
        fflush(stdout);
        if (capture) {
            fclose(stdout);
            snap_read_tail(tmp, text, sizeof(text));
            DeleteFileA(tmp);
            if (text[0] != '\0') {
                MessageBoxA(NULL, text, "RDC USB Tree - snapshot",
                            MB_OK | (rc != 0 ? MB_ICONWARNING
                                             : MB_ICONINFORMATION));
            }
        }
        return rc;
    }
    n = snap_args(argc, argv, av, sizeof(av) / sizeof(av[0]));
    rc = (n == 0) ? 2 : tr_snap_main(n, av);
    fflush(stdout);
    if (!capture) {
        return rc;
    }
    fclose(stdout);
    snap_read_tail(tmp, text, sizeof(text));
    DeleteFileA(tmp);
    if (GetCurrentDirectoryA(sizeof(cwd), cwd) == 0) {
        cwd[0] = '\0';
    }
    box = (char *)malloc(strlen(text) + sizeof(cwd) + 64);
    if (box != NULL) {
        sprintf(box, "%s\r\n(The current directory is %s.)", text, cwd);
        MessageBoxA(NULL, box, "RDC USB Tree - snapshot",
                    MB_OK | (rc != 0 ? MB_ICONWARNING : MB_ICONINFORMATION));
        free(box);
    }
    return rc;
}

/* The private arguments identify the inherited handles without changing
 * the collector's environment. */
static const char snapGuardMode[] = "/snapshot-child";

static void snap_guard_command(char *cmd, size_t cap, const char *exe,
                               HANDLE parent, HANDLE stop, const char *args)
{
    char parentText[2 * sizeof(HANDLE) + 3];
    char stopText[2 * sizeof(HANDLE) + 3];

    sprintf(parentText, "%p", (void *)parent);
    sprintf(stopText, "%p", (void *)stop);
    tr_sprintf(cmd, cap, "\"%s\" %s %s %s %s", exe, snapGuardMode,
               parentText, stopText, args);
}

static HANDLE snap_guard_handle(const char *text)
{
    static const char hex[] = "0123456789ABCDEF";
    size_t value = 0;
    size_t digits = 0;

    if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
        text += 2;
    }
    while (*text != '\0' && digits < 2 * sizeof(value)) {
        int c = (unsigned char)*text++;
        const char *digit = strchr(hex, c >= 'a' && c <= 'f' ? c - 'a' + 'A' : c);

        if (digit == NULL) {
            return NULL;
        }
        value = (value << 4) | (size_t)(digit - hex);
        digits++;
    }
    return *text == '\0' ? (HANDLE)value : NULL;
}

static DWORD WINAPI snap_guard_watch(LPVOID param)
{
    HANDLE *handles = (HANDLE *)param;

    WaitForMultipleObjects(2, handles, FALSE, INFINITE);
    ExitProcess(INST_EXIT_FAILED);
    return 0;
}

static int snap_guard_start(int argc, char **argv)
{
    static HANDLE handles[2];
    HANDLE thread;
    DWORD id;

    if (argc < 2 || strcmp(argv[1], snapGuardMode) != 0) {
        return 0;
    }
    if (argc < 4) {
        ExitProcess(INST_EXIT_FAILED);
    }
    handles[0] = snap_guard_handle(argv[2]);
    handles[1] = snap_guard_handle(argv[3]);
    if (handles[0] == NULL || handles[1] == NULL ||
        handles[0] == INVALID_HANDLE_VALUE || handles[1] == INVALID_HANDLE_VALUE ||
        WaitForMultipleObjects(2, handles, FALSE, 0) != WAIT_TIMEOUT) {
        ExitProcess(INST_EXIT_FAILED);
    }
    thread = CreateThread(NULL, 0, snap_guard_watch, handles, 0, &id);
    if (thread == NULL) {
        ExitProcess(INST_EXIT_FAILED);
    }
    CloseHandle(thread);
    if (argc == 4) {
        /* The self-test probe has no snapshot work. Only the guard ends it. */
        Sleep(INFINITE);
        ExitProcess(INST_EXIT_FAILED);
    }
    if (lstrcmpiA(argv[4], "/snapshot") != 0) {
        ExitProcess(INST_EXIT_FAILED);
    }
    argv[3] = argv[0];
    return 1;
}

static HANDLE snap_output_open(const char *path, SECURITY_ATTRIBUTES *sa)
{
    /* An ordinary report may have to remove its output while the child
     * still holds the inherited handle. NT 3.x rejects delete sharing. */
    DWORD share = tr_snap_share_mode(envNt, envMajor);

    return CreateFileA(path, GENERIC_WRITE, share, sa, CREATE_ALWAYS,
                       FILE_ATTRIBUTE_NORMAL, NULL);
}

/* This executable run with `args` in `dir`, its output to a temporary
 * file whose path comes back in outPath; waits up to waitMs. Returns the
 * exit code, -1 when it did not start or timed out and was ended, or
 * -2 on a supervisor stop or when a child may still be writing dumps. */
static int snap_child(const char *args, const char *dir, char *outPath,
                      DWORD waitMs)
{
    char exe[MAX_PATH];
    char cmd[MAX_PATH * 2 + 128];
    SECURITY_ATTRIBUTES sa;
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    HANDLE out;
    HANDLE parent = NULL;
    HANDLE stop = NULL;
    DWORD code = (DWORD)-1;
    int tracked = colSnapGate != NULL;
    int started;

    outPath[0] = '\0';
    if (GetModuleFileNameA(NULL, exe, sizeof(exe)) == 0 || !snap_temp(outPath)) {
        outPath[0] = '\0';
        return -1;
    }
    memset(&sa, 0, sizeof(sa));
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    out = snap_output_open(outPath, &sa);
    if (out == INVALID_HANDLE_VALUE) {
        DeleteFileA(outPath);
        outPath[0] = '\0';
        return -1;
    }
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    si.hStdOutput = out;
    si.hStdError = out;
    if (tracked) {
        HANDLE self = GetCurrentProcess();

        if (!col_snap_lock(INFINITE)) {
            CloseHandle(out);
            return -1;
        }
        tr_copy(colSnapDir, dir != NULL ? dir : "", sizeof(colSnapDir));
        tr_copy(colSnapOut, outPath, sizeof(colSnapOut));

        if (col_snap_stopped()) {
            ReleaseMutex(colSnapGate);
            CloseHandle(out);
            return -2;
        }
        parent = OpenProcess(SYNCHRONIZE, TRUE, GetCurrentProcessId());
        if (parent == NULL ||
            !DuplicateHandle(self, colSnapStop, self, &stop, SYNCHRONIZE,
                             TRUE, 0)) {
            if (parent != NULL) {
                CloseHandle(parent);
            }
            ReleaseMutex(colSnapGate);
            CloseHandle(out);
            return -1;
        }
        snap_guard_command(cmd, sizeof(cmd), exe, parent, stop, args);
    } else {
        tr_sprintf(cmd, sizeof(cmd), "\"%s\" %s", exe, args);
    }
    started = CreateProcessA(exe, cmd, NULL, NULL, TRUE, 0, NULL, dir, &si, &pi);
    if (tracked) {
        CloseHandle(stop);
        CloseHandle(parent);
    }
    if (!started) {
        if (tracked) {
            ReleaseMutex(colSnapGate);
        }
        CloseHandle(out);
        return -1;
    }
    if (tracked) {
        HANDLE child;

        if (colSnapBeforePublish != NULL) {
            colSnapBeforePublish(pi.hProcess);
        }
        started = col_snap_duplicate(pi.hProcess, &child);
        if (started) {
            /* The child watches its inherited handles even before publication. */
            col_snap_exchange(child);
            started = !col_snap_stopped();
        }
        if (!started) {
            TerminateProcess(pi.hProcess, INST_EXIT_FAILED);
        }
        ReleaseMutex(colSnapGate);
    }
    CloseHandle(out);
    CloseHandle(pi.hThread);
    if (WaitForSingleObject(pi.hProcess, waitMs) != WAIT_OBJECT_0) {
        TerminateProcess(pi.hProcess, 2);
        /* Task 49.35: at most ten seconds more for an ordinary report.
         * A supervised child must stay published while it can write. */
        if (WaitForSingleObject(pi.hProcess, 10000) != WAIT_OBJECT_0) {
            if (tracked) {
                WaitForSingleObject(pi.hProcess, INFINITE);
            } else {
                code = (DWORD)-2;
            }
        }
    } else if (!started || !GetExitCodeProcess(pi.hProcess, &code)) {
        code = (DWORD)-1;
    }
    if (tracked) {
        HANDLE child = col_snap_exchange(NULL);

        if (child != NULL) {
            CloseHandle(child);
        }
        if (col_snap_stopped()) {
            code = (DWORD)-2;
        }
    }
    CloseHandle(pi.hProcess);
    return (int)code;
}

/* The /c number of a controller, from the door name it was found by, or
 * -1. XHCITR /snapshot /c N opens XHCI98HC<N> on NT and, when there is no
 * such name, HCD<N> (a driver before 3.3.0.0); HCD<N> on 98 SE and ME.
 * The XHCI98HC scan runs first, so a 3.3.0.0 controller on 2000 or XP,
 * found again by its HCD<m> alias, keeps its XHCI98HC number. */
static int snap_hcd_number(const UCTRL *c)
{
    const char *q;
    int n = 0;

    if (envNt && strncmp(c->Hcd, "RDCUXHC", 7) == 0) {
        q = c->Hcd + 7;
    } else if (strncmp(c->Hcd, "HCD", 3) == 0) {
        q = c->Hcd + 3;
    } else {
        return -1;
    }
    if (*q < '0' || *q > '9') {
        return -1;
    }
    while (*q >= '0' && *q <= '9' && n < 1000) {
        n = n * 10 + (*q++ - '0');
    }
    return *q == '\0' ? n : -1;
}

static int snap_say(HANDLE f, const char *text);

/* A whole file appended to the report, in pieces: 1 done, 2 the file
 * could not be opened (nothing written), 0 a write to the report failed,
 * -1 a read failed part way (the report says so). */
static int snap_append(HANDLE f, const char *path)
{
    static char buf[8192];
    HANDLE in;
    DWORD got;
    DWORD w;
    int ok = 1;

    in = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                     FILE_ATTRIBUTE_NORMAL, NULL);
    if (in == INVALID_HANDLE_VALUE) {
        return 2;
    }
    for (;;) {
        if (!ReadFile(in, buf, sizeof(buf), &got, NULL)) {
            ok = -1;
            break;
        }
        if (got == 0) {
            break;
        }
        if (!WriteFile(f, buf, got, &w, NULL) || w != got) {
            ok = 0;
            break;
        }
    }
    CloseHandle(in);
    if (ok == -1) {
        /* What was read stands; the report says it is cut short. */
        return snap_say(f, "\r\n[cut short: the file could not be read "
                           "to its end]\r\n") ? -1 : 0;
    }
    return (ok && WriteFile(f, "\r\n", 2, &w, NULL) && w == 2) ? 1 : 0;
}

static int snap_say(HANDLE f, const char *text)
{
    DWORD w;
    DWORD n = (DWORD)strlen(text);

    return WriteFile(f, text, n, &w, NULL) && w == n;
}

/* A directory of this run's own under %TEMP%, made new. */
static int snap_temp_dir(char *dir, size_t cap)
{
    char tdir[MAX_PATH];
    DWORD n = GetTempPathA(sizeof(tdir), tdir);
    int k;

    if (n == 0 || n >= sizeof(tdir)) {
        return 0;
    }
    for (k = 0; k < 16; k++) {
        tr_sprintf(dir, cap, "%sxtr%lX-%lX-%d", tdir,
                   (unsigned long)GetCurrentProcessId(),
                   (unsigned long)GetTickCount(), k);
        if (CreateDirectoryA(dir, NULL)) {
            return 1;
        }
    }
    return 0;
}

/* Task 49.35 (record 25 section 15 item 12): every xhci98 controller's
 * door number, as Save Report lists them. */
static int snap_hcds(int *hcds, int cap)
{
    int n = 0;
    int i;
    int h;

    if (ucCount == 0) {
        usb_controllers();
    }
    for (i = 0; i < ucCount && n < cap; i++) {
        if (uc[i].Ours && (h = snap_hcd_number(&uc[i])) >= 0) {
            hcds[n++] = h;
        }
    }
    return n;
}

/* Only "no such file" is absence: a name that cannot be looked at for any
 * other reason counts as taken, as the engine's own names do. */
static int snap_exists_in(const char *name, void *context)
{
    char path[MAX_PATH + 32];
    DWORD err;

    /* acpi_path: a folder picked at a drive's root ends with its own
     * backslash, which a second one after it doubled; on 98 SE every name
     * then read as taken (task 49.37's window leg, C: picked). */
    acpi_path(path, sizeof(path), (const char *)context, name);
    if (GetFileAttributesA(path) != 0xFFFFFFFFUL) {
        return 1;
    }
    err = GetLastError();
    return (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND) ? 0
                                                                        : 1;
}

/*
 * The connection managers' state of an all-controllers run (task 49.37,
 * record 25 section 23 item 11): taken once, after the controllers, by a
 * child run of its own (/snapshot BASE /cmonly) started in dir - the same
 * reason the controllers' runs are children: the engine's state is
 * process-wide, and a quick save's worker allocates nothing and changes no
 * directory. The message gains the line naming the images the child says
 * it wrote (item 7), or why none was kept; the exit takes the child's
 * clash (8) or a file not written in full (3), the run's 9 kept.
 */
static int snap_cms(const char *dir, const char *base, int sysinfo, int rc,
                    char *msg, size_t cap)
{
    char text[8192];
    char out[MAX_PATH];
    char args[64];
    char line[TR_CMS_SAVED_LINE_MAX];
    char sfx[16];
    int raw[16];
    int child;
    int n;

    if (base == NULL || base[0] == '\0') {
        return rc;
    }
    tr_sprintf(args, sizeof(args), "/snapshot %s /cmonly%s", base,
               sysinfo ? "" : " /nosysinfo");
    child = snap_child(args, dir, out, 120000);
    text[0] = '\0';
    if (out[0] != '\0') {
        snap_read_head(out, text, sizeof(text));
        if (child != -2) {
            DeleteFileA(out);
        }
    }
    n = tr_cms_saved_files(text, base, sfx, raw, 16);
    tr_cms_saved_line(line, sizeof(line), base, sfx, raw, n);
    if (child == 8) {
        tr_sprintf(line, sizeof(line), "The Thunderbolt / USB4 state was "
                   "not saved: a file of its name was made by something "
                   "else meanwhile.");
        if (rc != 9 && rc < 8) {
            rc = 8;
        }
    } else if (child == -2) {
        /* As a controller's run that would not end: it may still write. */
        tr_sprintf(line, sizeof(line), "The Thunderbolt / USB4 state was "
                   "not taken: its run did not end, and may still be "
                   "writing.");
        rc = 9;
    } else if (child == -1) {
        tr_sprintf(line, sizeof(line), "The Thunderbolt / USB4 state was "
                   "not taken: its run did not start, or did not end within "
                   "two minutes.");
        if (rc != 9 && rc < 2) {
            rc = 2;
        }
    } else if (child == 3) {
        /* A .CT<n> or .CB<n> not written in full: said, beside the files
         * that were. */
        if (line[0] != '\0') {
            if (strlen(line) + 40 < sizeof(line)) {
                strcat(line, " Not every one was written in full.");
            }
        } else {
            tr_sprintf(line, sizeof(line), "The Thunderbolt / USB4 state "
                       "was not saved in full: a file of it could not be "
                       "written.");
        }
        if (rc != 9 && rc < 3) {
            rc = 3;
        }
    } else if (child != 0) {
        tr_sprintf(line, sizeof(line), "The Thunderbolt / USB4 state was "
                   "not taken: its run ended with %d.", child);
        if (rc != 9 && rc < 2) {
            rc = 2;
        }
    }
    if (line[0] != '\0' && strlen(msg) + strlen(line) + 3 < cap) {
        strcat(msg, "\n\n");
        strcat(msg, line);
    }
    return rc;
}

/*
 * Every controller's snapshot into dir: BASE chosen first over the whole
 * set (tr_snap_pick_base); for each controller /snapshot BASE /c k run in a
 * scratch directory of its own, its BASE.DEV, .TXT, .BIN and .PSC moved
 * into dir as BASE.D<k>, .T<k>, .B<k> and .P<k>, never replacing a file;
 * a scratch directory left only when a move failed. The message into msg,
 * BASE into base (9 bytes, empty when none was chosen); returns the run's
 * exit (tr_snap_saved_all; 6 or 7 when no BASE could be chosen).
 */
static int snap_all(const char *dir, const char *given, int sysinfo,
                    const int *hcds, int nh, TR_SNAP_ONE *one, char *base,
                    char *msg, size_t cap)
{
    static const char *const ext[TR_SNAP_FILES] = {
        ".DEV", ".TXT", ".BIN", ".PSC"
    };
    static const char kinds[TR_SNAP_FILES] = { 'D', 'T', 'B', 'P' };
    char sd[MAX_PATH];
    char out[MAX_PATH];
    char args[96];
    char from[MAX_PATH + 32];
    char to[MAX_PATH + 32];
    SYSTEMTIME st;
    int pick;
    int moved;
    int i;
    int f;
    char c;

    GetLocalTime(&st);
    pick = tr_snap_pick_base(given, st.wMonth, st.wDay, st.wHour,
                             st.wMinute, snap_exists_in, (void *)dir, base);
    if (pick != TR_PICK_OK) {
        if (pick == TR_PICK_NAME) {
            tr_sprintf(msg, cap, "No snapshot was saved: %s is not a name "
                       "/snapshot takes (1 to 8 letters, digits, _ and -).",
                       given);
            return 2;
        }
        if (pick == TR_PICK_CLOCK) {
            tr_sprintf(msg, cap, "No snapshot was saved in %s: the clock "
                       "does not give a date and time to name it by.", dir);
            return 7;
        }
        if (given != NULL) {
            tr_sprintf(msg, cap, "No snapshot was saved in %s: files named "
                       "%s are there already.", dir, given);
        } else {
            tr_sprintf(msg, cap, "No snapshot was saved in %s: all 26 "
                       "names for this minute are taken.", dir);
        }
        return 6;
    }
    for (i = 0; i < nh; i++) {
        memset(&one[i], 0, sizeof(one[i]));
        one[i].Hcd = hcds[i];
        tr_sprintf(one[i].Door, sizeof(one[i].Door), "%s%d",
                   envNt ? "RDCUXHC" : "HCD", hcds[i]);
        c = tr_snap_kchar(hcds[i]);
        if (c == 0) {
            one[i].Rc = 2;
            continue;
        }
        if (!snap_temp_dir(sd, sizeof(sd))) {
            one[i].Rc = -1;
            continue;
        }
        /* The Thunderbolt networking section is the machine's: written
         * once, in the first controller's device report (/nonet on the
         * others). */
        tr_sprintf(args, sizeof(args), "/snapshot %s /c %d%s%s /nocm", base,
                   hcds[i], sysinfo ? "" : " /nosysinfo",
                   i == 0 ? "" : " /nonet /nokeys");
        one[i].Rc = snap_child(args, sd, out, 120000);
        if (one[i].Rc == -2) {
            /* It may still be writing: its directory and output stay. */
            tr_copy(one[i].Scratch, sd, sizeof(one[i].Scratch));
            continue;
        }
        if (out[0] != '\0') {
            DeleteFileA(out);
        }
        moved = 1;
        for (f = 0; f < TR_SNAP_FILES; f++) {
            tr_sprintf(from, sizeof(from), "%s\\%s%s", sd, base, ext[f]);
            if (GetFileAttributesA(from) == 0xFFFFFFFFUL) {
                continue;
            }
            one[i].Have[f] = 1;
            tr_sprintf(from, sizeof(from), "%s.%c%c", base, kinds[f], c);
            acpi_path(to, sizeof(to), dir, from);
            tr_sprintf(from, sizeof(from), "%s\\%s%s", sd, base, ext[f]);
            one[i].Moved[f] = MoveFileA(from, to) != 0;
            if (!one[i].Moved[f]) {
                moved = 0;
            }
        }
        if (moved) {
            for (f = 0; f < TR_SNAP_FILES; f++) {
                tr_sprintf(from, sizeof(from), "%s\\%s%s.TMP", sd, base,
                           ext[f]);
                DeleteFileA(from);
            }
            RemoveDirectoryA(sd);
        } else {
            tr_copy(one[i].Scratch, sd, sizeof(one[i].Scratch));
        }
    }
    /* After every controller, the machine-wide part taken once into dir:
     * the connection managers' state (task 49.37, record 25 section 23
     * item 11), by this process, the children having left it out. */
    return snap_cms(dir, base, sysinfo,
                    tr_snap_saved_all(dir, base, one, nh, msg, cap), msg,
                    cap);
}

static void report_snap_remove(const char *dir)
{
    static const char *const ext[] = { ".DEV", ".TXT", ".BIN", ".PSC" };
    char file[MAX_PATH + 16];
    int k;

    tr_cms_remove(dir, "RDCUTR32");
    for (k = 0; k < 4; k++) {
        tr_sprintf(file, sizeof(file), "%s\\RDCUTR32%s", dir, ext[k]);
        DeleteFileA(file);
        tr_sprintf(file, sizeof(file), "%s\\RDCUTR32%s.TMP", dir, ext[k]);
        DeleteFileA(file);
    }
    RemoveDirectoryA(dir);
}

/* The report's snapshot part (section 15): one /snapshot run per xhci98
 * controller, each in a new directory under %TEMP%, as a child process of
 * this executable. The .DEV, the machine's device report, comes from the
 * first run - and with no xhci98 controller listed, from a run for
 * controller 0 that may take no dump, since the .DEV is written before
 * any controller is opened and reports exactly that case. Each dump's
 * .TXT follows, whole, at every level: from 3.5.0.0 a level 4 dump, with
 * the kernel addresses its ring holds, is no longer left out (the owner;
 * section 3.5). The files are removed after;
 * the raw .BIN and .PSC never reach the report. */
static int report_snapshots(HANDLE f)
{
    int hcds[TR_MAX_CTRL];
    char dir[MAX_PATH];
    char out[MAX_PATH];
    char file[MAX_PATH + 16];
    char args[64];
    char line[200];
    int nh = 0;
    int ok;
    int devDone = 0;
    int cmsDone = 0;
    int i;

    for (i = 0; i < ucCount && nh < TR_MAX_CTRL; i++) {
        int h;
        if (uc[i].Ours && (h = snap_hcd_number(&uc[i])) >= 0) {
            hcds[nh++] = h;
        }
    }
    ok = snap_say(f, "Snapshot (the device report and the dumps RDCUTR32 "
                     "/snapshot writes)\r\n\r\n");
    for (i = 0; i < (nh == 0 ? 1 : nh) && ok; i++) {
        int hcd = nh == 0 ? 0 : hcds[i];
        int rc;

        if (!snap_temp_dir(dir, sizeof(dir))) {
            tr_sprintf(line, sizeof(line), "Controller %d: no snapshot: no temporary "
                       "directory could be made.\r\n\r\n", hcd);
            ok = snap_say(f, line);
            continue;
        }
        /* Task 50.29: the driver keys are under each device above. */
        tr_sprintf(args, sizeof(args), "/snapshot RDCUTR32 /c %d /nokeys", hcd);
        rc = snap_child(args, dir, out, 120000);
        if (!tr_col_snap_output_owned(rc, colSnapGate != NULL)) {
            return 0;
        }
        if (out[0] != '\0') {
            DeleteFileA(out);
        }
        /* The child's own outcome first (its exit codes are /snapshot's,
         * record 25 section 15): 0 both complete, 3 the dump's .TXT
         * incomplete, 4 no dump (the .DEV says why), 5 the .DEV
         * incomplete; anything else is said with its number. */
        tr_sprintf(line, sizeof(line), "Controller %d: snapshot %s (exit %d)\r\n",
                   hcd,
                   rc == 0   ? "complete"
                   : rc == 3 ? "taken, but its dump .TXT is NOT complete"
                   : rc == 4 ? "taken: the device report, no dump"
                   : rc == 5 ? "taken, but its device report is NOT complete"
                   : rc == -1 ? "not run, or not ended within two minutes"
                   : rc == -2 ? "not ended, and still running when ended"
                              : "not complete",
                   rc);
        ok = snap_say(f, line);
        if (rc == -2) {
            /* Task 49.35: leave any dumps the child may still be writing. */
            continue;
        }
        if (rc != -1) {
            int got;

            if (!devDone) {
                tr_sprintf(file, sizeof(file), "%s\\RDCUTR32.DEV", dir);
                got = snap_append(f, file);
                if (got == 2) {
                    ok = ok && snap_say(f, "No device report was written."
                                           "\r\n\r\n");
                } else {
                    devDone = 1;
                    ok = ok && got == 1;
                }
            }
            tr_sprintf(file, sizeof(file), "%s\\RDCUTR32.TXT", dir);
            if (GetFileAttributesA(file) == 0xFFFFFFFFUL) {
                if (nh != 0) {
                    tr_sprintf(line, sizeof(line), "Controller %d: no dump (the "
                               "snapshot answered %d; the device report says "
                               "why).\r\n\r\n", hcd, rc);
                    ok = ok && snap_say(f, line);
                }
            } else {
                ok = ok && snap_append(f, file) == 1;
            }
            /* The connection managers' state, once (record 25 section 23):
             * every run takes it, the first run's is the report's. */
            if (!cmsDone) {
                cmsDone = 1;
                ok = ok && tr_cms_append(f, dir, "RDCUTR32");
            }
        }
        report_snap_remove(dir);
    }
    return ok;
}

/* File > Save Snapshot...: /snapshot in a folder the user picks, for the
 * first xhci98 controller, and a short message of where its files went
 * (record 25 section 15 item 8, revision 25: the engine's whole text in a
 * message box was taller than a 640 by 480 screen). */
#ifdef RDCU_TREE_EARLY
typedef struct _TR_FOLDER {
    const char *Title;
    char *Path;
} TR_FOLDER;

static BOOL CALLBACK folder_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    TR_FOLDER *folder;
    DWORD attrs;

    if (msg == WM_INITDIALOG) {
        folder = (TR_FOLDER *)lp;
        SetWindowLongA(dlg, DWL_USER, (LONG)folder);
        SetWindowTextA(dlg, folder->Title);
        SendDlgItemMessageA(dlg, IDC_FOLDER_PATH, EM_LIMITTEXT, MAX_PATH - 1, 0);
        return TRUE;
    }
    if (msg == WM_COMMAND) {
        switch (LOWORD(wp)) {
        case IDOK:
            folder = (TR_FOLDER *)GetWindowLongA(dlg, DWL_USER);
            GetDlgItemTextA(dlg, IDC_FOLDER_PATH, folder->Path, MAX_PATH);
            attrs = GetFileAttributesA(folder->Path);
            if (attrs == (DWORD)-1 || !(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
                MessageBoxA(dlg, "Enter the path of an existing folder.",
                            folder->Title, MB_OK | MB_ICONWARNING);
                SetFocus(GetDlgItem(dlg, IDC_FOLDER_PATH));
                return TRUE;
            }
            EndDialog(dlg, IDOK);
            return TRUE;
        case IDCANCEL:
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
    }
    return FALSE;
}
#endif

static int pick_save_folder(const char *title, char *dir)
{
    BROWSEINFOA bi;
    LPITEMIDLIST pidl;
    IMalloc *m;
    int havePath;

#ifdef RDCU_TREE_EARLY
    /* An absent shell picker needs a fallback. Cancel from a working
     * picker is the user's decision and must end the command. */
    if (!tr_shell_has_folder_picker()) {
        TR_FOLDER folder;
        folder.Title = title;
        folder.Path = dir;
        return DialogBoxParamA(hInst, MAKEINTRESOURCEA(IDD_FOLDER), hMain,
                               folder_proc, (LPARAM)&folder) == IDOK;
    }
#endif
    memset(&bi, 0, sizeof(bi));
    bi.hwndOwner = hMain;
    bi.pszDisplayName = dir;
    bi.lpszTitle = title;
    bi.ulFlags = BIF_RETURNONLYFSDIRS;
    pidl = SHBrowseForFolderA(&bi);
    if (pidl == NULL) {
        return 0;
    }
    dir[0] = '\0';
    havePath = SHGetPathFromIDListA(pidl, dir);
    if (SHGetMalloc(&m) == NOERROR) {
        m->lpVtbl->Free(m, pidl);
        m->lpVtbl->Release(m);
    }
    return havePath && dir[0] != '\0';
}

static void save_snapshot_dialog(void)
{
    static TR_SNAP_ONE dlgSnap[TR_MAX_CTRL];
    static char box[TR_SNAP_MSG_BYTES];
    int hcds[TR_MAX_CTRL];
    int nh;
    char head[1024];
    char name[16];
    char dir[MAX_PATH];
    char out[MAX_PATH];
    char args[64];
    HCURSOR old;
    int hcd = -1;
    int rc;
    int i;

    for (i = 0; i < ucCount && hcd < 0; i++) {
        if (uc[i].Ours) {
            hcd = snap_hcd_number(&uc[i]);
        }
    }
    if (hcd < 0) {
        MessageBoxA(hMain, "No controller here is driven by rdcuxhci.sys, so "
                    "there is nothing to take a snapshot of.",
                    "RDC USB Tree", MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (!pick_save_folder("Save the snapshot in:", dir)) {
        return;
    }
    /* Task 49.35 (record 25 section 15 item 12): every xhci98
     * controller, one set each. */
    nh = snap_hcds(hcds, TR_MAX_CTRL);
    old = SetCursor(LoadCursor(NULL, IDC_WAIT));
    rc = snap_all(dir, NULL, 1, hcds, nh, dlgSnap, name, box, sizeof(box));
    SetCursor(old);
    (void)args;
    (void)out;
    (void)head;
    set_snapshot_file(dir, box, sizeof(box));
    MessageBoxA(hMain, box, "RDC USB Tree - snapshot",
                MB_OK | (rc != 0 ? MB_ICONWARNING : MB_ICONINFORMATION));
}

/* ======================================================================== */
/* The firmware tables (task 46.21; record 25 section 21)                    */
/* ======================================================================== */

typedef UINT (WINAPI *PFN_TRENUMFW)(DWORD, PVOID, DWORD);
typedef UINT (WINAPI *PFN_TRGETFW)(DWORD, DWORD, PVOID, DWORD);

#define ACPI_PROVIDER       0x41435049UL    /* 'ACPI' */
#define ACPI_DSDT_ID        0x54445344UL    /* "DSDT" as its bytes */
#define ACPI_XSDT_ID        0x54445358UL    /* "XSDT" */
#define ACPI_RSDT_ID        0x54445352UL    /* "RSDT" */
#define ACPI_NT_IDS         256
#define ACPI_NT_TABLE_MAX   0x100000UL
#define ACPI_NT_ALL_MAX     0x800000UL
#define ACPI_REG_STORE      0x400000UL

/* What a gathering holds: the tables (pointing into bufs), and the
 * buffers to free. */
typedef struct _ACPI_SET {
    TR_ACPI A;
    unsigned char *Buf[TR_ACPI_MAX + 1];
    int Bufs;
} ACPI_SET;

static void acpi_free(ACPI_SET *s)
{
    int i;

    for (i = 0; i < s->Bufs; i++) {
        free(s->Buf[i]);
    }
    s->Bufs = 0;
}

/* NT: one table by id, its size asked first; NULL when not given. */
static unsigned char *acpi_nt_one(PFN_TRGETFW get, DWORD id, TR_U32 *bytes)
{
    unsigned char *b;
    UINT n;
    UINT m;

    *bytes = 0;
    n = get(ACPI_PROVIDER, id, NULL, 0);
    if (n < 4 || n > ACPI_NT_TABLE_MAX) {
        return NULL;
    }
    b = (unsigned char *)malloc(n);
    if (b == NULL) {
        return NULL;
    }
    m = get(ACPI_PROVIDER, id, b, n);
    if (m != n) {
        free(b);
        return NULL;
    }
    *bytes = (TR_U32)n;
    return b;
}

/* NT with the interface: the list, each distinct id once, DSDT by name
 * when the list lacks it. Returns TR_ACPI_M_SAVED with tables, or the
 * message kind that says why not. */
static int acpi_nt(ACPI_SET *s)
{
    HMODULE k32 = GetModuleHandleA("kernel32.dll");
    PFN_TRENUMFW en;
    PFN_TRGETFW get;
    DWORD ids[ACPI_NT_IDS];
    unsigned char *b;
    TR_U32 bytes;
    TR_U32 all = 0;
    UINT n;
    UINT m;
    int count;
    int listed;
    int dsdt = 0;
    int i;
    int j;

    en = k32 != NULL ? (PFN_TRENUMFW)GetProcAddress(k32,
                                                    "EnumSystemFirmwareTables")
                     : NULL;
    get = k32 != NULL ? (PFN_TRGETFW)GetProcAddress(k32,
                                                    "GetSystemFirmwareTable")
                      : NULL;
    if (en == NULL || get == NULL) {
        return TR_ACPI_M_NO_API;
    }
    s->A.Source = TR_ACPI_SRC_NT;
    /* The list whole or not at all: a size past the bound, or a second
     * answer that is not a whole list within the first's size, is no
     * list (nothing saved, not the DSDT alone). */
    n = en(ACPI_PROVIDER, NULL, 0);
    if (n < sizeof(DWORD) || n > sizeof(ids) || (n % sizeof(DWORD)) != 0) {
        return TR_ACPI_M_NT_NONE;
    }
    m = en(ACPI_PROVIDER, ids, n);
    if (m < sizeof(DWORD) || m > n || (m % sizeof(DWORD)) != 0) {
        return TR_ACPI_M_NT_NONE;
    }
    count = (int)(m / sizeof(DWORD));
    for (i = 0; i < count; i++) {
        for (j = 0; j < i && ids[j] != ids[i]; j++) {
        }
        if (j < i) {
            continue;       /* asked at its first */
        }
        listed = 0;
        for (j = i; j < count; j++) {
            if (ids[j] == ids[i]) {
                listed++;
            }
        }
        if (ids[i] == ACPI_DSDT_ID) {
            dsdt = 1;
        }
        b = acpi_nt_one(get, ids[i], &bytes);
        if (b == NULL || bytes > ACPI_NT_ALL_MAX - all ||
            s->Bufs >= TR_ACPI_MAX || !tr_acpi_add(&s->A, b, bytes, listed)) {
            free(b);
            continue;
        }
        all += bytes;
        s->Buf[s->Bufs++] = b;
    }
    if (!dsdt) {
        b = acpi_nt_one(get, ACPI_DSDT_ID, &bytes);
        if (b != NULL && bytes <= ACPI_NT_ALL_MAX - all &&
            s->Bufs < TR_ACPI_MAX && tr_acpi_add(&s->A, b, bytes, 1)) {
            s->Buf[s->Bufs++] = b;
            s->A.DsdtAsked = 1;
            all += bytes;
        } else {
            free(b);
        }
    }
    /* The root table by name, which the list does not name: the XSDT,
     * else the RSDT; the first that comes is saved. */
    for (i = 0; i < count && ids[i] != ACPI_XSDT_ID && ids[i] != ACPI_RSDT_ID;
         i++) {
    }
    if (i == count) {
        b = acpi_nt_one(get, ACPI_XSDT_ID, &bytes);
        if (b == NULL) {
            b = acpi_nt_one(get, ACPI_RSDT_ID, &bytes);
        }
        if (b != NULL && bytes <= ACPI_NT_ALL_MAX - all &&
            s->Bufs < TR_ACPI_MAX && tr_acpi_add(&s->A, b, bytes, 1)) {
            s->Buf[s->Bufs++] = b;
            s->A.RootAsked = 1;
        } else {
            free(b);
        }
    }
    return s->A.Count != 0 ? TR_ACPI_M_SAVED : TR_ACPI_M_NT_NONE;
}

/* 98 SE and ME: the body of NHI k's query device, part by part, its first
 * answer of the epoch the tree's query answer had. Returns 1 with the
 * tables in s, else 0 with *state the reason (CM_QA_S_*, 0 not served,
 * -1 an answer not read). */
static int acpi_door(int k, ACPI_SET *s, long *state)
{
    unsigned char *part;
    unsigned char *body = NULL;
    TR_QAHDR first;
    TR_QAHDR h;
    DWORD got;
    DWORD at;
    HANDLE dev;
    int ok = 0;

    *state = -1;
    part = (unsigned char *)malloc(CM_QA_ASK_BYTES);
    dev = open_device(nhi[k].QName);
    if (part == NULL || dev == INVALID_HANDLE_VALUE) {
        goto done;
    }
    at = 0;
    got = 0;
    if (!DeviceIoControl(dev, CM_QA_IOCTL, &at, sizeof(at), part,
                         CM_QA_ASK_BYTES, &got, NULL)) {
        if (GetLastError() == ERROR_INVALID_FUNCTION ||
            GetLastError() == ERROR_NOT_SUPPORTED) {
            *state = 0;
        }
        goto done;
    }
    if (got > CM_QA_ASK_BYTES || !tr_qa_header(part, got, &first) ||
        first.EpochLo != nhi[k].Q.EpochLo ||
        first.EpochHi != nhi[k].Q.EpochHi || first.PartAt != 0) {
        goto done;
    }
    s->A.State = first.State;
    s->A.Outcome = first.Outcome;
    s->A.Tier = first.Tier;
    s->A.Flags = first.Flags;
    if (first.State != CM_QA_S_KEPT || first.BodyBytes == 0) {
        *state = (long)first.State;
        goto done;
    }
    body = (unsigned char *)malloc(first.BodyBytes);
    if (body == NULL) {
        goto done;
    }
    memcpy(body, part + CM_QA_HDR_BYTES, first.PartBytes);
    at = first.PartBytes;
    while (at < first.BodyBytes) {
        DWORD from = at;
        got = 0;
        if (!DeviceIoControl(dev, CM_QA_IOCTL, &from, sizeof(from), part,
                             CM_QA_ASK_BYTES, &got, NULL) ||
            got > CM_QA_ASK_BYTES || !tr_qa_header(part, got, &h) ||
            !tr_qa_same(&first, &h, at) || h.PartBytes == 0) {
            goto done;
        }
        memcpy(body + at, part + CM_QA_HDR_BYTES, h.PartBytes);
        at += h.PartBytes;
    }
    s->A.Source = TR_ACPI_SRC_CM;
    if (!tr_qa_body(body, first.BodyBytes, first.Count, &s->A)) {
        goto done;
    }
    s->Buf[s->Bufs++] = body;
    body = NULL;
    ok = 1;
done:
    if (dev != INVALID_HANDLE_VALUE) {
        CloseHandle(dev);
    }
    free(part);
    free(body);
    return ok;
}

/* 98 SE and ME: xhci98.sys's full tables (record 13 section 8.13), from
 * controller c, part by part, released on every way out. Returns 1 with
 * the set in s, else 0 with *state the reason (XHA_S_*, 0 not served, -1
 * an answer not read). */
static int acpi_xha(int c, ACPI_SET *s, long *state)
{
    unsigned char *part;
    unsigned char *body = NULL;
    TR_QAHDR first;
    TR_QAHDR h;
    DWORD in[2];
    DWORD got;
    DWORD at;
    HANDLE dev;
    int asked = 0;
    int ok = 0;

    *state = -1;
    part = (unsigned char *)malloc(XHA_ASK_BYTES);
    dev = open_device(uc[c].Path);
    if (part == NULL || dev == INVALID_HANDLE_VALUE) {
        goto done;
    }
    in[0] = 0;
    in[1] = XHA_IN_READ;
    got = 0;
    asked = 1;
    if (!DeviceIoControl(dev, XHA_IOCTL, in, sizeof(in), part, XHA_ASK_BYTES,
                         &got, NULL)) {
        if (GetLastError() == ERROR_INVALID_FUNCTION ||
            GetLastError() == ERROR_NOT_SUPPORTED) {
            *state = 0;
            asked = 0;
        }
        goto done;
    }
    if (got > XHA_ASK_BYTES || !tr_xha_header(part, got, &first) ||
        first.PartAt != 0) {
        goto done;
    }
    if (first.State != XHA_S_READ) {
        *state = (long)first.State;
        goto done;
    }
    if ((first.Flags & XHA_F_PAST) != 0 || first.BodyBytes == 0) {
        goto done;          /* read, and nothing: not an answer to use */
    }
    body = (unsigned char *)malloc(first.BodyBytes);
    if (body == NULL) {
        goto done;
    }
    memcpy(body, part + XHA_HDR_BYTES, first.PartBytes);
    at = first.PartBytes;
    while (at < first.BodyBytes) {
        in[0] = at;
        in[1] = XHA_IN_READ;
        got = 0;
        if (!DeviceIoControl(dev, XHA_IOCTL, in, sizeof(in), part,
                             XHA_ASK_BYTES, &got, NULL) ||
            got > XHA_ASK_BYTES || !tr_xha_header(part, got, &h) ||
            !tr_qa_same(&first, &h, at) || h.PartBytes == 0) {
            goto done;
        }
        memcpy(body + at, part + XHA_HDR_BYTES, h.PartBytes);
        at += h.PartBytes;
    }
    if (!tr_xha_body(body, first.BodyBytes, first.Count, &s->A)) {
        goto done;
    }
    s->A.Source = TR_ACPI_SRC_XHA;
    s->A.Flags = first.Flags;
    s->A.State = first.State;
    s->Buf[s->Bufs++] = body;
    body = NULL;
    ok = 1;
done:
    if (dev != INVALID_HANDLE_VALUE) {
        if (asked) {
            /* The set let go; harmless when it already went with its last
             * part. */
            in[0] = 0;
            in[1] = XHA_IN_RELEASE;
            got = 0;
            (void)DeviceIoControl(dev, XHA_IOCTL, in, sizeof(in), part,
                                  XHA_ASK_BYTES, &got, NULL);
        }
        CloseHandle(dev);
    }
    free(part);
    free(body);
    return ok;
}

/* ---- 2000 and 32-bit XP: the registry's copies (record 25 item 9) ------ */

static int acpi_reg_subkey(void *ctx, const char *path, int index, char *name,
                           size_t cap)
{
    HKEY k;
    DWORD n = (DWORD)cap;
    FILETIME ft;
    LONG r;

    (void)ctx;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &k) !=
        ERROR_SUCCESS) {
        return 0;
    }
    r = RegEnumKeyExA(k, (DWORD)index, name, &n, NULL, NULL, NULL, &ft);
    RegCloseKey(k);
    return r == ERROR_SUCCESS;
}

static int acpi_reg_value(void *ctx, const char *path, const char *name,
                          unsigned char *buf, TR_U32 cap, TR_U32 *bytes,
                          TR_U32 *type)
{
    HKEY k;
    DWORD n = (DWORD)cap;
    DWORD t = 0;
    LONG r;

    (void)ctx;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &k) !=
        ERROR_SUCCESS) {
        return 0;
    }
    r = RegQueryValueExA(k, name, NULL, &t, buf, &n);
    RegCloseKey(k);
    if (r != ERROR_SUCCESS) {
        return 0;
    }
    *bytes = (TR_U32)n;
    *type = (TR_U32)t;
    return 1;
}

static int acpi_reg(ACPI_SET *s)
{
    TR_REGOPS ops;
    unsigned char *store;

    store = (unsigned char *)malloc(ACPI_REG_STORE);
    if (store == NULL) {
        return TR_ACPI_M_NO_API;
    }
    ops.Subkey = acpi_reg_subkey;
    ops.Value = acpi_reg_value;
    ops.Ctx = NULL;
    if (tr_acpi_reg_walk(&ops, &s->A, store, ACPI_REG_STORE) == 0) {
        free(store);
        memset(&s->A, 0, sizeof(s->A));
        return TR_ACPI_M_NO_API;
    }
    s->Buf[s->Bufs++] = store;
    return TR_ACPI_M_SAVED;
}

/* NT with the interface and no DSDT from it (record 25 section 21 item
 * 10): the registry's copies of what the interface did not give, added
 * to s. Returns the tables added whole. */
static int acpi_reg_fill(ACPI_SET *s)
{
    static TR_ACPI reg;
    TR_REGOPS ops;
    unsigned char *store;
    int n0 = s->A.Count;
    int whole;

    if (s->Bufs >= TR_ACPI_MAX + 1) {
        return 0;
    }
    store = (unsigned char *)malloc(ACPI_REG_STORE);
    if (store == NULL) {
        return 0;
    }
    ops.Subkey = acpi_reg_subkey;
    ops.Value = acpi_reg_value;
    ops.Ctx = NULL;
    memset(&reg, 0, sizeof(reg));
    (void)tr_acpi_reg_walk(&ops, &reg, store, ACPI_REG_STORE);
    whole = tr_acpi_reg_fill(&s->A, &reg);
    if (s->A.Count == n0) {
        free(store);
        return 0;
    }
    s->Buf[s->Bufs++] = store;
    return whole;
}

/* The tables of this computer into s: the message kind (TR_ACPI_M_SAVED
 * with tables), *why the driver's reason for TR_ACPI_M_CM_NONE. */
static int acpi_gather(ACPI_SET *s, const char **why)
{
    static ACPI_SET cm;
    long state;
    long first = -1;
    long xs = -2;
    int xok = 0;
    int asked = 0;
    int haveCm = 0;
    int c;
    int k;
    int i;

    memset(&s->A, 0, sizeof(s->A));
    s->Bufs = 0;
    *why = NULL;
    if (envNt) {
        k = acpi_nt(s);
        if (k == TR_ACPI_M_NO_API) {
            return acpi_reg(s);
        }
        if (tr_acpi_reg_needed(&s->A) && acpi_reg_fill(s) != 0) {
            k = TR_ACPI_M_SAVED;
        }
        return k;
    }
    /* xhci98.sys's full set, from the first controller it drives. */
    for (c = 0; c < ucCount; c++) {
        if (!uc[c].Ours) {
            continue;
        }
        xok = acpi_xha(c, s, &xs);
        break;
    }
    /* xhcicm.sys's copies. */
    memset(&cm.A, 0, sizeof(cm.A));
    cm.Bufs = 0;
    for (k = 0; k < nhiCount; k++) {
        if (!nhi[k].HaveQ) {
            continue;
        }
        if (acpi_door(k, &cm, &state)) {
            haveCm = 1;
            break;
        }
        if (!asked) {
            first = state;
        }
        asked = 1;
        acpi_free(&cm);
        memset(&cm.A, 0, sizeof(cm.A));
    }
    if (xok) {
        if (haveCm) {
            tr_acpi_merge(&s->A, &cm.A);
            for (i = 0; i < cm.Bufs && s->Bufs < TR_ACPI_MAX; i++) {
                s->Buf[s->Bufs++] = cm.Buf[i];
            }
            cm.Bufs = 0;
        }
        return TR_ACPI_M_SAVED;
    }
    if (haveCm) {
        s->A = cm.A;
        s->A.XhaState = xs;
        for (i = 0; i < cm.Bufs && s->Bufs < TR_ACPI_MAX; i++) {
            s->Buf[s->Bufs++] = cm.Buf[i];
        }
        cm.Bufs = 0;
        return TR_ACPI_M_SAVED;
    }
    s->A.XhaState = xs;
    if (xs != -2) {
        return TR_ACPI_M_XHA_NONE;
    }
    if (!asked) {
        return TR_ACPI_M_NO_98;
    }
    *why = tr_qa_why(first);
    return TR_ACPI_M_CM_NONE;
}

static int acpi_write_file(const char *path, const unsigned char *b,
                           TR_U32 n)
{
    HANDLE f;
    DWORD w = 0;
    int ok;

    f = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) {
        return 0;
    }
    ok = WriteFile(f, b, (DWORD)n, &w, NULL) && w == (DWORD)n;
    if (!CloseHandle(f)) {
        ok = 0;
    }
    return ok;
}

static void acpi_path(char *out, size_t cap, const char *dir,
                      const char *name)
{
    size_t n = strlen(dir);

    if (n > 0 && (dir[n - 1] == '\\' || dir[n - 1] == '/')) {
        tr_sprintf(out, cap, "%s%s", dir, name);
    } else {
        tr_sprintf(out, cap, "%s\\%s", dir, name);
    }
}

/* The tables gathered and saved in dir, the message in msg: INST_EXIT_DONE
 * when written, _REFUSED when there was nothing to save or a name
 * existed, _FAILED when a write failed. */
static int acpi_save(const char *dir, char *msg, size_t cap)
{
    static ACPI_SET s;
    static char index[48 * 1024];
    char path[MAX_PATH + 32];
    const char *why;
    TR_TEXT t;
    int kind;
    int files;
    int done = 0;
    int i;

    kind = acpi_gather(&s, &why);
    if (kind != TR_ACPI_M_SAVED) {
        tr_acpi_message(kind, &s.A, dir, NULL, why, 0, 0, msg, cap);
        acpi_free(&s);
        return INST_EXIT_REFUSED;
    }
    files = tr_acpi_names(&s.A);
    tr_text_init(&t, index, sizeof(index));
    tr_acpi_index(&s.A, &t);
    /* Every name first: a set is never mixed with another. */
    acpi_path(path, sizeof(path), dir, "TABLES.TXT");
    if (GetFileAttributesA(path) != (DWORD)0xFFFFFFFFUL) {
        tr_acpi_message(TR_ACPI_M_EXISTS, &s.A, dir, "TABLES.TXT", NULL, 0,
                        0, msg, cap);
        acpi_free(&s);
        return INST_EXIT_REFUSED;
    }
    for (i = 0; i < s.A.Count; i++) {
        if (s.A.T[i].File[0] == '\0') {
            continue;
        }
        acpi_path(path, sizeof(path), dir, s.A.T[i].File);
        if (GetFileAttributesA(path) != (DWORD)0xFFFFFFFFUL) {
            tr_acpi_message(TR_ACPI_M_EXISTS, &s.A, dir, s.A.T[i].File,
                            NULL, 0, 0, msg, cap);
            acpi_free(&s);
            return INST_EXIT_REFUSED;
        }
    }
    for (i = 0; i < s.A.Count; i++) {
        if (s.A.T[i].File[0] == '\0') {
            continue;
        }
        acpi_path(path, sizeof(path), dir, s.A.T[i].File);
        if (!acpi_write_file(path, s.A.T[i].Data, s.A.T[i].Bytes)) {
            tr_acpi_message(TR_ACPI_M_WRITE, &s.A, dir, s.A.T[i].File, NULL,
                            done, files + 1, msg, cap);
            acpi_free(&s);
            return INST_EXIT_FAILED;
        }
        done++;
    }
    acpi_path(path, sizeof(path), dir, "TABLES.TXT");
    if (!acpi_write_file(path, (const unsigned char *)index,
                         (TR_U32)strlen(index))) {
        tr_acpi_message(TR_ACPI_M_WRITE, &s.A, dir, "TABLES.TXT", NULL, done,
                        files + 1, msg, cap);
        acpi_free(&s);
        return INST_EXIT_FAILED;
    }
    tr_acpi_message(TR_ACPI_M_SAVED, &s.A, dir, NULL, NULL, 0, 0, msg, cap);
    acpi_free(&s);
    return INST_EXIT_DONE;
}

/* File > Save Firmware Tables...: the folder, then one short message. */
static void save_acpi_dialog(void)
{
    static char msg[MAX_PATH + 8192];
    char dir[MAX_PATH];
    HCURSOR old;
    int rc;

    if (!pick_save_folder("Save the firmware tables in:", dir)) {
        return;
    }
    old = SetCursor(LoadCursor(NULL, IDC_WAIT));
    rc = acpi_save(dir, msg, sizeof(msg));
    SetCursor(old);
    MessageBoxA(hMain, msg, "RDC USB Tree - firmware tables",
                MB_OK | (rc != INST_EXIT_DONE ? MB_ICONWARNING
                                              : MB_ICONINFORMATION));
}

/* XHCITR /acpi <folder>. */
static int run_acpi(void)
{
    static char msg[TR_PATH_CHARS + 8192];
    int rc;

    /* NT reads nothing but the interface and, where it gives no DSDT or
     * on 2000 and 32-bit XP, the registry; 98 SE and ME need the drivers'
     * devices alone: the device
     * walk, the NHIs and the controllers, no USB scan. */
    if (!envNt) {
        if (!walk(&gw)) {
            gw.Count = 0;
        }
        nhi_find(&gw);
        usb_controllers();
    }
    rc = acpi_save(opts.AcpiDir, msg, sizeof(msg));
    say(msg, rc != INST_EXIT_DONE);
    return rc;
}

/* /devices (design record 0036, section 2): what the tray menu's Safely
 * Remove lists, in its order and with its reasons, each with the id
 * /eject takes; read as /eject reads the devices. Changes nothing and
 * asks nothing, so it needs no rights and takes no lock, as the tray's
 * own reading takes none. Redirected, each entry is written as it is made
 * (no buffer of the whole list to outgrow), its id line whole; else the
 * list in a box, as say shows one, its end marked where it does not fit. */
static int dev_piece(HANDLE out, TR_TEXT *box, const char *piece)
{
    static char fitted[8192];
    DWORD w;
    size_t n;

    if (out == NULL) {
        tr_put(box, piece);
        return 1;
    }
    if (!tr_devices_fit(piece, fitted, sizeof(fitted), 79, label_lead)) {
        return 0;
    }
    n = strlen(fitted);
    return n == 0 ||
           (WriteFile(out, fitted, (DWORD)n, &w, NULL) && w == (DWORD)n);
}

static int run_devices(void)
{
    static char boxText[16384];
    static char piece[4096];
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    TR_TEXT box;
    TR_TEXT t;
    unsigned int headed = 0;
    int count = 0;
    int g;
    int i;

    if (out == INVALID_HANDLE_VALUE || GetFileType(out) == FILE_TYPE_UNKNOWN) {
        out = NULL;
    }
    refresh_model(0);
    if (gw.Count == 0) {
        /* No device node at all, the root's included: the walk failed. */
        say("The device list could not be read.", 1);
        return INST_EXIT_FAILED;
    }
    tr_text_init(&box, boxText, sizeof(boxText));
    for (g = 0; g < 2; g++) {
        for (i = 0; i < gw.Count; i++) {
            const char *why;
            char name[160];
            if (g == 0) {
                if (!usb_listed(i)) {
                    continue;
                }
                why = usb_why(i);
                usb_label(i, name, sizeof(name));
            } else {
                if (gw.N[i].UnitOf != i || gw.N[i].Parent < 0 ||
                    gw.N[gw.N[i].Parent].PortNhi < 0) {
                    continue;
                }
                why = ej_offered(i) ? NULL : ej_why_not(i);
                unit_label(i, name, sizeof(name));
            }
            tr_text_init(&t, piece, sizeof(piece));
            tr_devices_entry(&t, g == 0 ? TR_DEV_USB : TR_DEV_TB, &headed,
                             name, gw.N[i].Id, why);
            if (!dev_piece(out, &box, piece)) {
                return INST_EXIT_FAILED;
            }
            count++;
        }
    }
    tr_text_init(&t, piece, sizeof(piece));
    tr_devices_end(&t, count, gw.Bad != 0);
    if (!dev_piece(out, &box, piece)) {
        return INST_EXIT_FAILED;
    }
    if (out == NULL) {
        tr_text_mark_cut(&box);
        say(boxText, 0);
    }
    return INST_EXIT_DONE;
}

/* /eject id=<instance id>: the whole transaction once, then exit (record
 * 25 section 6.4). The user confirmed in the run that started this one. */
static int run_eject(void)
{
    EJREQ *q = (EJREQ *)calloc(1, sizeof(EJREQ));
    char msg[2048];
    const char *why;
    int u;
    int rights;
    int code;

    char digest[TR_DIGEST_CHARS];

    if (q == NULL) {
        return INST_EXIT_FAILED;
    }
    refresh_model(0);
    u = walk_find_id(&gw, opts.EjectId);
    if (u >= 0) {
        int d = u;

        /* A member with no listed USB target stops with its unit. */
        u = tr_eject_target(d, usb_port_device(d), usb_listed(d),
                            gw.N[d].UsbOf, gw.N[d].UnitOf);
        if (usb_port_device(u)) {
            free(q);
            return usb_run_eject(u);
        }
    }
    if (u < 0 || gw.N[u].UnitOf != u) {
        tr_sprintf(msg, sizeof(msg), "No USB device, and no device behind a "
                   "Thunderbolt port, has the instance ID %s.", opts.EjectId);
        code = INST_EXIT_REFUSED;
        goto answer;
    }
    (void)ej_first(u, &why);
    if (why != NULL || !ej_prepare(u, q)) {
        tr_sprintf(msg, sizeof(msg), "%s cannot be stopped here: %s.",
                   dn_name(&gw.N[u]), why != NULL ? why : "it is not a unit");
        code = INST_EXIT_REFUSED;
        goto answer;
    }
    /* This run's request is confirmed as it stands now: a device that
     * appeared under the unit while the elevation was asked is listed, and
     * the transaction holds to exactly this list. With /confirmed, the
     * window's confirmation stands for it when this list has that
     * digest. */
    tr_res_digest((const char (*)[TR_ID_CHARS])q->Devs, q->DevCount, digest);
    if (!(opts.Confirmed && strcmp(digest, opts.ConfirmedDigest) == 0) &&
        !ej_confirm(NULL, q)) {
        code = INST_EXIT_REFUSED;
        tr_copy(msg, "Cancelled; nothing was stopped.", sizeof(msg));
        goto answer;
    }
    /* Not the elevated run itself: a unit not marked removable is offered
     * with administrator rights here too (section 6.6). */
    if (!opts.Result &&
        tr_elev_needed(envNt, inst_unit_not_marked(gw.N[u].HasCaps,
                                                   gw.N[u].Caps),
                       ej_is_admin())) {
        if (!ej_elev_ask(NULL, q)) {
            code = INST_EXIT_REFUSED;
            tr_copy(msg, "Cancelled; nothing was stopped.", sizeof(msg));
            goto answer;
        }
        code = ej_elev_run(NULL, q, msg, sizeof(msg));
        tr_join_lines(msg);
        goto answer;
    }
    code = ej_run(q, msg, sizeof(msg), &rights);
    tr_join_lines(msg);
answer:
    if (opts.Result) {
        if (elev_child_answer(code, msg)) {
            free(q);
            return code;
        }
    }
    if (!quit_asked()) {
        say(msg, code != INST_EXIT_DONE);
    }
    free(q);
    return code;
}

static HANDLE col_guard_probe(HANDLE parent, HANDLE stop)
{
    char exe[MAX_PATH];
    char cmd[MAX_PATH + 80];
    HANDLE self = GetCurrentProcess();
    HANDLE inheritedStop;
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    DWORD n = GetModuleFileNameA(NULL, exe, sizeof(exe));
    BOOL started;

    if (n == 0 || n >= sizeof(exe) ||
        !DuplicateHandle(self, stop, self, &inheritedStop, SYNCHRONIZE, TRUE, 0)) {
        return NULL;
    }
    snap_guard_command(cmd, sizeof(cmd), exe, parent, inheritedStop, "");
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    started = CreateProcessA(exe, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi);
    CloseHandle(inheritedStop);
    if (!started) {
        return NULL;
    }
    CloseHandle(pi.hThread);
    return pi.hProcess;
}

static int col_guard_exited(HANDLE child)
{
    DWORD code;

    return WaitForSingleObject(child, 5000) == WAIT_OBJECT_0 &&
           GetExitCodeProcess(child, &code) && code == INST_EXIT_FAILED;
}

static int col_guard_selftest(void)
{
    HANDLE self = GetCurrentProcess();
    HANDLE parent = OpenProcess(SYNCHRONIZE, TRUE, GetCurrentProcessId());
    HANDLE setStop = CreateEventA(NULL, TRUE, TRUE, NULL);
    HANDLE clearStop = CreateEventA(NULL, TRUE, FALSE, NULL);
    HANDLE first = NULL;
    HANDLE exitedParent = NULL;
    HANDLE second = NULL;
    int ok = 0;

    /* Neither child is published. The first sees stop set at entry;
     * the second sees an exited parent with a clear stop event. */
    if (parent != NULL && setStop != NULL && clearStop != NULL) {
        first = col_guard_probe(parent, setStop);
        if (first != NULL && col_guard_exited(first) &&
            DuplicateHandle(self, first, self, &exitedParent, SYNCHRONIZE, TRUE, 0)) {
            second = col_guard_probe(exitedParent, clearStop);
            ok = second != NULL && col_guard_exited(second);
        }
    }
    if (second != NULL) {
        if (!ok) {
            TerminateProcess(second, INST_EXIT_FAILED);
            WaitForSingleObject(second, 5000);
        }
        CloseHandle(second);
    }
    if (exitedParent != NULL) {
        CloseHandle(exitedParent);
    }
    if (first != NULL) {
        if (!ok) {
            TerminateProcess(first, INST_EXIT_FAILED);
            WaitForSingleObject(first, 5000);
        }
        CloseHandle(first);
    }
    if (clearStop != NULL) {
        CloseHandle(clearStop);
    }
    if (setStop != NULL) {
        CloseHandle(setStop);
    }
    if (parent != NULL) {
        CloseHandle(parent);
    }
    return ok;
}

static DWORD WINAPI col_cancel_selftest(LPVOID result)
{
    *(int *)result = col_snap_cancel(5000);
    return 0;
}

/* Holding the gate from this thread exercises the supervisor's timeout path. */
static int col_stop_selftest(int holdGate)
{
    char temp[MAX_PATH];
    HANDLE parent = OpenProcess(SYNCHRONIZE, TRUE, GetCurrentProcessId());
    HANDLE probe = NULL;
    int cancelled = 0;
    int ok = 0;

    colSnapGate = CreateMutexA(NULL, FALSE, NULL);
    colSnapStop = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (colSnapGate != NULL && colSnapStop != NULL && snap_temp(temp)) {
        tr_copy(colSnapOut, temp, sizeof(colSnapOut));
        if (snap_temp_dir(temp, sizeof(temp))) {
            tr_copy(colSnapDir, temp, sizeof(colSnapDir));
        }
    }
    if (colSnapDir[0] != '\0' && parent != NULL) {
        probe = col_guard_probe(parent, colSnapStop);
    }
    if (probe != NULL) {
        HANDLE child;

        if (col_snap_duplicate(probe, &child)) {
            col_snap_exchange(child);
            if (!holdGate) {
                cancelled = col_snap_cancel(5000);
            } else if (col_snap_lock(0)) {
                DWORD id;
                HANDLE th = CreateThread(NULL, 0, col_cancel_selftest,
                                         &cancelled, 0, &id);

                if (th != NULL) {
                    WaitForSingleObject(th, INFINITE);
                    CloseHandle(th);
                }
                ReleaseMutex(colSnapGate);
            }
            child = col_snap_exchange(NULL);
            if (child != NULL) {
                CloseHandle(child);
            }
        }
        ok = cancelled &&
             WaitForSingleObject(colSnapStop, 0) == WAIT_OBJECT_0 &&
             col_guard_exited(probe);
        if (!ok) {
            SetEvent(colSnapStop);
            TerminateProcess(probe, INST_EXIT_FAILED);
            WaitForSingleObject(probe, 5000);
        }
        CloseHandle(probe);
    }
    if (parent != NULL) {
        CloseHandle(parent);
    }
    col_snap_cleanup(NULL);
    ok = ok && GetFileAttributesA(colSnapOut) == 0xFFFFFFFFUL &&
               GetFileAttributesA(colSnapDir) == 0xFFFFFFFFUL;
    colSnapOut[0] = '\0';
    colSnapDir[0] = '\0';
    if (colSnapStop != NULL) {
        CloseHandle(colSnapStop);
        colSnapStop = NULL;
    }
    if (colSnapGate != NULL) {
        CloseHandle(colSnapGate);
        colSnapGate = NULL;
    }
    return ok;
}

static HANDLE colTestSnapshot;
static int colTestUnpublished;

static void col_stop_before_publish(HANDLE child)
{
    col_snap_duplicate(child, &colTestSnapshot);
    colTestUnpublished = colSnapChild == NULL;
    /* The child must notice stop before the worker can publish its handle. */
    colTestUnpublished = col_snap_cancel(0) && colTestUnpublished &&
                         col_guard_exited(child);
}

static int col_stop_report_selftest(void)
{
    char path[MAX_PATH];
    char tail[256];
    HANDLE f = INVALID_HANDLE_VALUE;
    DWORD code;
    int parts[TR_COL_PART_COUNT] = { 1, 1, 1, 1, 1 };
    int ok = 0;

    if (!snap_temp(path)) {
        return 0;
    }
    colSnapGate = CreateMutexA(NULL, FALSE, NULL);
    colSnapStop = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (colSnapGate != NULL && colSnapStop != NULL) {
        f = CreateFileA(path, GENERIC_WRITE, 0, NULL, OPEN_EXISTING,
                        FILE_ATTRIBUTE_NORMAL, NULL);
    }
    if (f != INVALID_HANDLE_VALUE) {
        int reportOk;
        int whole;

        colSnapBeforePublish = col_stop_before_publish;
        reportOk = report_snapshots(f);
        colSnapBeforePublish = NULL;
        /* Finish with otherwise successful parts to check the stop event
         * as well as report_snapshots' own return value. */
        whole = col_finish(f, parts);
        CloseHandle(f);
        snap_read_tail(path, tail, sizeof(tail));
        ok = !reportOk && !whole && colTestUnpublished && colSnapChild == NULL &&
             colTestSnapshot != NULL &&
             GetExitCodeProcess(colTestSnapshot, &code) && code == INST_EXIT_FAILED &&
             strstr(tail, "End of the report. Incomplete: device tree.\r\n") != NULL;
    }
    if (colTestSnapshot != NULL) {
        CloseHandle(colTestSnapshot);
        colTestSnapshot = NULL;
    }
    col_snap_cleanup(NULL);
    colSnapOut[0] = '\0';
    colSnapDir[0] = '\0';
    if (colSnapStop != NULL) {
        CloseHandle(colSnapStop);
        colSnapStop = NULL;
    }
    if (colSnapGate != NULL) {
        CloseHandle(colSnapGate);
        colSnapGate = NULL;
    }
    DeleteFileA(path);
    return ok;
}

static int col_output_selftest(void)
{
    static char line[65536];
    static COLOUTPUT output;
    char buf[1024];
    HANDLE readEnd;
    HANDLE writeEnd;
    HANDLE writer;
    DWORD got;
    DWORD start;
    DWORD available;
    DWORD read;
    DWORD total = 0;
    int ok = 0;
    int done;

    if (!CreatePipe(&readEnd, &writeEnd, NULL, 1024)) {
        return 0;
    }
    /* The unread pipe cannot hold this write. After the bounded wait,
     * drain it before joining the writer and closing either pipe end. */
    memset(line, 'a', sizeof(line));
    output.Out = writeEnd;
    output.Line = line;
    output.Bytes = sizeof(line);
    got = col_output_wait(&output, &writer);
    if (writer != NULL) {
        start = GetTickCount();
        while (total < sizeof(line) && GetTickCount() - start < 5000) {
            done = WaitForSingleObject(writer, 0) == WAIT_OBJECT_0;
            if (!PeekNamedPipe(readEnd, NULL, 0, NULL, &available, NULL)) {
                break;
            }
            if (available == 0) {
                if (done) {
                    break;
                }
                Sleep(1);
                continue;
            }
            if (!ReadFile(readEnd, buf, available < sizeof(buf) ? available
                                                               : sizeof(buf),
                          &read, NULL) || read == 0) {
                break;
            }
            total += read;
        }
        if (WaitForSingleObject(writer, 1000) != WAIT_OBJECT_0) {
            /* Leave the pipe and the writer's storage live until exit. */
            CloseHandle(writer);
            return 0;
        }
        CloseHandle(writer);
        ok = got == WAIT_TIMEOUT && total == sizeof(line);
    }
    CloseHandle(readEnd);
    CloseHandle(writeEnd);
    return ok;
}

static int col_snap_delete_selftest(void)
{
    char out[MAX_PATH];
    HANDLE writer;
    int ok;

    if (!snap_temp(out)) {
        return 0;
    }
    writer = snap_output_open(out, NULL);
    if (writer == INVALID_HANDLE_VALUE) {
        DeleteFileA(out);
        return 0;
    }
    ok = !envNt || envMajor < 4 || DeleteFileA(out);
    CloseHandle(writer);
    if (envNt && envMajor >= 4 && ok) {
        return GetFileAttributesA(out) == 0xFFFFFFFFUL;
    }
    return DeleteFileA(out) && ok;
}

static int col_box_selftest(void)
{
    COLBOX box;
    char message[] = "collection result";

    memset(&box, 0, sizeof(box));
    if (!col_box_claim(&box, message, 1)) {
        return 0;
    }
    message[0] = '\0';
    return !col_box_claim(&box, "later result", 0) &&
           strcmp(box.Text, "collection result") == 0 && box.Warn == 1;
}

static int col_replace_selftest(void)
{
    char path[MAX_PATH];
    char text[128];
    TR_COL_IDENTITY identity;
    HANDLE f;
    int parts[TR_COL_PART_COUNT] = { 1, 1, 1, 1, 1 };
    int ok = 0;

    if (!snap_temp(path)) {
        return 0;
    }
    f = CreateFileA(path, GENERIC_WRITE, 0, NULL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (f != INVALID_HANDLE_VALUE) {
        /* Make the seed longer than the new output to catch a stale tail. */
        ok = col_text(f, "Old report with a tail that must be removed.\r\n");
        CloseHandle(f);
    }
    if (ok) {
        colSnapStop = CreateEventA(NULL, TRUE, TRUE, NULL);
        ok = colSnapStop != NULL;
        if (ok) {
            COLJOB job;

            memset(&job, 0, sizeof(job));
            job.Path = path;
            job.Source = COL_NAMED;
            col_run(&job);
            ok = job.Code == COL_INCOMPLETE;
            job.Source = COL_WINDOW;
            job.Code = INST_EXIT_DONE;
            col_run(&job);
            ok = job.Code == COL_INCOMPLETE && ok;
            f = col_open(path, &identity);
            if (f != INVALID_HANDLE_VALUE) {
                CloseHandle(f);
                ok = 0;
            }
            f = CreateFileA(path, GENERIC_WRITE, 0, NULL, OPEN_EXISTING,
                            FILE_ATTRIBUTE_NORMAL, NULL);
            if (f != INVALID_HANDLE_VALUE) {
                ok = !col_collect(f, COL_NAMED) && ok;
                CloseHandle(f);
            } else {
                ok = 0;
            }
            CloseHandle(colSnapStop);
            colSnapStop = NULL;
            snap_read_tail(path, text, sizeof(text));
            ok = ok && strcmp(text, "Old report with a tail that must "
                                    "be removed.\r\n") == 0;
        }
    }
    if (ok) {
        f = col_open(path, &identity);
        ok = 0;
        if (f != INVALID_HANDLE_VALUE) {
            ok = col_finish(f, parts);
            CloseHandle(f);
            snap_read_tail(path, text, sizeof(text));
            ok = ok && strcmp(text, "\r\nEnd of the report.\r\n") == 0;
        } else if (!envNt && identity == TR_COL_UNVERIFIED) {
            /* FAT can omit file indices, so a named overwrite is refused. */
            snap_read_tail(path, text, sizeof(text));
            ok = strcmp(text, "Old report with a tail that must "
                              "be removed.\r\n") == 0;
        }
    }
    DeleteFileA(path);
    return ok;
}

static int col_shape_selftest(void)
{
    char path[MAX_PATH];
    char *text;
    HANDLE f;
    DWORD size;
    DWORD read;
    int ok = 0;

    if (!snap_temp(path)) {
        return 0;
    }
    f = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (f != INVALID_HANDLE_VALUE) {
        if (tree_model_alloc()) {
            int savedLimited = trWow64Limited;

            /* An empty walk is incomplete, but still has every part. */
            trWow64Limited = 1;
            col_collect(f, COL_NAMED);
            trWow64Limited = savedLimited;
            size = GetFileSize(f, NULL);
            if (size != 0xFFFFFFFFUL && SetFilePointer(f, 0, NULL, FILE_BEGIN) == 0) {
                text = (char *)malloc((size_t)size + 1);
                if (text != NULL) {
                    if (ReadFile(f, text, size, &read, NULL) && read == size) {
                        text[size] = '\0';
                        ok = tr_col_shape(text, NULL, NULL) == TR_COL_SHAPE_OK &&
                             tr_col_log_bodies(text) <= 1 &&
                             strstr(text, "Made by: /report\r\n"
                                          "Limits: this is the 32-bit RDC USB Tree "
                                          "on 64-bit Windows without RDCUTR64.EXE "
                                          "beside it; it reads the 32-bit view of "
                                          "HKLM\\Software, does not show the devices' "
                                          "resources, and Eject may fail.\r\n") != NULL;
                    }
                    free(text);
                }
            }
            model_free_usb();
            free(uc);
            free(up);
            free(tn);
            uc = NULL;
            up = NULL;
            tn = NULL;
            tnCount = 0;
        }
        CloseHandle(f);
    }
    return DeleteFileA(path) && ok;
}

/* Checks on the built image (selftest.cmd). */
static int run_selftest(void)
{
    static const unsigned char dev[18] = {
        18, 1, 0x00, 0x03, 0, 0, 0, 9, 0x81, 0x07, 0x81, 0x55, 0x00, 0x01, 1, 2, 3, 1
    };
    char text[4096];
    char err[256];
    TR_TEXT t;
    TR_OPTS o;
    TR_CONN c;
    unsigned char ci[TR_CI_BYTES];
    char *argv1[3];
    int checks = 0;
    int fails = 0;
    char line[96];

#define ST(cond) do { checks++; if (!(cond)) { fails++; } } while (0)
    ST(col_guard_selftest());
    ST(col_stop_selftest(0));
    ST(col_stop_selftest(1));
    ST(col_stop_report_selftest());
    ST(col_snap_delete_selftest());
    ST(col_output_selftest());
    ST(col_box_selftest());
    ST(col_snap_cancel(0));
    ST(col_replace_selftest());
    {
        unsigned char record[RDCU_SFR_BYTES] = { 0 };
        TR_SFR sfr = { 0 };

        RDCU_SFR_PUT32(record, RDCU_SFR_O_MAGIC, RDCU_SFR_MAGIC);
        RDCU_SFR_PUT32(record, RDCU_SFR_O_VERSION, RDCU_SFR_VERSION);
        RDCU_SFR_PUT32(record, RDCU_SFR_O_BYTES, RDCU_SFR_BYTES);
        RDCU_SFR_PUT32(record, RDCU_SFR_O_DRIVER, RDCU_SFR_DRV_EHCI);
        RDCU_SFR_PUT32(record, RDCU_SFR_O_STEP, RDCU_SFR_STEP_MAP);
        RDCU_SFR_PUT32(record, RDCU_SFR_O_INT_LEVEL, 11);
        RDCU_SFR_PUT32(record, RDCU_SFR_O_INT_VECTOR, 43);
        RDCU_SFR_PUT32(record, RDCU_SFR_O_FLAGS, RDCU_SFR_F_INTERRUPT);
        ST(tr_sfr_parse(record, sizeof(record), &sfr) && tr_sfr_failed(&sfr));
        tr_text_init(&t, text, sizeof(text));
        tr_sfr_text(&t, &sfr);
        ST(strstr(text, "line, level 11, vector 43") != NULL);
        RDCU_SFR_PUT32(record, RDCU_SFR_O_STEP, RDCU_SFR_STEP_NONE);
        ST(tr_sfr_parse(record, sizeof(record), &sfr) && !tr_sfr_failed(&sfr));

        RDCU_SFR_PUT32(record, RDCU_SFR_O_DRIVER, RDCU_SFR_DRV_XHCI);
        RDCU_SFR_PUT32(record, RDCU_SFR_O_STEP, RDCU_SFR_STEP_CONTROLLER);
        RDCU_SFR_PUT32(record, RDCU_SFR_O_DETAIL, RDCU_SFR_INIT_PORT_MAP_RECHECK);
        RDCU_SFR_PUT32(record, RDCU_SFR_O_DETAIL2, RDCU_SFR_CAPS_TOPOLOGY_CHANGED);
        RDCU_SFR_PUT32(record, RDCU_SFR_O_FLAGS, RDCU_SFR_F_PORTMAP | RDCU_SFR_F_INIT);
        RDCU_SFR_PUT32(record, RDCU_SFR_O_INIT_STEP, RDCU_SFR_INIT_PORT_MAP_RECHECK);
        RDCU_SFR_PUT32(record, RDCU_SFR_O_INIT_VALID,
                       RDCU_SFR_VALID_CAP_DWORD0 | RDCU_SFR_VALID_STEP_WORD(RDCU_SFR_MAP_STATUS));
        RDCU_SFR_PUT32(record, RDCU_SFR_O_IDENTITY, 0x01100040UL);
        RDCU_SFR_PUT32(record, RDCU_SFR_O_STEP_WORD, RDCU_SFR_CAPS_TOPOLOGY_CHANGED);
        RDCU_SFR_PUT32(record, RDCU_SFR_O_USB_COUNT, 1);
        RDCU_SFR_PUT32(record, RDCU_SFR_O_MAP_STORED, 1);
        RDCU_SFR_PUT32(record, RDCU_SFR_O_MAP_ENTRIES, RDCU_SFR_MAP_PACK(3, 0x10, 5, 1));
        RDCU_SFR_PUT32(record, RDCU_SFR_O_MAP_ENTRIES + 4,
                       RDCU_SFR_MAP_DETAIL_PACK(0, 0, RDCU_SFR_MAP_DETAIL_KEPT));
        ST(tr_sfr_parse(record, sizeof(record), &sfr) && sfr.HavePortMap && sfr.HaveInit);
        tr_text_init(&t, text, sizeof(text));
        tr_sfr_text(&t, &sfr);
        ST(strstr(text, "the port map after the reset (initialisation step 11), "
                        "the port map changed after the reset (code 11)") != NULL);
        ST(strstr(text, "CAPLENGTH/HCIVERSION 0x01100040") != NULL);
        ST(strstr(text, "Parser status 0x0000000B") != NULL);
        ST(strstr(text, "Port map:      1 USB protocol capability: USB 3.1 port 5 (kept)") != NULL);
    }
    tr_text_init(&t, text, sizeof(text));
    tr_dec_device(&t, dev, sizeof(dev));
    ST(strstr(text, "0x0781") != NULL);
    ST(strstr(text, "0x5581") != NULL);
    memset(ci, 0, sizeof(ci));
    ci[0] = 3;
    memcpy(ci + 4, dev, 18);
    ci[23] = 3;
    ci[31] = 1;
    ST(tr_conn_parse(ci, sizeof(ci), 1, &c) && c.Speed == 3 && c.Port == 3);
    ST(tr_speed(2, 1, TR_V2_F_SS_NOW) == TR_SPEED_SUPER);
    /* record 24 section 7.6: the BIOS-held verdict before "not started" */
    ST(tr_eject_first(1, 1, 0) == TR_EF_BIOS &&
       tr_eject_first(1, 0, 0) == TR_EF_WHY);
    argv1[0] = "x";
    argv1[1] = "/frob";
    argv1[2] = NULL;
    ST(tr_parse_args(2, argv1, &o, err, sizeof(err)) == 1);
    /* The Settings rows (section 22): Setup's table reused whole. */
    ST(trs_row_find("RdcUsbIntelPortSwitch") != NULL &&
       trs_value(trs_row_find("RdcUsbIntelPortSwitch")) ==
           &instValues[inst_value_find("RdcUsbIntelPortSwitch")]);
    {
        /* Setup's rows each once. EHCI has eight settings rows, including
         * interrupt mode, and one row for the separate Logging dialog. */
        int q;
        int nu = 0;
        int ne = 0;
        for (q = 0; q < trs_row_count(); q++) {
            if (trs_row_at(q)->Tab == TRS_TAB_EHCI) {
                ne++;
            } else {
                nu++;
            }
        }
        ST(nu == instValueCount && ne == 9);
    }
    argv1[1] = "/tray";
    ST(tr_parse_args(2, argv1, &o, err, sizeof(err)) == 0 && o.Tray);
    {
        char *argv2[4];
        argv2[0] = "x";
        argv2[1] = "/setlevel";
        argv2[2] = "rdcucm=2";
        argv2[3] = NULL;
        ST(tr_parse_args(3, argv2, &o, err, sizeof(err)) == 0 && o.SetLevel &&
           o.Level[TR_LV_XHCICM] == 2 && o.Level[TR_LV_XHCI98] == -1 &&
           o.Level[TR_LV_EHCI] == -1);
        argv2[2] = "rdcucm=3";
        ST(tr_parse_args(3, argv2, &o, err, sizeof(err)) == 1);
        argv2[2] = "rdcuehci=1";
        ST(tr_parse_args(3, argv2, &o, err, sizeof(err)) == 0 &&
           o.Level[TR_LV_EHCI] == 1 && o.Level[TR_LV_XHCICM] == -1);
    }
    ST(strcmp(tr_level_text(2), "diagnostic") == 0);
    {
        /* Task 49.43: a controller's holds as the window reads them, on a
         * record of the test's own: /selftest runs before WinMain
         * allocates uc. */
        int saved = ucCount;
        UCTRL *savedUc = uc;
        static UCTRL testUc[1];
        TR_TEXT tt;
        static char tb[1024];
        uc = testUc;
        memset(&uc[0], 0, sizeof(uc[0]));
        ucCount = 1;
        uc[0].Ours = 1;
        uc[0].HoldState = 1;
        uc[0].HoldMap.RootLocs = 4;
        uc[0].HoldMap.HubLocs = 2;
        uc[0].Hold[1] = TR_HOLD_REENUMS;
        uc[0].Hold[2] = TR_HOLD_U2LOOP;
        uc[0].Hold[3] = TR_HOLD_OC_WAIT;
        uc[0].Hold[5] = TR_HOLD_REPOWERS;
        ST(hold_root(0, 1) == 0 && hold_root(0, 2) == TR_HOLD_REENUMS &&
           hold_root(0, 4) == TR_HOLD_OC_WAIT && hold_root(0, 5) == -1 &&
           hold_root(0, 0) == -1);
        ST(hold_hub_kinds(0) == 2);
        ST(hold_root(0, 3) == TR_HOLD_U2LOOP);
        uc[0].Hold[4] = TR_HOLD_U2LOOP;
        ST(hold_hub_kinds(0) == 2);
        uc[0].Hold[4] = TR_HOLD_REENUMS;
        ST(hold_hub_kinds(0) == 3);
        uc[0].HoldState = -1;
        ST(hold_root(0, 2) == -1 && hold_hub_kinds(0) == 0);
        tr_text_init(&tt, tb, sizeof(tb));
        details_note(&tt, tr_hold_note(TR_HOLD_REENUMS));
        ST(strncmp(tb, "  Note:          This port is on hold after repeated "
                       "failures.", 62) == 0 &&
           strstr(tb, "\n                 ") != NULL &&
           strstr(tb, "controller restarts.") != NULL);
        tr_text_init(&tt, tb, sizeof(tb));
        details_note(&tt, tr_hold_note(TR_HOLD_U2LOOP));
        ST(strstr(tb, "the port is tried again") != NULL &&
           strstr(tb, "restarts.") != NULL);
        /* Task 50.5: the note under a transport of "none", wrapped. */
        tr_text_init(&tt, tb, sizeof(tb));
        details_note(&tt, tr_xport_none_note);
        ST(strncmp(tb, "  Note:          This drive runs only as UAS, ", 46) ==
               0 &&
           strstr(tb, "\n                 ") != NULL &&
           strstr(tb, "it may work there.") != NULL);
        {
            const char *ln = tb;
            const char *nl;
            int wide = 0;
            while (*ln != '\0') {
                nl = strchr(ln, '\n');
                if ((nl != NULL ? (size_t)(nl - ln) : strlen(ln)) > 79) {
                    wide = 1;
                }
                ln = nl != NULL ? nl + 1 : ln + strlen(ln);
            }
            ST(!wide);
        }
        /* No buffer: nothing opened, nothing known. */
        {
            static HOLDRES hr;
            hold_read_path("RDCUSB-NONE", NULL, &hr);
            ST(hr.State == -1 && hr.Hold[0] == 0xFF &&
               hr.Hold[sizeof(hr.Hold) - 1] == 0xFF);
        }
        /* A job whose results could not be posted is freed by the next
         * watch, on this thread, and the watch goes on. */
        ucCount = 0;
        holdLost = (HOLDJOB *)calloc(1, sizeof(HOLDJOB));
        if (holdLost != NULL) {
            holdLost->Buf = (unsigned char *)malloc(16);
            holdBusy = 2;
            hold_poll();
            ST(holdBusy == 0 && holdLost == NULL);
        }
        uc = savedUc;
        ucCount = saved;
    }
    {
        static const char deviceClass[] = "PCI\\CC_0C03FE\0";
        static DNODE testNodes[4];
        static UCTRL testUc[4];
        WALK savedWalk = gw;
        UCTRL *savedUc = uc;
        int savedCount = ucCount;
        int i;
        int savedNt = envNt;
        char path[MAX_PATH];

        memset(testNodes, 0, sizeof(testNodes));
        memset(testUc, 0, sizeof(testUc));
        gw.N = testNodes;
        gw.Count = 4;
        uc = testUc;
        ucCount = 1;

        for (i = 0; i < gw.Count; i++) {
            tr_copy(testNodes[i].Id, "PCI\\VEN_1234", sizeof(testNodes[i].Id));
            tr_copy(testNodes[i].Service, "rdcuxhci", sizeof(testNodes[i].Service));
            testNodes[i].HasStatus = 1;
        }
        tr_copy(testNodes[0].Desc, "Matched xHCI", sizeof(testNodes[0].Desc));
        tr_copy(testNodes[0].Driver, "USB\\0000", sizeof(testNodes[0].Driver));
        testNodes[0].Problem = 10;
        uc[0].Dn = 0;
        uc[0].Drv = TR_DRV_XHCI;
        uc[0].Ours = 1;
        tr_copy(uc[0].Path, "RDCUXHC0", sizeof(uc[0].Path));

        tr_copy(testNodes[1].Desc, "Unmatched EHCI", sizeof(testNodes[1].Desc));
        tr_copy(testNodes[1].Service, "rdcuehci", sizeof(testNodes[1].Service));
        tr_copy(testNodes[1].Driver, "USB\\0001", sizeof(testNodes[1].Driver));
        testNodes[1].Problem = 10;
        testNodes[2].Problem = 22;

        usb_down_controllers();
        ST(ucCount == 2);
        ST(uc[0].Dn == 0 && uc[0].Down && uc[0].DownDrv == TR_DRV_XHCI &&
           uc[0].Drv == TR_DRV_OTHER && !uc[0].Ours &&
           strcmp(uc[0].Path, "RDCUXHC0") == 0);
        ST(uc[1].Dn == 1 && uc[1].Down && uc[1].DownDrv == TR_DRV_EHCI &&
           uc[1].Drv == TR_DRV_OTHER && uc[1].Path[0] == '\0' &&
           strcmp(uc[1].DrvKey, testNodes[1].Driver) == 0);

        ST(col_is_hc(&testNodes[0]) && col_is_hc(&testNodes[1]));
        testNodes[3].Service[0] = '\0';
        ST(rdc_hc_driver(&testNodes[3]) == TR_DRV_OTHER);
        ST(!col_is_hc(&testNodes[3]));
        testNodes[3].IsUsbHc = 1;
        ST(col_is_hc(&testNodes[3]));
        memcpy(testNodes[3].Hw, deviceClass, sizeof(deviceClass));
        testNodes[3].HwBytes = sizeof(deviceClass);
        ST(!col_is_hc(&testNodes[3]));
        testNodes[3].HwBytes = 0;
        memcpy(testNodes[3].Compat, deviceClass, sizeof(deviceClass));
        testNodes[3].CompatBytes = sizeof(deviceClass);
        ST(!col_is_hc(&testNodes[3]));

        /* The Win32 path adapter resolves dot segments before comparing. */
        ST(col_full_path("C:\\WINDOWS\\..\\rdcuinst.log", path) &&
           col_same_log(path, "C:\\RDCUINST.LOG"));
        gw.Bad = 1;
        ST(tr_col_walk_state(gw.Count, gw.Bad) == TR_COL_WALK_PARTIAL);

        {
            int writer = 0;

            tr_text_init(&t, text, sizeof(text));
            log_down(&t, 1, &writer);
            ST(strstr(text, "shown under Matched xHCI.") != NULL);
            uc[writer].Dn = -1;
            tr_text_init(&t, text, sizeof(text));
            log_down(&t, 1, &writer);
            ST(strstr(text, "They are shown under an earlier controller.") != NULL);
            uc[writer].Dn = 0;
        }

        /* The no-door log for Code 22 must be truthful on both families. */
        testNodes[1].Problem = TR_COL_PROBLEM_DISABLED;
        for (envNt = 0; envNt <= 1; envNt++) {
            tr_text_init(&t, text, sizeof(text));
            log_down(&t, 1, NULL);
            ST(strstr(text, "disabled (Code 22)") != NULL &&
               strstr(text, "cannot be read while the controller is disabled") != NULL &&
               strstr(text, "whose start failed") == NULL &&
               strstr(text, "Start failure:") == NULL);
        }
        envNt = savedNt;
        gw = savedWalk;
        uc = savedUc;
        ucCount = savedCount;
    }
    ST(col_shape_selftest());
    ST(sizeof(TR_USB_CONN_EX) == 35 && sizeof(TR_USB_CONN_V2) == 16);
#ifndef _WIN64
    ST(sizeof(TR_NIDA) == TR_NIDA_V2_BYTES);
#endif
#undef ST
    tr_sprintf(line, sizeof(line), "%d checks, %d failures", checks, fails);
    say(line, fails != 0);
    return fails == 0 ? INST_EXIT_DONE : INST_EXIT_REFUSED;
}

typedef struct _TR_DLLVER {
    DWORD cbSize;
    DWORD dwMajorVersion;
    DWORD dwMinorVersion;
    DWORD dwBuildNumber;
    DWORD dwPlatformID;
} TR_DLLVER;
typedef HRESULT (CALLBACK *PFN_DLLVER)(TR_DLLVER *);

static int shell_version(void)
{
    HMODULE sh = GetModuleHandleA("shell32.dll");
    PFN_DLLVER get = (PFN_DLLVER)proc(sh, "DllGetVersion");
    TR_DLLVER v;

    if (get == NULL) {
        return 4;
    }
    memset(&v, 0, sizeof(v));
    v.cbSize = sizeof(v);
    if (get(&v) != S_OK) {
        return 4;
    }
    return (int)v.dwMajorVersion;
}

static int register_classes(void)
{
    WNDCLASSA wc;

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = tray_proc;
    wc.hInstance = hInst;
    wc.hIcon = hIconBig;
    wc.lpszClassName = "RdcuTrTray";
    if (!RegisterClassA(&wc)) {
        return 0;
    }
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = fast_proc;
    wc.hInstance = hInst;
    wc.hIcon = hIconBig;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_3DFACE + 1);
    wc.lpszClassName = "RdcuTrFast";
    if (!RegisterClassA(&wc)) {
        return 0;
    }
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = main_proc;
    wc.hInstance = hInst;
    wc.hIcon = hIconBig;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_3DFACE + 1);
    wc.lpszClassName = "RdcuTrMain";
    return RegisterClassA(&wc) != 0;
}

/* ---- WOW64 ---------------------------------------------------------------- */

typedef BOOL (WINAPI *PFN_TR_ISWOW64)(HANDLE, PBOOL);

/* XHCITR.EXE under WOW64 would read the 32-bit registry view and the x86
 * configuration manager, which answers the resource calls with
 * CR_CALL_NOT_IMPLEMENTED, and say nothing of either; so there the
 * window, the icon, /report, /eject, /setlevel and /acpi are
 * XHCITR64.EXE's, started from this one's directory with this command line
 * and this console's handles. A one-shot mode is waited for and its exit
 * code returned; the window and the icon are not waited for. The snapshot
 * modes and /selftest never come here: the snapshot names its bitness in
 * its report. With no XHCITR64.EXE beside it the limits are said and this
 * one runs (owner). Returns 0 when this one is to run, else 1
 * with the exit code in *code. */
static int wow64_handoff(int *code)
{
#ifdef _WIN64
    (void)code;
    return 0;
#else
    PFN_TR_ISWOW64 isWow64;
    BOOL wow = FALSE;
    char self[MAX_PATH + 16];
    char *slash;
    char *cmd;
    const char *tail;
    DWORD n;
    DWORD attr;
    DWORD rc;
    BOOL inherit = FALSE;
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;

    isWow64 = (PFN_TR_ISWOW64)GetProcAddress(GetModuleHandleA("kernel32.dll"),
                                             "IsWow64Process");
    if (isWow64 == NULL || !isWow64(GetCurrentProcess(), &wow) || !wow) {
        return 0;
    }
    n = GetModuleFileNameA(NULL, self, MAX_PATH);
    slash = n > 0 && n < MAX_PATH ? strrchr(self, '\\') : NULL;
    attr = 0xFFFFFFFFUL;
    if (slash != NULL) {
        strcpy(slash + 1, "RDCUTR64.EXE");
        attr = GetFileAttributesA(self);
    }
    if (attr == 0xFFFFFFFFUL || (attr & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        /* Owner (TR-3): no XHCITR64.EXE beside it, so it runs
         * here, with WOW64's limits said, rather than refusing: on the
         * console for a one-shot mode (say), in a box for the window and
         * the icon; not by an elevated child, whose parent said it and
         * waits for its answer. */
        static const char limits[] =
            "This is the RDC USB Tree for 32-bit Windows, and "
            "RDCUTR64.EXE is not beside it. On 64-bit Windows it runs with "
            "limits: it reads the 32-bit view of HKLM\\Software, so what it "
            "shows from the start at login (Run) and from Setup's records "
            "(Software\\RdcUsb) may be wrong, it does not show the devices' "
            "resources, and Eject may fail. For the full tool, put "
            "RDCUTR64.EXE from the package's tools\\rdcutree folder beside it.";
        trWow64Limited = 1;
        if (opts.Result || opts.Collect) {
            return 0;
        }
        if (opts.Report || opts.Acpi || opts.Eject || opts.SetLevel ||
            opts.Set || opts.Restart || opts.Devices) {
            say(limits, 1);
        } else {
            MessageBoxA(NULL, limits, "RDC USB Tree",
                        MB_OK | MB_ICONWARNING);
        }
        return 0;
    }
    /* The command line's tail: everything after the program's own name. */
    tail = GetCommandLineA();
    if (*tail == '"') {
        tail = strchr(tail + 1, '"');
        tail = tail != NULL ? tail + 1 : "";
    } else {
        while (*tail != '\0' && *tail != ' ' && *tail != '\t') {
            tail++;
        }
    }
    cmd = (char *)malloc(strlen(self) + strlen(tail) + 4);
    if (cmd == NULL) {
        if (opts.Collect) {
            col_collect_result(COL_NAMED, "Out of memory.", 1);
        } else {
            say("Out of memory.", 1);
        }
        *code = INST_EXIT_FAILED;
        return 1;
    }
    cmd[0] = '"';
    strcpy(cmd + 1, self);
    strcat(cmd, "\"");
    strcat(cmd, tail);
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    if (stdout_redirected()) {
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
        si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
        inherit = TRUE;
    }
    memset(&pi, 0, sizeof(pi));
    if (!CreateProcessA(self, cmd, NULL, NULL, inherit, 0, NULL, NULL, &si,
                        &pi)) {
        static const char failed[] =
            "RDCUTR64.EXE, the RDC USB Tree for 64-bit Windows, did not start.";

        free(cmd);
        if (opts.Collect) {
            col_collect_result(COL_NAMED, failed, 1);
        } else {
            say(failed, 1);
        }
        *code = INST_EXIT_FAILED;
        return 1;
    }
    free(cmd);
    CloseHandle(pi.hThread);
    rc = INST_EXIT_DONE;
    if (opts.Report || opts.Acpi || opts.Eject || opts.SetLevel || opts.Set ||
        opts.Restart || opts.Devices || opts.Collect) {
        WaitForSingleObject(pi.hProcess, INFINITE);
        if (!GetExitCodeProcess(pi.hProcess, &rc)) {
            rc = INST_EXIT_FAILED;
        }
    }
    CloseHandle(pi.hProcess);
    *code = (int)rc;
    return 1;
#endif
}

/* 1 when the tree view the window's left pane is can be made: not on NT
 * 3.1 and 3.5, whose COMCTL32.DLL is taken to have none (design record
 * 0065, section 2). */
#ifndef RDCU_TREE_EARLY
static int tree_view_class(void)
{
    WNDCLASSA wc;
    HMODULE cc = GetModuleHandleA("comctl32.dll");

    return (cc != NULL && GetClassInfoA(cc, WC_TREEVIEWA, &wc)) ||
           GetClassInfoA(NULL, WC_TREEVIEWA, &wc);
}

#endif

static int tree_model_alloc(void)
{
    uc = (UCTRL *)calloc(TR_MAX_CTRL, sizeof(UCTRL));
    up = (UPORT *)calloc(TR_MAX_UPORTS, sizeof(UPORT));
    tn = (TNODE *)calloc(TR_MAX_TNODES, sizeof(TNODE));
    if (uc == NULL || up == NULL || tn == NULL) {
        free(uc);
        free(up);
        free(tn);
        return 0;
    }
    return 1;
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmdLine, int show)
{
    OSVERSIONINFOA osv;
    char err[512];
    HANDLE single;
    MSG msg;
    int code;
    int colWindow;
    TR_COL_ARG colMode;
    int snapChild = snap_guard_start(__argc, __argv);

    (void)prev;
    (void)cmdLine;
    (void)show;
    hInst = inst;
    colWindow = tr_col_argv_window(__argc, __argv);
    colMode = tr_col_argv_mode(__argc, __argv);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX |
                 (colWindow ? SEM_NOGPFAULTERRORBOX : 0));
    memset(&osv, 0, sizeof(osv));
    osv.dwOSVersionInfoSize = sizeof(osv);
    GetVersionExA(&osv);
    envNt = osv.dwPlatformId == VER_PLATFORM_WIN32_NT;
    trs_set_nine(!envNt);
    envMajor = osv.dwMajorVersion;
    envMinor = osv.dwMinorVersion;
    /* NT before 5.0 and Windows 95: rdc-winwdm's devices and doors
     * (design record 0065). */
    tr_wcm_setup(envNt, envMajor, envMinor);
    /* XHCISNAP's reading (42-A.4): the whole command line is the mode's. */
    if (snapChild) {
        return run_snap(__argc - 3, __argv + 3);
    }
    if (__argc >= 2 && snap_is_mode(__argv[1])) {
        return run_snap(__argc, __argv);
    }
    if (colWindow) {
        if (!tree_model_alloc()) {
            return COL_START_FAILED;
        }
        return run_collect_bounded(COL_WINDOW, __argv[2]);
    }
    if (tr_parse_args(__argc, __argv, &opts, err, sizeof(err)) != 0) {
        if (colMode != TR_COL_ARG_NONE) {
            col_collect_result(COL_NAMED, err, 1);
        } else {
            say(err, 1);
        }
        return INST_EXIT_REFUSED;
    }
    if (opts.SelfTest) {
        return run_selftest();
    }
    if (wow64_handoff(&code)) {
        return code;
    }
    /* A one-shot collection must leave the user's settings alone and let
     * Setup's quit request take precedence over the report read. */
    if (opts.Collect) {
        if (!tree_model_alloc()) {
            col_collect_result(COL_NAMED, "Out of memory.", 1);
            return INST_EXIT_FAILED;
        }
        return run_collect_bounded(COL_NAMED, opts.CollectPath);
    }
    /* The settings an earlier build kept under its name, moved before
     * anything reads them (design record 0002, section 2). */
    inst_trkey_move_user(NULL);
    /* /acpi on NT: the firmware interface and nothing else, no window
     * state or device read (record 25 section 21 item 1). */
    if (opts.Acpi && envNt) {
        return run_acpi();
    }
    if (opts.Tray) {
        /* The start at login: the user's choice first, before any window,
         * icon or thread (record 25 section 7.4). */
        DWORD v;
        int have;
        have = login_read(&v);
        if (!tr_tray_login_start(1, have, v)) {
            return INST_EXIT_DONE;
        }
    }
    InitCommonControls();
#ifndef RDCU_TREE_EARLY
    {
        /* The Settings window's list and tab classes: under Common
         * Controls 6 (XP and later, the manifest) InitCommonControls
         * registers none; looked up, as 98 SE's comctl32 may lack it. */
        typedef BOOL (WINAPI *PFN_ICCEX)(const INITCOMMONCONTROLSEX *);
        PFN_ICCEX iccEx = (PFN_ICCEX)GetProcAddress(
            GetModuleHandleA("comctl32.dll"), "InitCommonControlsEx");
        INITCOMMONCONTROLSEX icc;
        icc.dwSize = sizeof(icc);
        icc.dwICC = ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES;
        if (iccEx != NULL) {
            iccEx(&icc);
        }
    }
#endif
    load_routines();
    watch_start();
    settings_load();
    if (!tree_model_alloc()) {
        say("Out of memory.", 1);
        return INST_EXIT_FAILED;
    }
    if (opts.Devices) {
        return run_devices();
    }
    if (opts.Acpi) {
        return run_acpi();
    }
    if (opts.Eject) {
        return run_eject();
    }
    if (opts.SetLevel) {
        return run_setlevel();
    }
    if (opts.Set) {
        return run_set();
    }
    if (opts.Restart) {
        return run_restart();
    }
#ifndef RDCU_TREE_EARLY
    if (envNt && envMajor == 3 && envMinor < 51 && !tree_view_class()) {
        /* NT 3.1 and 3.5 (design record 0065, section 6). */
        say("The RDC USB Tree's window needs Windows NT 3.51 or later. "
            "/report <file> writes the report on this computer.", 1);
        return INST_EXIT_REFUSED;
    }

#endif

    /* One tray per session; a second plain start asks the first to show
     * its window (record 25 section 7.1). */
    msgShow = RegisterWindowMessageA("RdcuTrShow");
    SetLastError(0);
    single = CreateMutexA(NULL, FALSE, env_ns() ? "Local\\RdcuTrTray" : "RdcuTrTray");
    if (single == NULL) {
        /* Not created: one may exist that this user cannot take over. */
        single = OpenMutexA(SYNCHRONIZE, FALSE,
                            env_ns() ? "Local\\RdcuTrTray" : "RdcuTrTray");
        if (single == NULL) {
            say("The RDC USB Tree cannot tell whether it is already running, "
                "so it does not start a second one.", 1);
            return INST_EXIT_REFUSED;
        }
        SetLastError(ERROR_ALREADY_EXISTS);
    }
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND other = FindWindowA("RdcuTrTray", NULL);
        DWORD start = GetTickCount();
        /* The first one may still be starting (it waits for an installer
         * for up to 20 s before its window exists). */
        while (other == NULL && !opts.Tray && GetTickCount() - start < 25000) {
            Sleep(250);
            other = FindWindowA("RdcuTrTray", NULL);
        }
        if (other != NULL && !opts.Tray) {
            PostMessageA(other, msgShow, 0, 0);
        }
        CloseHandle(single);
        return INST_EXIT_DONE;
    }
    if (quit_asked()) {
        /* An installer is replacing the tool: wait for it to finish. */
        DWORD start = GetTickCount();
        while (quit_asked() && GetTickCount() - start < 20000) {
            Sleep(250);
        }
    }
    hIconBig = LoadIconA(inst, MAKEINTRESOURCEA(IDI_APP));
    hIconSmall = (HICON)LoadImageA(inst, MAKEINTRESOURCEA(IDI_APP), IMAGE_ICON,
                                   GetSystemMetrics(SM_CXSMICON),
                                   GetSystemMetrics(SM_CYSMICON), 0);
    if (hIconSmall == NULL) {
        hIconSmall = hIconBig;
    }
    hIconRedSmall = (HICON)LoadImageA(inst, MAKEINTRESOURCEA(IDI_RED), IMAGE_ICON,
                                      GetSystemMetrics(SM_CXSMICON),
                                      GetSystemMetrics(SM_CYSMICON), 0);
    hFixed = CreateFontA(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                         ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                         DEFAULT_QUALITY, FIXED_PITCH | FF_MODERN, "Courier New");
    hAccel = LoadAcceleratorsA(inst, MAKEINTRESOURCEA(IDR_ACCEL));
    if (!register_classes()) {
        return INST_EXIT_FAILED;
    }
    shellV5 = shell_version() >= 5;
    shellV6 = shell_version() >= 6;
    msgTaskbarCreated = RegisterWindowMessageA("TaskbarCreated");
    /* A hidden top-level window, so the TaskbarCreated broadcast and
     * XHCIINST's WM_CLOSE both reach it. */
    hTray = CreateWindowExA(WS_EX_TOOLWINDOW, "RdcuTrTray", "RDC USB Tree",
                            WS_POPUP, 0, 0, 0, 0, NULL, NULL, inst, NULL);
    if (hTray == NULL) {
        return INST_EXIT_FAILED;
    }
    refresh_model(0);
    tray_add();
    /* The quick save's hotkey, where this user turned it on. */
    hkKey = hk_load();
    hk_apply();
    fast_announce();
    poll();
    SetTimer(hTray, TIMER_POLL, TRAY_POLL_MS, NULL);
    if (!opts.Tray ||
        (!iconAdded && tr_wcm_on() && FindWindowA("Shell_TrayWnd", NULL) == NULL)) {
        /* NT 3.x: no taskbar, so no notification area: the window, so
         * that the tool is never running with nothing to show (design
         * record 0065, section 6). Elsewhere a taskbar started later adds
         * the icon (TaskbarCreated), as before. */
        open_window();
    }

    code = INST_EXIT_DONE;
    for (;;) {
        WaitMessage();
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                goto done;
            }
#ifdef RDCU_TREE_EARLY
            if (early_tree_message(&msg)) {
                continue;
            }
#endif
            if (hMain != NULL && hAccel != NULL &&
                (msg.hwnd == hMain || IsChild(hMain, msg.hwnd)) &&
                TranslateAcceleratorA(hMain, hAccel, &msg)) {
                continue;
            }
            if (hFastWnd != NULL && IsDialogMessageA(hFastWnd, &msg)) {
                continue;
            }
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
    }
done:
    collect_window_close();   /* the child enforces its own deadline */
    tray_remove();
    if (hFixed != NULL) {
        DeleteObject(hFixed);
    }
    if (single != NULL) {
        CloseHandle(single);
    }
    return code;
}
