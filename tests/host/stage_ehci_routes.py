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
(stage / 'inst_usage.h').write_bytes((function(engine, 'inst_eng_usage') + '\n')
                                     .replace('\n', '\r\n').encode('ascii'))
source = [re.search(r'^#define INST_UAS_LOGON_CHECK[^\n]*', engine, re.M).group()]
source += [function(engine, name) for name in (
    'usb_apply', 'inst_eng_usb_choose', 'ehci_in', 'flat_inf_in_plan',
    'stage_plan',
    'confirm_words', 'nothing_pending', 'run_install_nt', 'copy_plan_9x',
    'sys_9x_uas_wait', 'sys_9x_uas_preflight', 'stale_usb_repair_skipped',
    'uas_boot_logon_enabled', 'run_install_9x',
    'inst_eng_confirm_text', 'inst_eng_summary_head')]
source += [function(read('rdcu_inst_stk'), 'inst_stk_ehci_in')]
source += [function(read('rdcu_inst_core'), name) for name in (
    'inst_confirm_text', 'inst_summary_head')]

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
start = body.rindex('    for (i = 0; i < NTW_DEFS;', 0, body.index('if (!net_read('))
end = body.index('    if (!net_read(', start)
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
source.append('static void install_w95(void)\n{\n'
              '    int i, failed = 0;\n    char dir[40], to[40];\n' +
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

# Compile the actual PCI write service against the suite's WDM fixtures.
pci = (root / 'src/wdm/ehci/rdcu_ehci_os.c').read_text(encoding='ascii')
request = re.search(r'(?ms)^#define EHCI_PCI_WAIT_MS .*?^} EHCI_PCI_WRITE;', pci).group()
writes = [request] + [function(pci, name) for name in (
    'PciWriteRelease', 'PciWriteDone', 'PciWriteWait', 'PciWrite9x',
    'PciWrite', 'RdcuSvcPciWrite', 'RdcuEhciCfgWrite', 'BusMasterRead',
    'RdcuSvcBusMasterOff')]
(stage / 'ehci_pci_write.h').write_bytes(
    ('\n\n'.join(writes) + '\n').replace('\n', '\r\n').encode('ascii'))

# Compile the real scope gates with synthetic Windows APIs. Stop at the
# next operation that could use the package or the local Windows system.
def between(body, first, last):
    start = body.index(first)
    return body[start:body.index(last, start)]


begin_body = function(engine, 'inst_eng_begin')
early = between(begin_body, '    osRead =', '    if ((!opts.List')
begin = between(begin_body, '    osKind =', '    /* Design record 32 sections 8')
boot = between(function(engine, 'inst_eng_boot_run'), '#ifdef RDCU_SCOPE_98UP', '#else')
setup = between(function(read('rdcu_setup'), 'WinMain'),
                '    {\n        OSVERSIONINFOA version;', '#ifdef RDCU_SCOPE_98UP\n    tail')
script = between(function(read('rdcuscr'), 'main'),
                 '#ifdef RDCU_SCOPE_98UP', '    r = inst_una_wow64_start')
console_source = read('rdcuinst')
console = between(function(console_source, 'main'),
                  '#ifdef RDCU_SCOPE_98UP', '    /* INSTALL.BAT')
wizard = between(function(read('rdcuwiz'), 'WinMain'),
                 '    asked =', '    InitializeCriticalSection(&textLock);')
routes = ['#include "../installer/rdcu_inst_os.h"']
routes += [function(engine, name) for name in (
    'inst_eng_os_read', 'inst_eng_scope_refusal', 'inst_eng_wpa_plan',
    'boot_nt4_inventory', 'inst_eng_parse', 'inst_eng_usage')]
routes += [
    'static int engine_begin(void)\n{\n    PFN_ISWOW64 isWow64;\n    BOOL wow = FALSE;\n    int osRead;\n' +
    early + '    writes++;\n' + begin + '    return CONTINUE;\n}',
    'static int engine_boot(void)\n{\n' + boot + '#endif\n}',
    'static int setup_begin(void)\n{\n' + setup + '    return CONTINUE;\n}',
    function(console_source, 'launched_by_explorer'),
    function(console_source, 'pause_on_refusal'),
    'static int console_begin(int argc, char **argv)\n{\n' + console +
    '    return CONTINUE;\n}',
    'static int script_begin(void)\n{\n' + script + '    return CONTINUE;\n}',
    'static int wizard_begin(void)\n{\n    int asked, stripped;\n' + wizard +
    '    (void)stripped;\n    return CONTINUE;\n}']
(stage / 'installer_scope_routes.h').write_bytes(('\n\n'.join(routes) + '\n')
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
    'usb_set_buf', 'usb_set', 'usb_call_available', 'usb_facts', 'usb_after',
    'usb_revalidate', 'usb_run', 'usb_eject_thread', 'usb_eject_answer', 'usb_eject_collect',
    'usb_eject_start', 'usb_eject_window_closed', 'usb_eject_ui', 'ej_unit',
    'quit_all', 'tray_eject_exit_blocks')]
(stage / 'tree_eject_routes.h').write_bytes(
    ('\n\n'.join(job) + '\n').replace('\n', '\r\n').encode('ascii'))
