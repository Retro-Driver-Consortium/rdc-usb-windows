"""Older-system RDC UHCI/OHCI enumeration controls; no class-work claims."""
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

import argparse
import copy
import json
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'winwdm-usbd'))
import run_oldinf as old
import oldinf as O


def spec(kind, stage):
    if kind == 'mixed':
        controllers = ('piix3', 'ohci', 'uhci1', 'uhci2', 'uhci3', 'ehci')
        devices = [O.LEGS['uhci']['devices'][0], O.LEGS['ohci']['devices'][0].replace('addr=0x5', 'addr=0x6')]
        devices += O.ICH9_DEVICES
        return dict(devices=devices, ctl=list(controllers), behind={},
                    inf='rdcuehcw.inf', service='rdcuehci')
    data = copy.deepcopy(O.LEGS[kind])
    data.pop('outpackets', None)
    data['devices'] = [v for v in data['devices'] if not v.startswith(('usb-', '-drive:'))]
    bus = {'uhci': 'uh.0', 'ohci': 'oh.0', 'ich9': 'xh.0'}[kind]
    common = ',bus=' + bus
    if stage == 'hub':
        data['devices'] += ['usb-hub,id=h' + common + ',port=1',
                            'usb-kbd,id=fsk' + common + ',port=1.1,usb_version=1,display=rdvga',
                            'usb-mouse,id=lsm' + common + ',port=1.2,usb_version=1,x-low-speed=on']
    else:
        dev = ('usb-kbd,id=fsk' + common + ',port=1,usb_version=1,display=rdvga' if stage == 'rootfs' else
               'usb-mouse,id=lsm' + common + ',port=1,usb_version=1,x-low-speed=on')
        data['devices'] += [dev]
    # ICH9 routes port 1 to its first real UHCI companion.
    target = {'uhci': 'piix3', 'ohci': 'ohci', 'ich9': 'uhci1'}[kind]
    data['behind'] = {target: ['FS hub', 'FS keyboard', 'LS mouse'] if stage == 'hub' else [stage]}
    return data


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--system', choices=('nt40', 'osr2'), required=True)
    ap.add_argument('--controller', choices=('uhci', 'ich9', 'ohci', 'mixed'), required=True)
    for field in ('base', 'pkg', 'run', 'qemu'):
        ap.add_argument('--' + field, required=True)
    ap.add_argument('--boot')
    ap.add_argument('--port', type=int, required=True)
    a = ap.parse_args()
    if a.system == 'osr2' and (a.controller == 'mixed' or not a.boot):
        ap.error('Windows 95 needs --boot; mixed naming control is NT 4.0 only')
    needed = [a.base, a.qemu]
    if a.boot:
        needed.append(a.boot)
    if any(not os.path.isfile(p) for p in needed):
        print('NOT READ: old-system base, model binary or hosted-driver package missing')
        return 4
    driver_inf = 'rdcuehcw.inf'
    try:
        inf, name, image, hashes = old.package(a.pkg, driver_inf, w95=a.system == 'osr2')
    except SystemExit as e:
        print('NOT READ: hosted-driver package: %s' % e)
        return 4
    if a.system == 'osr2' and not os.environ.get('X98I_W95_KEYS'):
        print('NOT READ: Windows 95 wizard key sequence missing')
        return 4
    if os.path.exists(a.run):
        ap.error('run folder exists')
    os.makedirs(a.run)
    stages = ('names',) if a.controller == 'mixed' else ('rootfs', 'rootls', 'hub')
    items = []
    for stage in stages:
        key = 'x98os-' + stage
        O.LEGS[key] = spec(a.controller, stage)
        args = argparse.Namespace(**vars(a))
        args.run = os.path.join(a.run, stage)
        args.leg, args.inf, args.hash_base = key, driver_inf, False
        args.name, args.image = name, image
        args.timeout, args.seconds, args.collect, args.shot = 900, 900, 600, 30
        # The established wizard cadence, with path typed as separate keys,
        # is supplied by the operator's portable environment when required.
        args.keys = os.environ.get('X98I_W95_KEYS', '')
        os.makedirs(args.run)
        try:
            rc = old.OldNtRun(args).go() if a.system == 'nt40' else old.w95_go(args)
            old.finish('nt' if a.system == 'nt40' else 'w95', args, rc, hashes, inf)
            with open(os.path.join(args.run, 'result.json')) as f:
                result = json.load(f)
            items.append(dict(stage=stage, harness_exit=rc, result=result))
        except Exception as exc:
            items.append(dict(stage=stage, error=str(exc)))
    result = dict(emulator=True, controller=a.controller, system=a.system, controls=items,
                  verdict='NOT READ', gaps=[
                      'Full/Low-Speed root and FS-hub enumeration controls only: this rig does not install or probe HID classes',
                      'HOSTCTL restart/eject is not operating-system disable/enable',
                      'Mixed controller start control does not open and compare USB Tree HCD names'])
    with open(os.path.join(a.run, 'x98os-check.json'), 'w') as f:
        json.dump(result, f, indent=2)
    print(json.dumps(result, indent=2))
    # Enumeration success must not close the original functional exits.
    return 4


if __name__ == '__main__':
    sys.exit(main())
