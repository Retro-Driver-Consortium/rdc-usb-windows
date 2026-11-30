"""OS-side issue procedures and stock QEMU controller sets (record 0078)."""
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

SYSTEMS = ('98se', 'me', '2000', 'xp', '7')
SETS = ('xhci', 'ehci', 'uhci', 'ohci')
UASP = ('x50uasp',)
MODELS = ('x11psi', 'x12pirq', 'x12pirqoff', 'x13vl805', 'x14uac')
ISSUES = {
    '98se': ('x05idle', 'x06fs', 'x09reen'),
    'me': ('x09reen',),
    '2000': ('x06fs',),
    'xp': ('x04xp', 'x05idle'),
    '7': ('x05idle', 'x07ena'),
}
PCI = {
    'xhci': r'PCI\VEN_1B36&DEV_000D',
    'ehci': r'PCI\VEN_8086&DEV_293A',
    'u0': r'PCI\VEN_8086&DEV_2934',
    'u1': r'PCI\VEN_8086&DEV_2935',
    'u2': r'PCI\VEN_8086&DEV_2936',
    'uhci': r'PCI\VEN_8086&DEV_7020',
    'ohci': r'PCI\VEN_106B&DEV_003F',
}


def standalone_ehci(system, kind):
    return system in ('98se', 'me') and kind == 'ehci'


def xp_pirq(system, kind):
    return system == 'xp' and kind in ('x12pirq', 'x12pirqoff')


def skips(system, kind):
    if standalone_ehci(system, kind):
        return {'x06fs': "NOT READ by design: FS/LS require a companion; Windows' "
                "own driver is read by the UHCI job"}
    return {}


def controllers(kind, system=None):
    if standalone_ehci(system, kind):
        return ('ehci',)
    if kind in MODELS + UASP:
        return ('xhci',)
    if kind == 'mixed':
        return ('xhci', 'ehci', 'u0', 'u1', 'u2', 'ohci')
    if kind == 'ehci':
        return ('ehci', 'u0', 'u1', 'u2')
    if kind not in SETS:
        raise ValueError('unknown controller set')
    return (kind,)


def binding(system, controller, ehci_driver=None):
    if controller == 'xhci':
        return 'rdcuxhci'
    if controller == 'ehci':
        if system in ('98se', 'me'):
            return 'rdcuehci'
        return ehci_driver or ('usbehci' if system == '7' else 'rdcuehci')
    if controller == 'ohci':
        return 'openhci' if system in ('98se', 'me', '2000') else 'usbohci'
    return 'uhcd' if system in ('98se', 'me', '2000') else 'usbuhci'


def plan(system, kind):
    if kind == 'x50uasp':
        if system != '764':
            raise ValueError('x50uasp requires Windows 7 x64')
        return (kind,)
    if kind in MODELS + UASP:
        allowed = ('xp', '98se') if kind in ('x11psi', 'x13vl805') else (('7',) if kind == 'x14uac' else ('xp', '764'))
        if system not in allowed:
            raise ValueError('unsupported model/system combination')
        return (kind,)
    if system not in SYSTEMS or (kind == 'mixed' and system != '2000'):
        raise ValueError('unsupported system/controller combination')
    controllers(kind)
    return ('x20hcd',) if kind == 'mixed' else tuple(n for n in ISSUES[system] if n not in skips(system, kind))


def stages(name):
    return {
        'x50uasp': ('cold',),
        'x11psi': ('plugged',),
        'x12pirq': ('plugged',),
        'x12pirqoff': ('plugged',),
        'x13vl805': ('hub',),
        'x14uac': ('playing',),
        'x04xp': ('first', 'replug'),
        'x05idle': ('idle', 'plugged'),
        'x06fs': ('root', 'hub', 'nested'),
        'x07ena': ('before', 'disabled', 'after'),
        'x09reen': ('before', 'disabled', 'after'),
        'x20hcd': ('before', 'disabled', 'restarted', 'after'),
    }[name]


def controller_args(kind, system=None):
    if standalone_ehci(system, kind):
        return ['usb-ehci,id=xh,addr=05']
    if kind in MODELS + UASP:
        import models
        return ['qemu-xhci,id=xh,p2=4,p3=4'] if kind == 'x50uasp' else [models.controller(kind)]
    out = []
    if kind in ('xhci', 'mixed'):
        out += ['qemu-xhci,id=xh,p2=8,p3=0']
    if kind in ('ehci', 'mixed'):
        eid = 'eh' if kind == 'mixed' else 'xh'
        # The PCI functions share one slot; firstport routes the six
        # connectors between the EHCI and its three real companions.
        out += ['ich9-usb-ehci1,id=%s,addr=05.7' % eid]
        for n in range(3):
            out += ['ich9-usb-uhci%d,id=uc%d,addr=05.%d,masterbus=%s.0,firstport=%d%s'
                    % (n + 1, n, n, eid, n * 2, ',multifunction=on' if n == 0 else '')]
    if kind == 'uhci':
        out += ['piix3-usb-uhci,id=xh,addr=05']
    if kind in ('ohci', 'mixed'):
        out += ['pci-ohci,id=%s,addr=06' % ('oh' if kind == 'mixed' else 'xh')]
    return out


def device(name, kind, leg, system=None):
    bus = 'xh.0'
    port = {'kbd': '1', 'mouse': '2', 'stick': '2', 'audio': '1',
            'hub': '1', 'hkbd': '1.1', 'hmouse': '1.2',
            'nhub': '1.3', 'nkbd': '1.3.1', 'nmouse': '1.3.2'}[name]
    if leg in ('x12pirq', 'x12pirqoff') and name == 'mouse':
        port = '3'
    if leg == 'x07ena':
        port = {'kbd': '1', 'stick': '2', 'audio': '3', 'hub': '1'}.get(name, port)
        if kind == 'uhci' and name != 'hub':
            port = '1.' + port
    drv = {'kbd': 'usb-kbd', 'hkbd': 'usb-kbd', 'mouse': 'usb-mouse',
           'hmouse': 'usb-mouse', 'stick': 'usb-storage', 'audio': 'usb-audio',
           'hub': 'usb-hub', 'nhub': 'usb-hub', 'nkbd': 'usb-kbd', 'nmouse': 'usb-mouse'}[name]
    args = dict(driver=drv, id='e0' + name, bus=bus, port=port)
    if 'kbd' in name:
        args['display'] = 'e0vga'
    if leg in ('x06fs', 'x13vl805') and name in ('kbd', 'hkbd', 'hmouse', 'nkbd', 'nmouse'):
        args['usb_version'] = 1
    if name == 'stick':
        args.update(drive='e0stk', removable=True, serial='X98OSTICK01')
    if name == 'audio':
        args['audiodev'] = 'e0snd'
    if leg == 'x13vl805' and name == 'hub':
        args['tt'] = 'single'
    if leg == 'x13vl805' and name == 'hmouse':
        args.update(usb_version=1, **{'x-low-speed': True})
    if leg == 'x11psi' and name == 'stick':
        args['port'] = '1'
    if leg == 'x14uac' and name == 'audio':
        args = dict(driver='usb-uac', id='e0audio', bus=bus, port='1', uac=1,
                    hs=False, feedback=True, capture=False, debug=1, audiodev='e0snd')
    if standalone_ehci(system, kind) and drv in ('usb-kbd', 'usb-mouse'):
        args['usb_version'] = 2
    return args


def pci(controller, kind, system=None):
    if controller == 'ehci' and standalone_ehci(system, kind):
        return r'PCI\VEN_8086&DEV_24CD'
    if controller == 'xhci' and kind in ('x12pirq', 'x12pirqoff'):
        return r'PCI\VEN_8086&DEV_9CB1'
    if controller == 'xhci' and kind == 'x13vl805':
        return r'PCI\VEN_1106&DEV_3483'
    return PCI[controller]
