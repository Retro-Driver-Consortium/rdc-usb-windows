"""Controller-model stimuli and independently retained model evidence."""
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

import re


def controller(name):
    common = 'qemu-xhci,id=xh,p2=4,p3=4'
    if name == 'x11psi':
        # Issue 11 and test_replay_e460: PSIC excludes the later ID 4.
        return common + (',x-usb3-psi=0x04E00121+0x09C00122+0x13800123'
                         ',x-psi-check=off,x-port-speed=1:4')
    if name.startswith('x12pirq'):
        return common + (',addr=14.0,msi=off,msix=off,x-pci-vendor-id=0x8086'
                         ',x-pci-device-id=0x9cb1,x-pci-subsystem-vendor-id=0x1028'
                         ',x-pci-subsystem-id=0x062d,x-pci-revision=3')
    if name == 'x13vl805':
        # Issue 13 and test_replay_vl805: USB2 root link lists HS only.
        return common + (',x-usb2-psi=0x01E00023,x-psi-check=off'
                         ',x-pci-vendor-id=0x1106,x-pci-device-id=0x3483')
    if name == 'x14uac':
        # hcd-xhci.c HCCPARAMS: bit 11 (CFC) is zero, no switch needed.
        return common
    raise ValueError('unknown model leg')


def extra(name):
    if name.startswith('x12pirq'):
        return ['-global', 'ICH9-LPC.x-d20ir=on',
                '-global', 'ICH9-LPC.x-d20ir-reset=0x3210',
                '-global', 'ICH9-LPC.x-pci-device-id=0x9cc3',
                '-global', 'ICH9-LPC.x-pci-ids-at-reset=off']
    return []


def audio_stats(text):
    return [dict(rate=int(r), frames=int(f), bad=int(b), fb=int(n))
            for r, f, b, n in re.findall(
                r'uac: stats out_alt=\d+ rate=(\d+) pkts=\d+ frames=(\d+) '
                r'pkt=\d+\.\.\d+ bad=(\d+).*? fb=(\d+) ', text)]


def evidence(name, rec, logs):
    bad, missing = [], []
    model = rec.get('model', {})
    if rec.get('flavour') != 'release':
        bad.append('model leg requires release flavour')
    if model.get('controller') != controller(name):
        missing.append('exact model properties')
    if model.get('extra') != extra(name):
        missing.append('exact chipset properties')
    end = model.get('end', {})
    if not end or not model.get('begin'):
        missing.append('model evidence bracketed by guest markers')
    if name == 'x11psi':
        # QMP's observed link speed plus guest storage and snapshot evidence;
        # this does not substitute for the driver's own decoded rate report.
        if not re.search(r'Speed 5000 Mb/s[^\r\n]*Product QEMU USB MSD, ID: e0stick', end.get('usb', '')):
            missing.append('observed SuperSpeed storage link')
    if name == 'x11psi' and not re.search(r'root port 1, route 0x00000, slot context speed 4', end.get('trace', '')):
        missing.append('controller observed Slot Context speed ID 4')
    if name.startswith('x12pirq'):
        count = end.get('d20ir_writes')
        if count is None:
            missing.append('QMP ICH9-LPC x-d20ir-writes')
        elif (name == 'x12pirq' and count <= 0) or (name.endswith('off') and count != 0):
            bad.append('unexpected D20IR write count')
        if name.endswith('off'):
            report = logs.get('report-' + name + '-plugged', '')
            if 'automatic: the line interrupt went dead; moved to polling at run time' not in report:
                missing.append('release snapshot automatic dead-line polling transition')
    if name == 'x13vl805':
        usb = end.get('usb', '')
        if not re.search(r'Speed 12 Mb/s[^\r\n]*Product QEMU USB Keyboard, ID: e0hkbd', usb):
            missing.append('Full-Speed keyboard link')
        if not re.search(r'Speed 1.5 Mb/s[^\r\n]*Product QEMU USB Mouse, ID: e0hmouse', usb):
            missing.append('Low-Speed mouse link')
    if name == 'x13vl805':
        for speed in (1, 2):
            if not re.search(r'route 0x0*[1-9a-f][0-9a-f]*, slot context speed %d' % speed, end.get('trace', '')):
                missing.append('hub-child Slot Context speed ID %d' % speed)
    if name == 'x14uac':
        caps = re.findall(r'usb_xhci_cap_read off 0x0010, ret 0x([0-9a-fA-F]+)', end.get('trace', ''))
        if not caps:
            missing.append('controller HCCPARAMS1 CFC reading')
        elif any(int(v, 16) & 0x800 for v in caps):
            bad.append('CFC is advertised; issue 14 trigger absent')
        start, end = model.get('audio_begin', {}), model.get('audio_end', {})
        stats = audio_stats(end.get('stderr', ''))
        before = audio_stats(start.get('stderr', ''))
        if not stats or not start or not end:
            missing.append('bracketed UAC model counters')
        else:
            first = before[-1] if before else dict(frames=0, fb=0, bad=0)
            last = stats[-1]
            if end['time'] - start['time'] < 59:
                bad.append('playback shorter than sixty-second procedure')
            if last['frames'] - first['frames'] < 59 * last['rate'] or last['fb'] <= first['fb']:
                bad.append('insufficient audio frames or feedback reads')
            if last['bad'] != first['bad']:
                bad.append('malformed audio packets')
        service = logs.get('x14uac-usbaudio', '')
        if not re.search(r'STATE\s*:\s*4\s+RUNNING', service):
            missing.append('inbox usbaudio running')
    return bad, missing
