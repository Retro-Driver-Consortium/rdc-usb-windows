"""Plan or run an X28 pair leg and judge its captured evidence."""
import argparse
import json
from pathlib import Path
import subprocess

import far_linux
import near_leg

from xd_eval import NEAR_UUID

QEMU = 'E:/rdc-usb-vm/x98simg4/qemu/qemu-system-x86_64.exe'
LEGS = {
    'X28.3v1': ('rediscover-v1',),
    'X28.3v2': ('rediscover-v2',),
    'X28.4': ('uuid-cached', 'uuid-cold'),
    'X28.5': ('rediscover-v2',),
    'X28.6': ('teardown',),
    'X28.1': ('drops',),
    'X28.2': ('login-id',),
}
REPLUG = {'rediscover-v1', 'rediscover-v2', 'uuid-cached', 'teardown'}
DROP = 'pdf=icm-event code=6 nth=1 '
REPEAT_DROP = DROP + 'repeat=on act=drop'
NET_PDF7 = 'pdf=xdomain-resp dw=3:0x9e588f79 '
RULES = {
    # Installing the rule after the baseline starts a new match count.
    # Its first match is the second announcement targeted by X28.3v1.
    'rediscover-v1': DROP + 'act=drop',
    'rediscover-v2': REPEAT_DROP,
    'uuid-cached': REPEAT_DROP,
    'uuid-cold': REPEAT_DROP,
    # Linux uses PDF 7 for USB4NET Login requests too. Keep three dwords so
    # a valid route reaches the XDomain decoder, which requires eight.
    'drops': ';'.join(NET_PDF7 + action for action in (
        'nth=1 act=poke=1:2',
        'nth=2 act=poke=3:0',
        'nth=3 repeat=on act=trunc=16',
    )),
    # The fresh driver's retry IDs start low and increase by small steps.
    'login-id': 'pdf=xdomain-resp dw=15:1 nth=1 act=poke=16:0x7abcdef1',
}


def firmware(case):
    return {'x-xd-fw-link': case not in ('uuid-cached', 'uuid-cold'),
            'x-xd-fw-hold': case == 'teardown'}


def launch_args(a, folder, case, far):
    qmp = a.port + (1 if far else 3)
    args = [str(a.qemu), '-L', str(a.bios), '-accel', 'whpx', '-smp', '2',
            '-m', '1024', '-nic', 'none', '-monitor', 'none',
            '-qmp', f'tcp:127.0.0.1:{qmp},server=on,wait=off']
    if far:
        args += far_linux.guest_args(a)
        endpoint = 'server=on,wait=off'
    else:
        host = ('usb4-host,id=u4,bus=tbd0,addr=0.0,tunnel-port=tp0,'
                'profile=tb3-alpine-ridge,xhci=tbxhci,uuid=' + NEAR_UUID)
        for prop, enabled in firmware(case).items():
            host += ',' + prop + ('=on' if enabled else '=off')
        args += near_leg.guest_args(a, folder, host)
        endpoint = 'reconnect-ms=1000'
    plugged = 'off' if case == 'uuid-cold' else 'on'
    args += ['-chardev', f'socket,id=xdc,host=127.0.0.1,port={a.port},{endpoint}',
             '-device', f'usb4-xdomain,id=xd0,host=u4,port=1,chardev=xdc,plugged={plugged}']
    for event in ('usb4_xd_*', 'usb4_ctl_*', 'usb4_host_data*', 'usb4_host_e2e',
                  'usb4_hotplug*', 'usb4_icm_*', 'usb4_fault_*'):
        args += ['-trace', event]
    return args + ['-D', str(folder / ('far-trace.log' if far else 'near-trace.log'))]


def qom_set(path, prop, value):
    return {'execute': 'qom-set',
            'arguments': {'path': path, 'property': prop, 'value': value}}


def print_plan(a, folder, case):
    print(f'{a.leg} {case}')
    for far in (True, False):
        side = 'far' if far else 'near'
        print(f'{side} ' + subprocess.list2cmdline(launch_args(a, folder, case, far)))

    # The plan shows commands that change state. Readback happens live.
    rule = RULES.get(case)
    if rule is not None and case not in REPLUG:
        print('near before cont ' + json.dumps(qom_set(near_leg.HOST, 'x-reply-faults', rule)))
    print('near start ' + json.dumps({'execute': 'cont'}))
    if case == 'uuid-cold':
        print('far plug after XP readiness ' + json.dumps(qom_set(near_leg.CABLE, 'plugged', True)))
    if case in REPLUG:
        if rule is not None:
            print('near after clean baseline ' + json.dumps(qom_set(near_leg.HOST, 'x-reply-faults', rule)))
        print('far unplug after clean baseline ' + json.dumps(qom_set(near_leg.CABLE, 'plugged', False)))
        print('far replug after unplug interval ' + json.dumps(qom_set(near_leg.CABLE, 'plugged', True)))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('leg', choices=LEGS)
    parser.add_argument('--qemu', type=Path, default=Path(QEMU))
    parser.add_argument('--bios', type=Path, required=True, help='QEMU pc-bios directory')
    parser.add_argument('--near-disk', type=Path, required=True, help='base XP SP3 x86 disk')
    parser.add_argument('--near-package', type=Path, required=True,
                        help='directory of QEMU-flavour XP drivers')
    parser.add_argument('--near-tool', type=Path,
                        help='current x86 RDCUDEV.EXE (default: under --near-package)')
    parser.add_argument('--near-format', choices=('qcow2', 'raw'), default='qcow2')
    parser.add_argument('--alpine-iso', type=Path, required=True,
                        help='Alpine standard ISO, kept attached for its modloop modules')
    parser.add_argument('--alpine-kernel', type=Path, required=True,
                        help='boot/vmlinuz-lts extracted from --alpine-iso')
    parser.add_argument('--alpine-initrd', type=Path, required=True,
                        help='boot/initramfs-lts extracted from --alpine-iso')
    parser.add_argument('--out', type=Path, required=True, help='base path for planned log files')
    parser.add_argument('--port', type=int, default=47390, help='first of four consecutive TCP ports')
    parser.add_argument('--display', choices=('sdl', 'none'), default='sdl')
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument('--live', action='store_true', help='start both WHPX guests')
    mode.add_argument('--dry-run', action='store_true',
                        help='print the plan without starting QEMU or opening sockets')
    parser.add_argument('--layout', choices=('qwerty', 'dvorak'), default='qwerty')
    a = parser.parse_args(argv)
    if a.near_tool is None:
        a.near_tool = a.near_package / near_leg.DEVICE_TOOL
    if not 1024 <= a.port <= 65532:
        parser.error('--port must be between 1024 and 65532')
    if a.live:
        from live_pair import run_leg
        return run_leg(a, LEGS[a.leg], launch_args, firmware, RULES, REPLUG)
    for case in LEGS[a.leg]:
        print_plan(a, a.out / case, case)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
