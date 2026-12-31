from pathlib import Path
import re
import sys

root, stage, core = map(Path, sys.argv[1:])


def read(name):
    return (root / 'src/installer' / (name + '.c')).read_text(encoding='ascii')


# Consume comments and literals as tokens so their braces cannot end a
# function. A definition has a body after its declaration, unlike a prototype.
tokens = re.compile(r'/\*[\s\S]*?\*/|//[^\n]*|"(?:\\.|[^"\\])*"|'
                    r"'(?:\\.|[^'\\])*'|[{}]")


def function(source, name):
    start = re.search(r'(?m)^(?:static\s+)?[\w *]+\b' + name +
                      r'\s*\([^;{}]*?\)\s*\{', source)
    if start is None:
        raise ValueError('missing definition of ' + name)
    depth = 1
    for token in tokens.finditer(source, start.end()):
        depth += (token[0] == '{') - (token[0] == '}')
        if depth == 0:
            return source[start.start():token.end()]
    raise ValueError('missing closing brace of ' + name)


engine = read('rdcu_inst_eng')
removal_routes = [function(engine, name) for name in (
    'upg_redo_note', 'upg_redo_scan_one', 'upg_redo_mark', 'upg_redo_remove',
    'upg_op_sweep')]
(stage / 'upg_removal_routes.inc').write_bytes(
    ('\n'.join(removal_routes).replace('\n', '\r\n')
     + '\r\n').encode('ascii'))
(stage / 'inst_usage.h').write_bytes((function(engine, 'inst_eng_usage') + '\n')
                                     .replace('\n', '\r\n').encode('ascii'))
upgrade_text = [re.search(r'^static const char ' + name + r'\[\]\s*=\s*"[^"\n]+";',
                          engine, re.M)[0]
                for name in ('upgradeConfirm', 'upgradeSummary')]
wait_advice = re.search(r'^static const char unjWaitAdvice\[\]\s*=\s*"[^"\n]+";',
                        engine, re.M)[0]
source = upgrade_text + [wait_advice] + [re.search(r'^#define INST_UAS_LOGON_CHECK[^\n]*', engine, re.M)[0]]
source += [function(engine, name) for name in (
    'usb_apply', 'inst_eng_usb_choose', 'ehci_in', 'pfw_run_mode', 'flat_inf_in_plan',
    'stage_plan',
    'confirm_words', 'inst_unj_set_service_context', 'nothing_pending', 'run_install_nt', 'copy_plan_9x',
    'sys_9x_uas_wait', 'sys_9x_uas_preflight', 'stale_usb_repair_skipped',
    'uas_boot_logon_enabled', 'run_install_9x',
    'upgrade_work_text', 'inst_eng_confirm_text', 'inst_eng_summary_head')]
source += [function(read('rdcu_inst_stk'), 'inst_stk_ehci_in')]
core_header = (root / 'src/installer/rdcu_inst_core.h').read_text(encoding='ascii')
(stage / 'ehci_stage_vxd.h').write_bytes('\r\n'.join(
    re.findall(r'^#define INST_(?:VSD_(?:NONE|INACTIVE|SELECTED|DESELECTED|UNINSTALL)|PFW_SYS_\w+) [^\n/]*',
               core_header, re.M) + ['']).encode('ascii'))
source += [function(read('rdcu_inst_core'), name) for name in (
    'inst_confirm_text', 'inst_summary_head', 'inst_pfw_usb_mode',
    'inst_pfw_decode_only')]

# The static-VxD key's writer, over a registry the fixture supplies.
(stage / 'pfw_key_routes.h').write_bytes(('\n\n'.join(
    function(engine, name) for name in (
        'pfw_key_is_set', 'pfw_only_value', 'pfw_key_write')) + '\n')
    .replace('\n', '\r\n').encode('ascii'))

# SYSTEM.INI's mouse line and the WININIT.INI queue it is written under, in
# a folder the fixture supplies.
(stage / 'vmd_routes.h').write_bytes(('\n\n'.join(
    [re.search(r'^typedef struct _VSD_DELETE \{.*?^\} VSD_DELETE;', engine, re.M | re.S)[0],
     re.search(r'^static const char vmdFailed\[\] =.*?;', engine, re.M | re.S)[0],
     re.search(r'^static const char vmdQueued\[\] =.*?;', engine, re.M | re.S)[0],
     'static int vmdSeen;'] +
    re.findall(r'^#define INST_VE_U\w+ +\d+', engine, re.M) +
    [function(engine, name) for name in (
        'read_file', 'delete_file', 'wininit_text', 'vsd_delete_line',
        'vsd_entry_r', 'sys_9x_side', 'sys_9x_short', 'sys_9x_entry',
        'sys_9x_take_back', 'sys_9x_queue', 'vmd_read', 'vmd_put',
        'vmd_holds', 'vmd_queue', 'vmd_write', 'vmd_wait', 'vmd_waits', 'vmd_run', 'inst_eng_vmd_plan')]) + '\n')
    .replace('\n', '\r\n').encode('ascii'))

# Keep NT's actual store loop guard, with only the store call replaced.
body = function(engine, 'stage_nt')
start = body.index('    for (k =')
end = body.index('        if (groupVerdict[', start)
source.append('static int stage_nt(unsigned mask)\n{\n    int k;\n' +
              body[start:end] +
              '        stage_inf(instInfFile[k]);\n    }\n    return 1;\n}')

# Keep the legacy routes' plan-to-INF handoff. The fixtures supply driver
# selections in the same form as the packages, and mock file writes.
ntw = read('rdcu_inst_ntw')
body = function(ntw, 'plan_make')
end = body.index('    if (!reading()) {', body.index('p->In[i] = inst_nt_drv_in'))
start = body.rindex('    for (i = 0; i < NTW_DEFS;', 0, end)
source.append('static void select_ntw(NTW_PLAN *p)\n{\n    int i;\n' +
              body[start:end] + '}')
body = ntw[ntw.index('case NTI_ST_INFS:'):]
start = body.index('\n') + 1
end = body.index('            break;\n        default:', start)
source.append('static void install_ntw(NTW_PLAN *p)\n{\n'
              '    int i, failed = 0;\n    char path[40], sha[65];\n'
              '    unsigned long n = 0;\n' + body[start:end] + '}')

w95 = read('rdcu_inst_w95w')
source.append(function(w95, 'w95_skip_xhci_inf'))
body = function(w95, 'inst_w95_run')
start = body.index('    join(dir, sizeof(dir), winDir, "INF')
end = body.index('    if (!record_write())', start)
source.append('static void install_w95(int serialStage)\n{\n'
              '    int i, failed = 0, hidStage = 1;\n    char dir[40], to[40];\n' +
              body[start:end] + '}')

(stage / 'ehci_stage_routes.h').write_bytes(('\n\n'.join(source) + '\n')
                                           .replace('\n', '\r\n').encode('ascii'))


# Build the actual EHCI control routine and the two client URB routes.
# The fixture supplies the kernel completion and request queue.
usbdi = (root / 'src/wdm/ehci/usbdi.c').read_text(encoding='ascii')
urb = function(usbdi, 'Urb')
start = urb.index('    case URB_FUNCTION_CONTROL_TRANSFER: {')
end = urb.index('    case URB_FUNCTION_SET_DESCRIPTOR_TO_DEVICE:', start)
control_cases = urb[start:end]
(stage / 'ehci_usbdi_control.h').write_bytes((
    function(usbdi, 'Control') + '\n\n' +
    'static NTSTATUS Urb(UD_FUNC *F, PIRP Irp, PURB U)\n{\n'
    '    USHORT fn = U->UrbHeader.Function;\n'
    '    struct _URB_CONTROL_DESCRIPTOR_REQUEST *dr = &U->UrbControlDescriptorRequest;\n\n'
    '    U->UrbHeader.Status = USBD_STATUS_PENDING;\n'
    '    switch (fn) {\n' + control_cases +
    '    default:\n'
    '        return Fail(Irp, U, USBD_STATUS_INVALID_PARAMETER);\n'
    '    }\n}\n').replace('\n', '\r\n').encode('ascii'))


# Use the driver's request and DMA cache state, with the WDM and core entries
# supplied by the fixture. Each production function is staged whole.
start = usbdi.index('#define UD_TAG')
end = usbdi.index('static KSPIN_LOCK UdLock;')
types = usbdi[start:end]
start = usbdi.index('static const ULONG BufSize')
end = usbdi.index('static int BufClass', start)
buf_globals = usbdi[start:end]
(stage / 'ehci_usbdi_iso_types.h').write_bytes(
    (types + buf_globals).replace('\n', '\r\n').encode('ascii'))

iso = [function(usbdi, name) for name in (
    'BufClass', 'BufGet', 'BufPut', 'BufRefill', 'UsbdStatus', 'NtStatusOf',
    'Finish', 'CompleteList', 'IsoEnd', 'DrainPipeWait', 'CancelIsoPipe',
    'IsoDone', 'StartIso', 'PumpIso', 'Pump', 'CancelIrp', 'ClientBuffer',
    'Queue', 'Fail', 'NewReq', 'Isoch', 'AbortPipe')]
(stage / 'ehci_usbdi_iso.h').write_bytes((
    'static void PumpIso(UD_FUNC *F, UD_PIPE *P, PLIST_ENTRY Done);\n\n' +
    '\n\n'.join(iso) + '\n').replace('\n', '\r\n').encode('ascii'))

# Compile the PCI write service and wake repair against the suite's WDM fixtures.
pci = (root / 'src/wdm/ehci/rdcu_ehci_os.c').read_text(encoding='ascii')
request = re.search(r'(?ms)^#define EHCI_PCI_WAIT_MS .*?^} EHCI_PCI_WRITE;', pci).group()
warn = re.search(r'(?m)^#define LOG_WARN [^\n]+$', pci)[0]
writes = [warn, request] + [function(pci, name) for name in (
    'PciWriteRelease', 'PciWriteDone', 'PciWriteWait', 'PciWrite9x',
    'PciWrite', 'RdcuSvcPciWrite', 'RdcuEhciCfgWrite', 'BusMasterRead',
    'RdcuSvcBusMasterOff')]
pnp = (root / 'src/wdm/ehci/rdcu_ehci_pnp.c').read_text(encoding='ascii')
writes += [re.search(r'(?ms)^#define EHCI_PCI_BUS_MASTER .*?^} EHCI_POWER_HEADER;', pnp).group()]
pure = (root / 'src/wdm/ehci/rdcu_ehci_pure.c').read_text(encoding='ascii')
writes += [function(pure, name) for name in ('RdcuEhciHeaderBar', 'RdcuEhciHeaderCheckKind')]
writes += [function(pnp, name) for name in ('PowerHeader', 'ReadPowerHeader', 'HeaderCheck')]
(stage / 'ehci_pci_write.h').write_bytes(
    ('\n\n'.join(writes) + '\n').replace('\n', '\r\n').encode('ascii'))

# Use the real MMIO and port accessors with fake hardware.
start = pci.index('static LONG PortRefusedLogged;')
end = pci.index("/* The interrupt's exclusion", start)
end = pci.rindex('/* ----------------', start, end)
windows = [function(pure, name) for name in (
    'RdcuEhciOwnedAddKind', 'RdcuEhciOwnedReachableKinds', 'RdcuEhciPortInWindow',
    'RdcuEhciPackPortWindow', 'RdcuEhciPackedPortContains')]
windows.append(pci[start:end])
(stage / 'test_ehcipci_window.inc').write_bytes(
    ('\n\n'.join(windows) + '\n').replace('\n', '\r\n').encode('ascii'))

# Compile the real scope gates with synthetic Windows APIs. Stop at the
# next operation that could use the package or the local Windows system.
def between(body, first, last):
    start = body.index(first)
    return body[start:body.index(last, start)]


begin_body = function(engine, 'inst_eng_begin')
early = between(begin_body, '    osRead =', '    if ((!opts.List')
begin = between(begin_body, '    if (!osRead)', '    /* Design record 32 sections 8')
boot = between(function(engine, 'inst_eng_boot_run'), '#ifdef RDCU_SCOPE_98UP', '#else')
setup_source = read('rdcu_setup')
setup = between(function(setup_source, 'setup_run'),
                '    {\n        OSVERSIONINFOA version;', '            osPlatform = version.dwPlatformId')
setup = setup.replace('api->get_version', 'setup_get_version').replace('fail(api, ', 'fail(')
script = between(function(read('rdcuscr'), 'main'),
                 '#ifdef RDCU_SCOPE_GATE', '    r = inst_una_wow64_start')
console_source = read('rdcuinst')
console = between(function(console_source, 'main'),
                  '#ifdef RDCU_SCOPE_GATE', '    /* INSTALL.BAT')
wizard = between(function(read('rdcuwiz'), 'WinMain'),
                 '    asked =', '    InitializeCriticalSection(&textLock);')
routes = ['#include "../installer/rdcu_inst_os.h"',
          function(engine, 'inst_eng_os_read'), function(engine, 'stor_first_edition'),
          function(engine, 'package_file_rel'), '#ifdef RDCU_SCOPE_GATE',
          function(engine, 'inst_eng_scope_refusal'),
          function(console_source, 'launched_by_explorer'),
          function(console_source, 'pause_on_refusal'), '#endif',
          '#ifdef RDCU_SCOPE_98UP']
routes += [function(engine, 'boot_nt4_inventory')]
routes += ['static int engine_boot(void)\n{\n' + boot + '#endif\n}',
           '#else',
           function(read('rdcu_inst_nt'), 'inst_nt_audio_os'),
           function(read('rdcu_inst_wwdm'), 'inst_wwdm_kind'),
           '#endif', '#ifdef RDCU_NOBOOT',
           function(engine, 'inst_eng_parse'), function(engine, 'inst_eng_usage'),
           '#endif']
routes += [
    'static int engine_begin(void)\n{\n    PFN_ISWOW64 isWow64;\n    BOOL wow = FALSE;\n    int osRead;\n' +
    early + '    writes++;\n' + begin + '    return CONTINUE;\n}',
    function(setup_source, 'setup_get_version'),
    'static int setup_begin(void)\n{\n' + setup + '        }\n    }\n    return CONTINUE;\n}',
    'static int console_begin(int argc, char **argv)\n{\n' + console +
    '    return CONTINUE;\n}',
    'static int script_begin(void)\n{\n' + script + '    return CONTINUE;\n}',
    'static int wizard_begin(void)\n{\n    int asked, stripped;\n' + wizard +
    '    (void)asked;\n    (void)stripped;\n    return CONTINUE;\n}']
(stage / 'installer_scope_routes.h').write_bytes(('\n\n'.join(routes) + '\n')
                                                .replace('\n', '\r\n').encode('ascii'))

# Take the live boot offer and run paths, with file and process operations
# supplied by the fixture. The source-family lookup is linked from rdcubcp.
btm = read('rdcu_inst_btm')
typedefs = between(engine, 'typedef int (*BOOT_CONVERT)', 'static int boot_dispatch')
launch_type = between(btm, 'typedef int (*BOOT_LAUNCH)', 'static int converter_start')
boot_routes = [function(engine, 'boot_family'), function(btm, 'inst_btm_offers'),
               function(engine, 'inst_eng_boot_offers'),
               launch_type, function(btm, 'converter_start'),
               function(btm, 'inst_btm_convert'),
               typedefs, function(engine, 'boot_dispatch'),
               function(engine, 'inst_eng_boot_run')]
(stage / 'installer_boot_routes.h').write_bytes(('\n\n'.join(boot_routes) + '\n')
                                              .replace('\n', '\r\n').encode('ascii'))

# Drive the upgrade decision and the wizard's messages with a fake 9x read.
# Keep the dispatch arms that normally require the rest of the property sheet.
wiz = read('rdcuwiz')
cancel = between(function(wiz, 'page_proc'),
                 '        case PSN_QUERYCANCEL:', '        case PSN_HELP:')
next_read = between(function(wiz, 'page_proc'),
                    '        case PSN_WIZNEXT:', '            if ((page')
start_read = between(function(wiz, 'sheet_cb'),
                     '        if (read_on_sheet())',
                     '    }\n    return 0;')
done = between(function(wiz, 'sheet_sub'),
               '        int hosted;', '        return 0;\n    }\n    if (msg == WM_APP_UNSTEADY')
skip = between(function(wiz, 'page_skipped'),
               '    case P_UPGRADE:', '    case P_BASIC:')
box = between(function(wiz, 'comp_fill'),
              '    CheckDlgButton(dlg, IDC_C_DRIVERS,',
              '    if (takeHere)')
una_route = between(function(wiz, 'WinMain'), '    bootCommand =',
                    '    uninstallMode =')
read_stack = function(engine, 'stk_read')
lock_first = between(read_stack, '    if (upgOn) {\n        /* The upgrade',
                     '    logonly("stack: xHCI box')
lock_apply = between(read_stack, '    if (upgOn && first == usbInclude)',
                     '\n    return 1;')
upgrade_routes = upgrade_text + [function(engine, name) for name in (
    'refusal_out',
    'file_starts_readable', 'windows_usb_files_9x', 'upg_install_9x',
    'is_win7', 'win7_usbxhci', 'ctrl_disabled_left', 'take_candidate',
    'upg_ctl_walk', 'upg_controllers',
    'upg_decide', 'upg_move_inf', 'plan_row_inf', 'upg_plan_text', 'row_text',
    'inst_eng_found',
    'inst_eng_upgrade_pending', 'upgrade_work_text', 'inst_eng_confirm_text',
    'inst_eng_summary_head',
    'inst_eng_usb_state', 'inst_eng_stk_keeps', 'run_guard_give', 'inst_eng_guard_release',
    'inst_eng_end', 'driver_start_read', 'cm_boot_gate', 'cm_boot_refusal', 'testsigning_note_cm',
    'usb_signing_note', 'testsigning_note0', 'testsigning_note',
    'inst_eng_refusal_text', 'inst_eng_plan_refusal', 'stk_gb_stop',
    'inst_eng_comp_refusal', 'inst_eng_tb_forced', 'inst_eng_tb_choose')]
upgrade_routes += ['static int cm_plan_signing(void)\n{\n' +
                   '    int signingFirst = instWindow && is_win7();\n' +
                   between(function(engine, 'plan_nt'),
                           '    if (signingFirst) {\n        testsigning_note();', '\n}') + '\n}']
# Exercise the full scope's hosted apply state, as well as the shared read.
upgrade_routes += ['#undef RDCU_SCOPE_98UP',
                   function(wiz, 'job_complete_state'), '#define RDCU_SCOPE_98UP']
upgrade_routes += [function(wiz, name) for name in (
    'end_run', 'job_save_completion', 'read_in_progress',
    'job_post_completion', 'job_saved', 'job_poll', 'buttons', 'welcome_refused',
    'tb_alone_box', 'first_plan_code', 'welcome_reason', 'welcome_state',
    'read_on_sheet', 'sheet_keys', 'wizard_result')]
upgrade_routes += [
    re.search(r'^static const int installOrder\[\] = \{[^}]+\};', wiz, re.M)[0]
    .replace('RDCU_NOBOOT', 'RDCU_SCOPE_98UP'),
    'static void read_stack_choice(int first)\n{\n    char line[80];\n' +
    lock_first + lock_apply + '\n}',
    'static int notify_page(HWND dlg, INST_OPTS *opts, int code)\n{\n'
    '    int page = P_WELCOME;\n    switch (code) {\n' +
    next_read + '        SET_RESULT(dlg, 0);\n        return TRUE;\n' +
    cancel + '    }\n    return 0;\n}',
    'static void wizard_start_read(void)\n{\n    int timer = 1;\n' + start_read + '}',
    'static int done_message(WPARAM wp)\n{\n' + done + '    return 0;\n}',
    'static int skip_page(int page)\n{\n    switch (page) {\n' +
    skip + '    }\n    return 0;\n}',
    'static void draw_xhci(HWND dlg)\n{\n' + box + '}',
    'static int frontend_route(INST_OPTS *opts, int unattended)\n{\n' +
    una_route + '    return -1;\n}']
(stage / 'wizard_upgrade_routes.h').write_bytes(('\n\n'.join(upgrade_routes) + '\n')
                                               .replace('\n', '\r\n').encode('ascii'))

# Exercise the production descriptor admission and completion with fake I/O.
ehci = (root / 'src/wdm/ehci/rdcu_ehci_door.c').read_text(encoding='ascii')
pure = (root / 'src/wdm/ehci/rdcu_ehci_pure.c').read_text(encoding='ascii')
xhci = (root / 'src/wdm/rdcu_hcd_door.c').read_text(encoding='ascii')
hub = (core / 'src/xhci/xhci_hub.c').read_text(encoding='ascii')
read_type = re.search(r'typedef struct _DOOR_HUB_READ \{[^}]+\} DOOR_HUB_READ;', ehci)[0]
timeout = re.search(r'(?m)^#define DOOR_FWD_TIMEOUT_MS .*$', ehci)[0]
adapt = (core / 'src/xhci/xhci_adapt.h').read_text(encoding='ascii')
max_control = re.search(r'(?m)^#define XHCI_ADAPT_MAX_CONTROL .*$', adapt)[0]
xhci_read = re.search(r'typedef struct _HCD_DOOR_READ \{[^}]+\} HCD_DOOR_READ;', xhci)[0]
xhci_defines = re.findall(r'(?m)^#define HCD_DOOR_(?:READ_LIMIT|READ_TIMEOUT_MS|BUSY_WAIT_MS) .*$', xhci)
xhci_mark = re.search(r'(?m)^static const UCHAR hcdDoorCleanedMark .*$', xhci)[0]
# The function-backed and hub dispatch share this guard inside the core gate.
# Pin its reach to both cases and its position before the forwarding context.
dispatch = function(ehci, 'DoorHubRequest')
if not re.search(r'case RDCU_EHCI_DSRC_FUNC:\s*case RDCU_EHCI_DSRC_HUB:'
                 r'[^}]+}\s*st = \(RDCU_EHCI_U32\)DoorDescLength\(plan.Length, d->MaxControl\);'
                 r'\s*if \(st != RDCU_EHCI_ST_SUCCESS\) \{\s*break;\s*}\s*Fwd->Kind', dispatch):
    raise ValueError('missing live descriptor admission before forwarding')

service = function(ehci, 'RdcuEhciDoorService')
service = between(service, '    RDCU_EHCI_U32 act;', '    KeAcquireSpinLock')
service = service.split('\n', 1)[1]
door = [read_type, timeout, xhci_read, max_control, function(pure, 'RdcuEhciDescInfo')] + xhci_defines
door += [function(ehci, name) for name in (
    'DoorDescLength', 'DoorAnswer', 'DoorHubDone', 'DoorHubFree',
    'DoorHubRetire', 'DoorHubHoldDma', 'DoorHubReap',
    'RdcuEhciDoorRelease', 'DoorHubStatus', 'DoorHubDevice',
    'DoorReadHubRequest', 'DoorHubAnswer', 'DoorHubFinish', 'DoorHubProgress')]
door += ['static void ServiceHubRead(PRDCU_EHCI_EXT Ctrl)\n{\n'
         '    struct RdcuHost *host = Ctrl->Host;\n' + service + '}']
door += [function(hub, name) for name in (
    'xhciHubGet32', 'XhciHubDescPlan', 'XhciHubDescInfo')]
door += [xhci_mark]
door += [function(xhci, name) for name in (
    'hcdDoorCancel', 'hcdDoorTimeLeft', 'hcdDoorClaim',
    'hcdDoorArm', 'hcdDoorDeadline', 'hcdDoorPend',
    'hcdDoorTake', 'hcdDoorRefuseOf', 'hcdDoorRefuse', 'HcdDoorQueueInit',
    'HcdDoorQueueOpen', 'HcdDoorQueueClose', 'hcdDoorDescPlan', 'hcdDoorReadDone', 'hcdDoorReadFree',
    'hcdDoorReadRetire', 'hcdDoorReadReap', 'HcdDoorReadRelease',
    'hcdDoorReadStatus', 'hcdDoorReadDescriptor', 'hcdDoorServeOne',
    'HcdDoorService', 'hcdDoorDescriptor')]
(stage / 'door_desc_routes.h').write_bytes(
    ('\n\n'.join(door) + '\n').replace('\n', '\r\n').encode('ascii'))

# The Tree fixture supplies Windows calls and the displayed selection.
tree = (root / 'src/tree/rdcutree.c').read_text(encoding='ascii')
tree_types = [
    re.search(r'typedef struct _' + name + r' \{[^}]+\} ' + name + ';', tree)[0]
    for name in ('DNODE', 'WALK', 'USBREQ', 'USBWORK', 'USBJOB')]
tree_defines = re.findall(r'(?m)^#define (?:TR_CM_DRP_\w+|TR_CR_\w+|'
                          r'TR_GETIDLIST_\w+|TR_UI_NOT_OK|TR_MAX_DEVS|TR_MSZ|TR_PROP_SCRATCH|'
                          r'TR_USB_SET_FAIL_BYTES|TR_USB_REL_MAX|'
                          r'WM_TREJECT|WM_TRAYICON|TIMER_\w+) .*$', tree)
(stage / 'tree_eject_types.h').write_bytes(
    ('\n\n'.join(tree_defines + tree_types) + '\n').replace('\n', '\r\n').encode('ascii'))
job = [function(tree, name) for name in (
    'env_w2k', 'join', 'first_hw', 'dn_started', 'dn_name', 'driver_key_path',
    'cm_prop', 'dword_prop', 'prop_ok', 'prop9x', 'dn_read', 'walk_from',
    'walk_into', 'walk', 'walk_find_id', 'usb_desc', 'fast_win_bos', 'usb_relations',
    'usb_set_buf', 'usb_set', 'usb_call_available', 'usb_is_disk', 'usb_facts', 'usb_after',
    'usb_revalidate', 'usb_run', 'usb_eject_thread', 'usb_eject_answer', 'usb_eject_collect',
    'usb_eject_start', 'usb_eject_window_closed', 'usb_eject_ui', 'ej_unit',
    'quit_all', 'tray_eject_exit_blocks')]
(stage / 'tree_eject_routes.h').write_bytes(
    ('\n\n'.join(job) + '\n').replace('\n', '\r\n').encode('ascii'))


# The start-failure routes with synchronous PnP, registry, and core fixtures.
pnp = (root / 'src/wdm/ehci/rdcu_ehci_pnp.c').read_text(encoding='ascii')
door = (root / 'src/wdm/ehci/rdcu_ehci_door.c').read_text(encoding='ascii')
pure = (root / 'src/wdm/ehci/rdcu_ehci_pure.c').read_text(encoding='ascii')
pure_h = (root / 'src/wdm/ehci/rdcu_ehci_pure.h').read_text(encoding='ascii')
types = re.findall(r'^typedef unsigned (?:long|char) +RDCU_EHCI_U(?:8|32);$', pure_h, re.M)
types += [re.search(r'^typedef .*\(\*RDCU_EHCI_READ32\).*;$', pure_h, re.M)[0]]
types += [re.search(r'(?ms)^typedef struct _' + name + r' \{.*?^} ' + name + ';', pure_h)[0]
          for name in ('RDCU_EHCI_RES', 'RDCU_EHCI_GATE')]
types += [re.search(r'^#define ' + name + r' +[^\n]*', pure_h, re.M)[0]
          for name in ('RDCU_EHCI_HC_UHCI', 'RDCU_EHCI_HC_OHCI', 'RDCU_EHCI_HC_EHCI',
                       'RDCU_EHCI_HB_START_FAILED', 'RDCU_EHCI_HB_S5', 'RDCU_EHCI_R_NODEV',
                       'RDCU_EHCI_PICK_OK', 'RDCU_EHCI_PICK_NONE',
                       'RDCU_EHCI_PICK_HIGH', 'RDCU_EHCI_PICK_PORT_XLATE', 'RDCU_EHCI_PICK_PORT_RANGE',
                       'RDCU_EHCI_PORT_LAST', 'RDCU_EHCI_INT_LATCHED', 'RDCU_EHCI_INT_SHARE_SHARED')]
(stage / 'ehci_start_failure_types.h').write_bytes(
    ('\n\n'.join(types) + '\n').replace('\n', '\r\n').encode('ascii'))
start_routes = [between(pci, 'typedef struct _EHCI_SFR_READ', "/* The start-failure record's first bytes")]
start_routes += [re.search(r'^#define EHCI_SFR_VALUE .*$', pci, re.M)[0],
                 re.search(r'^#define CM_RESOURCE_INTERRUPT_MESSAGE .*$', pnp, re.M)[0]]
start_routes += [function(pci, name) for name in (
    'EhciTakeSfr', 'EhciSfrResources', 'RdcuEhciOsStartRecord')]
start_routes += [function(pure, name) for name in (
    'RdcuEhciTypeDisabled', 'RdcuEhciGateOpen', 'RdcuEhciPickWindow',
    'RdcuEhciOhciRevisionOk', 'RdcuEhciOhciPortsOk', 'RdcuEhciCapsOk',
    'RdcuEhciHcsParamsOk', 'EhciWindowOk', 'RdcuEhciProbeWindow',
    'RdcuEhciIrqParameters', 'RdcuEhciHandBack', 'RdcuEhciHandBackHc')]
start_routes += [function(door, name) for name in (
    'DoorCtrlOpen', 'RdcuEhciDoorCtrlFailed')]
start_routes += [re.search(r'^#define EHCI_START_RES_MAX .*$', pnp, re.M)[0]]
start_routes += [function(pnp, name) for name in (
    'ExtWindow', 'WindowRead', 'WindowProbe', 'HandBack', 'CoreAdd', 'CoreRemove',
    'Report', 'TakeOverStarts', 'StartRes', 'StartInterrupt',
    'StartInterruptGrant', 'FdoStartFailed', 'StartLeaveSlot', 'FdoStart')]
(stage / 'ehci_start_failure.h').write_bytes(
    ('\n\n'.join(start_routes) + '\n').replace('\n', '\r\n').encode('ascii'))

# The connection manager's lines around its register window's mapping (test_map).
nhi = (root / 'src/wdm/cm/rdcu_cm_nhi.c').read_text(encoding='ascii')
cm_map = between(function(nhi, 'CmNhiStartWork'), '    nhi->StartStatus = RdcuMapWindow(',
                 "    /* The platform's USB4 handover").replace('return;', 'return 0;')
(stage / 'cm_map_route.h').write_bytes(
    ('static int cmMapRoute(PCM_NHI nhi)\n{\n    PVOID window;\n\n' + cm_map +
     '    return 1;\n}\n').replace('\n', '\r\n').encode('ascii'))

# Read the live controller door's early completion before the IOCTL handlers.
hcd_door = (root / 'src/wdm/rdcu_hcd_door.c').read_text(encoding='ascii')
gate = between(function(hcd_door, 'HcdDoorControllerIoctl'),
               '    if (buf == NULL &&', '    switch (')
hcd_routes = [re.search(r'^#define HCD_IOCTL_HCD_DRIVERKEY .*$', hcd_door, re.M)[0],
              function(hcd_door, 'hcdDoorStartRefuses'),
              'static NTSTATUS hcd_start_gate(PHCD_CONTROLLER hc, PIRP irp, '
              'PIO_STACK_LOCATION stack, void *buf, ULONG inLen, ULONG outLen)\n'
              '{\n' + gate + '    return STATUS_SUCCESS;\n}']
(stage / 'hcd_start_gate.h').write_bytes(
    ('\n\n'.join(hcd_routes) + '\n').replace('\n', '\r\n').encode('ascii'))


# Exercise the NDIS 5 worker and data upcall routing with a mock NDIS.
ndis5 = root / 'src/wdm/net/ndis5'
n5data = (ndis5 / 'rdcu_n5_data.c').read_text(encoding='ascii')
n5main = (ndis5 / 'rdcu_n5_main.c').read_text(encoding='ascii')
n5_upcalls = [function(n5data, name) for name in (
    'netSendUp', 'netIndicateUp', 'netUpLink', 'netUpSet',
    'netUpKick', 'NetUpMedia', 'NetUpPowerDone', 'netUpRx', 'netUpDone',
    'netUpReset', 'netUpcalls', 'netUpWait', 'netUpQuiesce',
    'NetUpSleep', 'NetUpQuiet', 'NetUpWake', 'NetUpStop', 'netSendDone', 'netTxEnd',
    'netResetDone', 'NetCbReceive', 'NetCbLinkChange')]
n5_upcalls += [function(n5main, name) for name in (
    'netRetryReady', 'netTakeWork', 'netRetryOpen', 'netPowerOpen', 'netWorker')]
(stage / 'n5_upcalls.inc').write_bytes(
    ('\n\n'.join(n5_upcalls) + '\n').replace('\n', '\r\n').encode('ascii'))

# The startup tests use the real CM open/close glue and frame assembly.
n5cm = (ndis5 / 'rdcu_n5_cm.c').read_text(encoding='ascii')
n5_open = [function(n5cm, name) for name in ('NetCmOpen', 'NetCmClose', 'NetCmLog')]
n5_open += ['#if NET_DIAG']
n5_open += [function(n5data, name) for name in (
    'netDgBad', 'netDgTick', 'netDgUpcall', 'netDgRxState')]
n5_open += ['#endif']
n5_open += [function(n5data, name) for name in (
    'NetCopy', 'netIndicateUp', 'netRxTake', 'netRxGive', 'netIndicate',
    'NetReturnPacket', 'netDeliver', 'netUpSet', 'netUpKick', 'NetUpMedia',
    'NetUpPowerDone', 'netUpRx', 'netUpcalls', 'NetCbReceive', 'NetCbLinkChange')]
n5_open += [function(n5main, name) for name in (
    'netOpenInitial', 'netRetryReady', 'netTakeWork', 'netRetryOpen',
    'netPowerOpen', 'netStopWorker', 'netHalt')]
# Compile netInitialize's registration decisions with the host's VMM stubs.
n5_init = function(n5main, 'netInitialize')
n5_modes = between(n5_init, '    ULONG attributes =', '    netEarlyTrace("net.init.enter"')
n5_modes += between(n5_init, '#if defined(_M_IX86)\n    vmmVersion =',
                    '    NdisMSetAttributesEx(')
n5_open += ['static void testInitializeModes(PNET_ADAPTER a)\n{\n' + n5_modes + '}']
# Where Initialize puts in and the free takes out first edition's PnP handler.
n5_fepnp = [function(n5main, 'netFreeAdapter'),
            'static void testInitializeObjects(PNET_ADAPTER a, PDEVICE_OBJECT fdo,\n'
            '                                  PDEVICE_OBJECT lower, ULONG vmmVersion,\n'
            '                                  RDCU_N5_VERSION version)\n{\n'
            '    int serial = RdcuPlatIs98Fe(version.Major, version.Minor,\n'
            '                                version.Build, vmmVersion);\n\n' +
            between(n5_init, '    a->Lower = lower;\n', '    status = NetCmAcquire(a);') + '}']
(stage / 'test_n5_fepnp.inc').write_bytes(
    ('\n\n'.join(n5_fepnp) + '\n').replace('\n', '\r\n').encode('ascii'))
(stage / 'test_n5_open.inc').write_bytes(
    ('\n\n'.join(n5_open) + '\n').replace('\n', '\r\n').encode('ascii'))


# A device reset's restore with the alternate's select and the pipes' open.
(stage / 'ehci_usbdi_reset.h').write_bytes((
    '\n\n'.join(function(usbdi, name) for name in (
        'PipeClose', 'SelectAlt', 'PipeOpenAgain', 'PipeReopen',
        'RdcuSvcDevResetRestore')) +
    '\n').replace('\n', '\r\n').encode('ascii'))


# rdcuxhci.sys: a port reset's restore, with the core's own fence at a pipe's
# open and its submit's test of it, and a copy that leaves the fence set.
xhci_cfg = (root / 'src/wdm/rdcu_hcd_cfg.c').read_text(encoding='ascii')
adapt_dev = (core / 'src/xhci/xhci_adapt_dev.c').read_text(encoding='ascii')
adapt = (core / 'src/xhci/xhci_adapt.c').read_text(encoding='ascii')
restore = function(xhci_cfg, 'HcdCfgResetRestore')
unfence = '        ((PHCD_PIPE_HOST)(PVOID)handle)->Fenced = 0;\n'
if restore.count(unfence) != 1:
    raise ValueError('the restore does not lift the fence once')
altered = restore.replace(unfence, '').replace('HcdCfgResetRestore',
                                               'AlteredResetRestore')
fence, refuse = (re.findall(pattern, text, re.M) for pattern, text in (
    (r'^    ph->Fenced = \(rec->Streams != NULL\)[^;]*;', adapt_dev),
    (r'^    \} else if \((ph->Fenced != 0 [^{]*)\) \{$', adapt)))
if len(fence) != 1 or len(refuse) != 1:
    raise ValueError('the core\'s fence of a pipe with streams')
(stage / 'xhci_cfg_reset.h').write_bytes((
    '\n\n'.join((
        'static void core_fence(PHCD_PIPE rec, PHCD_PIPE_HOST ph)\n{\n' +
        fence[0] + '\n}',
        'static int core_refuses(PHCD_PIPE p, PHCD_PIPE_HOST ph)\n{\n'
        '    return ' + refuse[0] + ';\n}',
        restore, altered)) + '\n').replace('\n', '\r\n').encode('ascii'))
