"""Read USBDRV installer choices in a guestq-owned QEMU overlay."""

import argparse
import json
import os
from pathlib import Path, PurePosixPath, PureWindowsPath
import re
import shutil
import subprocess
import sys
import time
import zipfile

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE / 'rig'), str(HERE / 'rig' / 'settle-flap')]
import run_e0 as e0
from run_settle import SETUP_OFF_ERROR, Wizard98, exit_code

q = e0.q
TARGET = r'C:\USBTEST'
FAMILIES = {'98se': '98-me', 'me': '98-me', 'xp': 'nt-x86', '7x64': 'nt-x64'}
PROFILES = {'98se': '98se', 'xp': 'xp', '7x64': '764'}
e0.PROFILES['764'] = dict(e0.PROFILES['7'], name='Windows 7 x64')
LEGS = ('98se-one', '98se-default', '98se-all', 'xp-one',
        'xp-default', 'xp-all', '7x64-one')
STOCK_98 = '4fe54dfbb5df04cf8f3968e4a68a8279a503840b9df7f5c424ef1513d6e1c3c9'

# Class and Manufacturer rows from inst_fn_offer/inst_fn_for. The NT floppy
# is Basic and flat. UAC1 is observed separately as a negative control.
OFFERS = {
    '98se': {'rdcuflp9': ('floppy',), 'rdcuas': ('uas', 'rdcuas.sys', 'rdcuasio.inf', 'rdcuasio.pdr'),
             'rdcurtsm': ('storage', 'rdcumsc.sys'),
             'rdcuvdu': ('video', 'rdcuvdu.sys')},
    'xp': {'rdcucdc': ('cdc',), 'rdcurnds': ('network',),
           'rdcuas': ('uas', 'rdcuas.sys'),
           'rdcuvdu': ('video', 'rdcuvdu.sys')},
    '7x64': {'rdcucdc': ('cdc',), 'rdcurnds': ('network',),
             'rdcuas': ('uas', 'rdcuas.sys')},
}
ONE = {'98se': 'rdcuas', 'xp': 'rdcucdc', '7x64': 'rdcucdc'}
ME_ONLY = ('rdcuflpm.inf', 'rdcuprnm.inf', 'rdcuptpm.inf')


def text_file(path, lines):
    path.write_bytes(('\r\n'.join(lines) + '\r\n').encode('ascii'))


def package_tree(package, work):
    root = package
    if package.is_file():
        root = work / 'unpacked'
        with zipfile.ZipFile(package) as archive:
            seen = set()
            for item in archive.infolist():
                path = PurePosixPath(item.filename)
                name = str(path).casefold()
                if (path.is_absolute() or '..' in path.parts or '\\' in item.filename
                        or ':' in item.filename or name in seen):
                    raise ValueError('unsafe or duplicate archive path: ' + item.filename)
                seen.add(name)
            archive.extractall(root)
    if not (root / 'USBDRV').is_dir():
        roots = [p.parent for p in root.glob('*/USBDRV') if p.is_dir()]
        if len(roots) == 1:
            root = roots[0]
    if not (root / 'USBDRV').is_dir():
        raise ValueError('package root must contain USBDRV')
    return root


def inventory(root, guest):
    family = FAMILIES[guest]
    offers = {}
    rows = dict(OFFERS[guest])
    if guest == '98se':
        rows['rdcuuac1'] = ('test/uac1', 'rdcuuac1.sys', 'README.TXT')
    elif not (root / family / 'rdcuflpn.inf').is_file():
        raise ValueError('missing flat Basic NT floppy INF')
    for driver, (kind, *payload) in rows.items():
        folder = PurePosixPath('USBDRV', kind, family)
        inf = folder / (driver + '.inf')
        paths = [inf, *(folder / p for p in payload)]
        optional = ('rdcuview.exe',) if guest == '98se' and driver == 'rdcuvdu' else ()
        paths += [folder / name for name in optional if (root / folder / name).is_file()]
        for path in paths:
            if not (root / path).is_file():
                raise ValueError('missing expected release payload: ' + str(path))
        offers[driver] = paths
    names = {p.name for paths in offers.values() for p in paths}
    if guest == '98se':
        names.update(ME_ONLY)
        # Basic USB storage owns a separate, valid flat copy of this image.
        names.difference_update(('rdcumsc.sys', 'README.TXT'))
    if guest == 'xp':
        names.add('rdcucdcm.inf')  # Windows 2000 only
    flat = sorted(p.name for p in (root / family).iterdir()
                  if p.is_file() and p.name.casefold() in names)
    if guest != '98se':
        flat.extend(str(p.relative_to(root)) for p in (root / 'USBDRV').rglob('rdcuflpn.inf'))
    return offers, flat


def install_paths(guest, paths):
    if guest == '98se':
        return [PureWindowsPath(p) for p in paths]
    return [PureWindowsPath('CLASS', p.name) for p in paths]


def installer_switches(guest, mode, select_all):
    # As fdset, keep xHCI included and let the installer read a fresh overlay.
    args = ['/yes', '/nopause', '/notray', '/usb', '/to', TARGET, '/log', r'C:\E0\I.LOG']
    if mode == 'one':
        args += ['/uas'] if guest == '98se' else ['/nouas', '/drv:' + ONE[guest]]
    if mode == 'all':
        args.append(select_all)
    return args


def batch(guest, mode, wizard):
    old = guest in ('98se', 'me')
    lines = ['@echo off', 'set FD=%1']
    if old:
        lines += [r'for %%d in (D E F G H I J K L M) do if exist %%d:\WIN98\PRECOPY1.CAB echo E0 CD %%d>COM1']
    if guest == 'me':
        lines[-1] = lines[-1].replace('WIN98', 'WIN9X')
    if old or guest == 'xp':
        lines += ['echo E0 WANT quiet>COM1',
                  'choice /c:x /t:x,45 /n >NUL' if old else 'ping -n 46 127.0.0.1 >NUL']
    runner = r'cscript //nologo %FD%:\USBREAD.VBS '
    send = r'call %FD%:\E0SEND.BAT '
    if mode == 'default':
        lines += ['echo E0 WIZARD BEGIN>COM1',
                  rf'%FD%:\USBWIZ.EXE %FD%:\PKG\TOOLS\RDCUINST\{wizard} >C:\E0\WIZ.TXT',
                  send + r'wizard C:\E0\WIZ.TXT', 'echo E0 WIZARD END>COM1']
    lines += [runner + r'before %FD% >C:\E0\BEFORE.TXT',
              send + r'before C:\E0\BEFORE.TXT']
    if not old:
        lines += [runner + r'setupapi %FD% >C:\E0\SA0.TXT',
                  send + r'before-setupapi C:\E0\SA0.TXT']
    lines += [runner + r'install %FD% >C:\E0\I.OUT',
              *[f'if errorlevel {n} goto rc{n}' for n in (6, 5, 4, 3, 2, 1)],
              'goto rc0']
    # cmd.exe treats a digit adjacent to > as a redirection handle.
    for n in range(7):
        lines += [f':rc{n}', f'echo E0 EXIT install {n} >COM1', 'goto saved']
    lines += [':saved', send + r'install-log C:\E0\I.LOG',
              runner + r'after %FD% >C:\E0\AFTER.TXT',
              send + r'after C:\E0\AFTER.TXT']
    if not old:
        lines += [runner + r'setupapi %FD% >C:\E0\SA1.TXT',
                  send + r'after-setupapi C:\E0\SA1.TXT']
    lines += ['echo E0 USBREAD END>COM1', 'echo E0 POWEROFF>COM1',
              'rundll32.exe shell32.dll,SHExitWindowsEx 5' if old else 'shutdown -s -f -t 0']
    return lines


class GuiWizardError(RuntimeError):
    """The post-install hardware wizard could not be completed."""


class InstallPoweroffTimeout(RuntimeError):
    """The install boot requested poweroff and the process stayed alive."""


class GuiWizard98(Wizard98):
    """Walk stable, foreground hardware dialogs before GUI helper startup."""

    MAX_SECONDS = 240
    PNP_PROGRESS_SECONDS = 120
    MAX_ACTIONS = 24
    MAX_SAME_ACTIONS = 3
    # Title and controller-page pixel regions relative to the active title bar.
    # The intro is from tf4; shake3 recorded the staged INF and Finish pages.
    TITLE = ((1, 15, 3, 166), '5c3b7337369fb9854060ab81b3675ffc2330e38fa787753a8031bc5c9831b7bb')
    INTRO = ((59, 80, 154, 389), '5d0dae607b84b01b5c1c03de6ae324f2f2a3690972b9d8010a416125f816198d')
    CHOICE = ((23, 42, 148, 343), '4e3bab22680267a5b8acf6e64e2a6b2572cb235502a0a109d24398d829d36121')
    LOCATIONS = ((24, 61, 147, 426), 'f2d117aca9ed5584c5b506121c0e35015b1bb9b694ec1931ee41f8c28eddc380')
    INF = ((188, 207, 182, 335), '3f691c437fb405eb1c2c5ee9980795fc9874228580ead8b4ffec01831489fc2c')
    # tf5 search result: the recommendation, RDC device, and both radio states.
    UPDATED_MESSAGE = ((29, 56, 147, 426), '7ea49435c0fb66b5d3bcd02cbe8128717789f38e8c2741865f0e1e21c80cc01c')
    UPDATED_RECOMMENDED = ((128, 163, 142, 390), 'a7929e5810c8413348b7d452aec985b29581b96f89428ad41db1bac974c1004a')
    UPDATED_OTHER = ((190, 205, 142, 255), 'e6b727b1410af82b6dac2f401d9074e1cd3fe37b788161bdc473054da8642163')
    FINISH = ((96, 125, 147, 426), '265348a7da386271a84b40f1c9dd0a836d0060eff3ef65b67840eaa0bd481091')
    FINISH_DEVICE = ((31, 49, 190, 425), '315f004129ac95156878494e02c9dcf15d2efc448a6b8bfe7e07e086164a722b')
    NEXT_FOCUS = ((287, 304, 268, 338), '8aff7db1bb869122dbace39f1439ae85b817145b1d7a2b965db1e6a556854759')
    NEXT_DEFAULT = ((284, 306, 264, 339), 'd6a6ca202adea2f1c6963ef30509266f3b5dca26c0b886bccdd06872d4df14d4')
    FINISH_FOCUS = ((287, 304, 268, 338), '5fe690158df53ebe6c6ca55c36bd8f006726a1a4d16b47a054b3bb732060b7d3')
    # shake3 after device attachment. Match each device and its offered INF
    # in sequence, with the default search and all location boxes clear.
    LOCATIONS_DEFAULT = ((75, 190, 148, 164), '459fc99943cc63d35062192e0531916338e5b1442e89267b12323ce9c1dd76d1')
    HID_INTRO = ((23, 78, 147, 389), '58a2fe8d1c53d89c7be3f18315402c124547d3e987893357c3f517900c816434')
    HID_FOUND = ((23, 79, 146, 420), 'dbeb7be0e9caad390b9cad3f0aaf4c9470c7c058e8bb89ff6bcbf84abe4f259c')
    HID_INF = ((188, 207, 182, 349), 'bed2a828605f9e75907dd0c72e7b4e4703facfe1b4a2fab2defae4bc3bf378f5')
    HID_FINISH = ((31, 49, 190, 425), 'd08def7c80ef1c02c195d38581678271f6956d8942226de8ebf35d4f3821493f')
    UAS_INTRO = ((23, 78, 147, 389), '715381886d37bb3716fa6f594934df6db20e2dbd25991a45f940106580ff9841')
    UAS_FOUND = ((23, 79, 146, 420), '2e477a33a6dc791e8b5fc2801f2062cb8284635ca60d8df89f5ec1cdf5ec02a1')
    UAS_INF = (
        # shake3, tf10 clean C:\USBTEST, tf9/tf10c upgraded RDCUSB.
        ((188, 207, 182, 411), '4f50145f69fdd1ba4d2c650884b77364598e72f61273e97b1bb340a35f82f0fd'),
        ((188, 207, 182, 411), 'e4414fd8cc5bf0d51a35c6114f664882ae9abe0e5f104887e09e84def959f35b'),
        ((188, 207, 182, 411), '226d65a66f3a649f4f15e3114eeba23f82a0c5c16b972befec5cfc18417e98a1'),
    )
    UAS_FINISH = ((31, 49, 190, 425), '9fb03216363fed32a412377c1b5d3d9bfa19fa0cb68ec732233124138a6f956c')
    # The tf6 E welcome supplies the BOT device label. The tf8b ready page
    # confirms the label at its original offset, along with the INF and Next.
    BOT_INTRO = ((23, 78, 147, 389), '23a6444cbfa59c431433921ef6fc76e9df99a263b2708fecb32619e3775eda40')
    BOT_DEVICE = ((60, 76, 159, 389), 'dc5468788eabc2e7b8b74ba3872ef0f7d6523c9c4c50a3f42d55f2115c1e9ea7')
    BOT_READY = ((23, 43, 147, 420), '74489dc3334b93abbb6f0979d79885b0c9cb50656e191d4b88b2be505181a45e')
    BOT_INF = (
        # tf8b C:\WINDOWS\INF\RDCUMSC.INF and earlier renderings of the
        # Windows INF and DevicePath copies.
        ((188, 207, 182, 411), '8e94b9ace4a6a518e15c67aab310e01a595577aa69f26f72a36b8d72d98147b9'),
        ((188, 207, 182, 411), '0e378e0b45ae540e9aa609dd4e650d6be9ac9769f14fd5bcaeae6db65508bce3'),
        ((188, 207, 182, 411), '2a00b14353d9bd59cf8e82d7efc7610b180f6695287817d0c07e0839c5dcd458'),
        # tf11 box 2, after UAS Finish (D and E).
        ((188, 207, 182, 411), 'a22fce8314d9515fc4d6209636ccf0e6d16bee933987bcd64c73cbdb5524e828'),
    )
    RECOMMENDED_RADIO = ((128, 149, 142, 390), '6dc079cb54d046e94c42c7d95bd858a4b9ab07dc8ee57352efba4cc225da03cc')
    # tf6 buttonless New Hardware Found box. The pointer can change in the
    # middle of the box. Match the title, message, blank right and lower
    # areas and the exact device label independently of that pointer.
    PNP_BOX = (
        ((1, 15, 3, 130), 'd5c355844b8cf1df12776fd3e36cd145c3af853712e088b4815b4117f74f203f'),
        ((89, 102, 1, 383), 'd63421285761bcea2256f16acc09934847fc71d7d0d460ec6ba941eb000265f8'),
        ((20, 76, 211, 383), '9693d17f3ebdfac8f42fac957ca57112e0a4f7bae5c0ccec51fa7d11f71adb7f'),
    )
    PNP_INSTALLING = ((78, 90, 9, 340), '54612abd9e4dd3432ebf3dae77facf4866794d041595bbcf4ae474cbce1a11d3')
    PNP_LOCATING = ((78, 90, 9, 340), 'd2dec2769b9986c34aca30b337967be0c65b95cc1ad8b078d9b0dcc1c84f22e1')
    PNP_DEVICE_REGION = (20, 32, 58, 182)
    PNP_HUBS = (
        'bcd3e04b73868653121cb4a89256e4c5170fad3770fc24a1c347772709cb8d15',  # USB 3 Root Hub (RDC)
        '27bba2d4180eb33efd08419c4dc2501496ae4954bfaa7a2d380dd7ca710bedac',  # USB Hub (RDC)
        'f4c68f4041f9145d8fd1ac284631aaff28621690b1b75cd74c2eaf57aeef0792',  # USB 3 Hub (RDC)
    )
    PNP_LOCATING_ONLY = (
        '2f37f37d703206156db2007c811875f3e00f1f660d8085bd602d8eb4a50b36ce',  # QEMU USB HARDDRIVE
        'bc63c26ed2eb42abca92cbea5d5726526f04f221d260bdee75ce2bf0b4933233',  # PCI Universal Serial Bus
        'c1f7a22f14338ee8792327affbc35ee879e8e3bb92194ed3c7cb696b93940cac',  # shake3 USB Attached SCSI HBA
    )
    # The database and file-copy progress bars both contain long white runs.
    # Match the static labels and controls independently of the percent or path.
    DATABASE_PROGRESS = (
        ((1, 15, 3, 214), '6c7072ee531f3b16fe9d00e9dcb8e05a11b7a8f961978f9945ac14f6b29b8f49'),
        ((28, 55, 10, 225), '36b487b5fea6f619fadc9fe156f256c51c69152f881a0cec5080dc230ac32c56'),
        ((121, 136, 6, 250), '9e7a94f439813a4894cab9366e289ba3955d321e0078ce01194a69dc28ec4a81'),
    )
    COPYING_TITLE = ((1, 15, 3, 96), '50cc270fe07ac8247017b13701ec38ddbf93ed10a27bb370fa1352cbfe016ee2')
    COPY_PROGRESS = (
        COPYING_TITLE,
        ((30, 44, 10, 63), 'f8091677d924221985b2c6f1822ff80c72c2bc06140286f1a9fae366c8f8b0da'),
        ((68, 83, 10, 78), '982d86bf3ba5eb187fefcaac386b3e6b11973bd34e202d851a11465b751375e2'),
        ((154, 181, 116, 197), '9dc015f11b8c221d6891e49b1589041ffa6750e29f3a69897cc725c1c602e4bd'),
    )
    # hubleg 98 SE: Copy files from, OK/Cancel, Skip File/Details/Browse.
    COPY_PROMPT = (
        COPYING_TITLE,
        ((146, 161, 58, 148), '00388e904be87e04ef9b36869f42adf9a42de9d4f45903d97ab78774d84cf6e4'),
        ((30, 81, 288, 369), 'd492a92597ca33d939fb5880a9cabdda906a298286b658100d514396ab3eafbf'),
        ((107, 182, 288, 369), 'e5ecb3b46570eb266df9db15d85d6acb6ebba7efe4d5a7fbef2dba32d2b3bb65'),
    )
    # dialog98 verifies the System Settings Change title. These shake3 crops
    # verify the hardware message, restart question, focused Yes, and the
    # device name and completion text of the wizard behind the modal.
    RESTART_MESSAGE = ((30, 43, 58, 350), '5704da6b6a93deec2f7e71efa6ddc6021a6d50bdd78b4fc7f39f0ea031e91022')
    RESTART_QUESTION = ((69, 85, 58, 270), '9d8c56a622cb644ab969ed38e74a2784b6bdf1118975d3d0c4134fc08b43d172')
    RESTART_YES = ((101, 119, 106, 174), 'f6fe8df6e85b6992c40d599514f7b70da2057bed419d538cc3c657dd2dccd6b0')
    RESTART_WIZARD = ((-100, -4, 68, 350), '9d982365b53dfc9d98af63e63d53ff26493eb443db3732cf0c051d6e384b2689')

    def __init__(self, port, layout, shots, note, tag):
        super().__init__(port, layout, shots, note, tag,
                         [TARGET, r'D:\PKG\98-ME', r'C:\WINDOWS\OPTIONS\CABS'])
        self.prefix = tag + '-'
        self.started = None
        self.progress_started = None
        self.pending = None
        self.frame = None
        self.actions = 0
        self.same_actions = 0
        self.controller = False
        self.source_submitted = False
        self.driver_chosen = False
        self.staged_inf_selected = False
        self.finished = False
        self.restart_sent_at = None
        self.peripheral_pages = ()
        self.bot_stage = None
        self.bot_action_frame = None
        self.evidence = None

    def keep(self, screen, what):
        self.n += 1
        name = f'{self.prefix}w{self.n:03d}-{what}.png'
        q.write_png(Path(self.shots, name), screen)
        return name

    @staticmethod
    def matches(screen, bar, mark):
        if bar is None:
            return False
        region, digest = mark
        y, left, right = bar
        return (right - left >= region[3] and 0 <= y + region[0] <= y + region[1] < screen.h
                and e0.screens.rig98_plan.region_hash(screen.px, y, left, region) == digest)

    def select_controller_source(self, screen):
        self.controller = True
        self.source_submitted = self.driver_chosen = self.staged_inf_selected = False
        # The shake3 Win98 search sequence. Recheck the foreground before
        # each key and hand an early driver-selection page back to the poller.
        steps = e0.screens.rig98_plan.DRIVER_STEPS['98se'][:6]
        expected = ((self.INTRO, self.NEXT_FOCUS), (self.CHOICE, self.NEXT_DEFAULT),
                    *([(self.LOCATIONS, self.NEXT_DEFAULT)] * 4))
        for i, ((kind, value, delay), (page, button)) in enumerate(zip(steps, expected, strict=True)):
            if i:
                screen = q.grab(self.port, self.scratch)
            bar = e0.screens.titlebar(screen)
            if not self.matches(screen, bar, self.TITLE) or e0.screens.dialog98(screen) != 'wizard':
                return
            if not self.matches(screen, bar, page):
                self.evidence = self.keep(screen, 'unexpected-controller-page')
                return
            if not self.matches(screen, bar, button):
                self.evidence = self.keep(screen, 'unexpected-controller-button')
                raise GuiWizardError('controller source wizard has an unexpected Next button')
            name = self.keep(screen, 'controller-source')
            if kind == 't':
                q.send_text(self.port, TARGET, self.layout)
            else:
                q.send_chord(self.port, value, self.layout)
            self.log(f'9x controller source: {TARGET if kind == "t" else value} ({name})')
            time.sleep(delay)
        self.source_submitted = True

    def peripheral_action(self, screen, bar):
        if self.bot_stage is not None:
            return self.bot_action(screen, bar)
        if all(self.matches(screen, bar, mark) for mark in (self.BOT_INTRO, self.NEXT_FOCUS)):
            # A verified welcome supersedes any unfinished HID or UAS wizard.
            self.peripheral_pages = ()
            return self.bot_action(screen, bar)
        if not self.peripheral_pages:
            for device, intro, found, inf, finish in (
                    ('HID', self.HID_INTRO, self.HID_FOUND, (self.HID_INF,), self.HID_FINISH),
                    ('UAS', self.UAS_INTRO, self.UAS_FOUND, self.UAS_INF, self.UAS_FINISH)):
                if all(self.matches(screen, bar, mark) for mark in (intro, self.NEXT_FOCUS)):
                    self.peripheral_pages = (
                        (f'{device} search', (self.CHOICE, self.NEXT_DEFAULT), ()),
                        (f'{device} locations', (self.LOCATIONS, self.LOCATIONS_DEFAULT, self.NEXT_DEFAULT), ()),
                        (f'{device} INF', (found, self.NEXT_FOCUS), inf),
                        (f'{device} Finish', (self.FINISH, finish, self.FINISH_FOCUS), ()))
                    return f'{device} intro'
            return None
        action, marks, alternatives = self.peripheral_pages[0]
        if (all(self.matches(screen, bar, mark) for mark in marks)
                and (not alternatives or any(self.matches(screen, bar, mark) for mark in alternatives))):
            self.peripheral_pages = self.peripheral_pages[1:]
            return action
        return None

    def bot_action(self, screen, bar):
        def matches(*marks):
            return all(self.matches(screen, bar, mark) for mark in marks)

        def device(dy=0, dx=0):
            (y0, y1, x0, x1), digest = self.BOT_DEVICE
            return (y0 + dy, y1 + dy, x0 + dx, x1 + dx), digest

        if self.bot_stage is None:
            self.bot_stage = 'search'
            return 'BOT intro'
        # Search method and locations have no device label. They belong
        # to the BOT flow only in this order after its verified welcome.
        if self.bot_stage == 'search' and matches(self.CHOICE, self.NEXT_DEFAULT):
            self.bot_stage = 'locations'
            return 'BOT search'
        if self.bot_stage == 'locations' and matches(self.LOCATIONS, self.LOCATIONS_DEFAULT, self.NEXT_DEFAULT):
            self.bot_stage = 'driver'
            return 'BOT locations'
        if self.bot_stage == 'driver' and matches(self.UPDATED_MESSAGE, self.RECOMMENDED_RADIO,
                device(86, 1), self.UPDATED_OTHER, self.NEXT_DEFAULT):
            self.bot_stage = 'recommended'
            return 'BOT recommended RDC driver'
        if (self.bot_stage in ('driver', 'recommended') and matches(self.BOT_READY, device(), self.NEXT_FOCUS)
                and any(self.matches(screen, bar, mark) for mark in self.BOT_INF)):
            self.bot_stage = 'finish'
            return 'BOT INF'
        if self.bot_stage in ('finish', 'recommended') and matches(self.FINISH, device(-31, 33), self.FINISH_FOCUS):
            self.bot_stage = None
            return 'BOT Finish'
        return None

    def pnp_progress(self, screen, bar):
        if bar is None or bar[2] - bar[1] != 383:
            return False
        if not all(self.matches(screen, bar, mark) for mark in self.PNP_BOX):
            return False
        devices = self.PNP_HUBS
        if self.matches(screen, bar, self.PNP_LOCATING):
            devices += self.PNP_LOCATING_ONLY
        elif not self.matches(screen, bar, self.PNP_INSTALLING):
            return False
        return any(self.matches(screen, bar, (self.PNP_DEVICE_REGION, digest)) for digest in devices)

    def poll(self, now, *, allow_restart):
        if self.restart_requested:
            return
        if self.pending and self.started is not None and now - self.started >= self.MAX_SECONDS:
            raise GuiWizardError(f'{self.pending} did not complete in {self.MAX_SECONDS} s')
        screens = e0.screens
        try:
            screen = q.grab(self.port, self.scratch)
        except (OSError, ValueError, q.QmpError):
            if self.pending:
                raise GuiWizardError(f'could not read the pending {self.pending} screen')
            return
        if screens.blue_message(screen):
            self.evidence = self.keep(screen, 'crash')
            raise GuiWizardError('guest text-mode error before helper startup')
        if self.progress_started is not None and now - self.progress_started >= self.PNP_PROGRESS_SECONDS:
            self.evidence = self.keep(screen, 'pnp-progress-timeout')
            raise GuiWizardError(f'PnP progress did not complete in {self.PNP_PROGRESS_SECONDS} s')
        kind = screens.dialog98(screen, recognize_restart=True, recognize_insert_disk=True)
        if kind != 'restart':
            self.finished = False
        bar = screens.titlebar(screen) if kind != 'other' else None
        digest = screen.digest()
        if kind == 'box' and self.pnp_progress(screen, bar):
            self.pending, self.started = 'PnP progress', None
            if self.progress_started is None:
                self.progress_started = now
            if digest != self.frame:
                self.frame = digest
                self.evidence = self.keep(screen, 'pnp-progress')
            return
        self.progress_started = None
        if kind in ('box', 'copy-files'):
            if all(self.matches(screen, bar, mark) for mark in self.DATABASE_PROGRESS):
                kind = 'driver database progress'
            elif all(self.matches(screen, bar, mark) for mark in self.COPY_PROGRESS):
                kind = 'file copy progress'
            elif kind == 'copy-files' and not all(self.matches(screen, bar, mark) for mark in self.COPY_PROMPT):
                kind = 'unverified copy-files prompt'
        if kind == 'other':
            self.frame = None
            if self.bot_stage is not None:
                self.pending = 'BOT wizard'
                if self.started is None:
                    self.started = now
            elif not self.controller:
                self.pending = self.started = None
            return
        self.pending = kind
        if self.started is None:
            self.started = now
        if digest != self.frame:
            self.frame, self.same_actions = digest, 0
            self.evidence = self.keep(screen, kind + '-seen')
            return
        if kind in ('driver database progress', 'file copy progress'):
            return
        if kind == 'wizard' and digest == self.bot_action_frame:
            return

        if self.actions >= self.MAX_ACTIONS or self.same_actions >= self.MAX_SAME_ACTIONS:
            raise GuiWizardError(f'{kind} did not advance within the keyboard retry limit')
        self.actions += 1
        self.same_actions += 1
        if kind == 'restart':
            # Modal-first requires the explicit staged INF page. The short
            # recommended-driver path needs the verified standalone Finish.
            if not (self.source_submitted and (self.staged_inf_selected or self.finished)
                    and all(self.matches(screen, bar, mark) for mark in
                            (self.RESTART_MESSAGE, self.RESTART_QUESTION, self.RESTART_YES,
                             self.RESTART_WIZARD))):
                raise GuiWizardError('unexpected restart dialog without a completed controller wizard and matching prompt')
            if not allow_restart:
                raise GuiWizardError('hardware wizard requested a second restart')
            self.evidence = self.keep(screen, 'restart')
            # QEMU can close the QMP connection before acknowledging Yes.
            self.restart_sent_at = time.monotonic()
            self.restart_requested = True
            q.send_chord(self.port, 'ret', self.layout)
            self.log(f'9x controller restart: Yes ({self.evidence})')
            return

        if kind == 'wizard':
            if not self.matches(screen, bar, self.TITLE):
                raise GuiWizardError('unknown hardware wizard dialog')
            if (self.bot_stage is None and not self.peripheral_pages and self.matches(screen, bar, self.INTRO)
                    and screens.rig98_plan.first_page('98se', screen.px, bar) == 'other'):
                self.select_controller_source(screen)
                return
            if not self.controller:
                action = self.peripheral_action(screen, bar)
            elif self.source_submitted and all(self.matches(screen, bar, mark) for mark in
                    (self.UPDATED_MESSAGE, self.UPDATED_RECOMMENDED, self.UPDATED_OTHER, self.NEXT_DEFAULT)):
                # The radio has focus. Enter activates the verified default Next.
                action = 'recommended RDC driver'
            elif (self.source_submitted and self.matches(screen, bar, self.INF)
                    and self.matches(screen, bar, self.NEXT_FOCUS)):
                action = 'staged INF'
            elif (self.driver_chosen and all(self.matches(screen, bar, mark) for mark in
                    (self.FINISH, self.FINISH_DEVICE, self.FINISH_FOCUS))):
                action = 'Finish'
            else:
                action = None
            if action is None:
                raise GuiWizardError('unknown or out-of-sequence hardware wizard page')
            self.evidence = self.keep(screen, 'wizard')
            q.send_chord(self.port, 'ret', self.layout)
            role = 'controller' if self.controller else 'peripheral'
            if self.controller:
                self.driver_chosen = True
                if action == 'staged INF':
                    self.staged_inf_selected = True
                self.finished = action == 'Finish'
                self.controller = not self.finished
            elif action.startswith('BOT '):
                self.bot_action_frame = digest
            self.log(f'9x {role} wizard: {action} ({self.evidence})')
            return

        if kind in ('copy-files', 'insert-disk-copy'):
            if kind == 'copy-files' and self.copy_typed >= len(self.copy_dirs):
                raise GuiWizardError('wizard still requests files after all staged sources were tried')
            if kind == 'insert-disk-copy' and self.same_actions > 1:
                raise GuiWizardError('wizard still requests files from the Windows 98 CD')
        elif kind != 'insert-disk':
            raise GuiWizardError(f'unknown foreground dialog ({kind})')

        self.last = digest  # The two foreground samples are already stable.
        super().look9x(screen)


class Reading(e0.Reading):
    def new_disk(self, name):
        self.disk = str(Path(self.dir, name))
        q.new_overlay(self.qimg, self.a.base, self.image_format, self.disk)

    def prepare(self, package, offers, switches):
        Path(self.shots).mkdir()
        self.image_format = q.image_format(self.qimg, self.a.base)
        self.new_disk('disk.qcow2')
        self.medium = str(Path(self.dir, 'medium'))
        medium = Path(self.medium)
        medium.mkdir()
        for script in Path(e0.GUEST_DIR).iterdir():
            shutil.copyfile(script, medium / script.name)
        shutil.copy(e0.HELPER, medium)
        shutil.copytree(package, medium / 'PKG')
        shutil.copyfile(HERE / 'USBREAD.VBS', medium / 'USBREAD.VBS')
        if self.a.wizard_probe:
            shutil.copyfile(self.a.wizard_probe, medium / 'USBWIZ.EXE')
        text_file(medium / 'USB.CFG', [self.a.system, FAMILIES[self.a.system],
                                     self.a.installer, ' '.join(switches)])
        offer_rows = [
            '\t'.join((driver, '|'.join(str(PureWindowsPath(p)) for p in paths),
                       '|'.join(str(p) for p in install_paths(self.a.system, paths))))
            for driver, paths in offers.items()
        ]
        if offer_rows:
            text_file(medium / 'OFFERS.TXT', offer_rows)
        else:
            (medium / 'OFFERS.TXT').touch()

    def setup_boot(self):
        if self.a.system != '98se':
            return super().setup_boot()
        folder, shots = self.dir, self.shots
        for attempt in (1, 2):
            self.dir = str(Path(folder, f'setup-{attempt}'))
            self.shots = str(Path(self.dir, 'screens'))
            Path(self.shots).mkdir(parents=True)
            prior = len(self.boots)
            try:
                return super().setup_boot()
            except RuntimeError as exc:
                if str(exc) != SETUP_OFF_ERROR or attempt == 2:
                    raise
            finally:
                self.dir, self.shots = folder, shots
                del self.boots[prior:]
            self.note('setup shutdown timed out; retrying on a fresh 98 SE overlay')
            self.new_disk('disk-setup-retry.qcow2')

    def qemu_args(self, tag):
        args = super().qemu_args(tag)
        args[args.index('-name') + 1] = 'usbdrv-' + self.a.leg
        idx = args.index('qemu-xhci,id=xh,p2=4,p3=0')
        if self.a.system == '7x64':
            # Exercise offer staging without a controller update that could
            # stop Setup before it reaches CLASS on the unsigned release.
            del args[idx - 1:idx + 1]
        else:
            args[idx] = 'qemu-xhci,id=xh,p2=4,p3=4'
        if self.a.cdrom:
            args += ['-drive', 'if=none,id=cd0,media=cdrom,readonly=on,file=' + self.a.cdrom,
                     '-device', 'ide-cd,drive=cd0,bus=ide.1,unit=0']
        return args

    def measured_boot(self):
        old = self.a.system in ('98se', 'me')
        tag = 'install'
        suffix = 'BAT' if old else 'CMD'
        text_file(Path(self.medium, 'E0LEG.' + suffix), batch(self.a.system, self.a.mode, self.a.wizard))
        proc = self.start(tag)
        serial = Path(self.dir, 'serial-install.log')
        try:
            if old:
                watcher = Wizard98(self.qmp, self.layout, self.shots, self.note, tag,
                                   self.copy_dirs_9x() + [TARGET, r'D:\PKG\98-ME'])
            else:
                watcher = e0.screens.Watcher(self.qmp, self.layout, self.p['watch'],
                                             self.shots, self.note, any_size_logo=self.a.system == 'xp')
            watcher.prefix = 'install-'
            deadline = time.monotonic() + 1500
            seen, next_look, preview = 0, 0, False
            while time.monotonic() < deadline and proc.poll() is None:
                lines = q.serial_lines(serial)
                for line in lines[seen:]:
                    if old and line.startswith('E0 CD '):
                        watcher.set_cd_drive(line[-1])
                    elif line == 'E0 WANT quiet' and self.a.system == 'xp':
                        self.note('initial wizard: ' + watcher.cancel_fnh(2))
                    elif line in ('E0 WIZARD BEGIN', 'E0 WIZARD END'):
                        preview = line.endswith('BEGIN')
                seen = len(lines)
                if 'E0 POWEROFF' in lines:
                    if not self.wait_off(proc):
                        raise InstallPoweroffTimeout('guest did not power off after install')
                    break
                if not preview and time.monotonic() >= next_look:
                    try:
                        if old and 'E0 BOOT 9x' not in lines:
                            watcher.escape98()
                        else:
                            watcher.look()
                    except (OSError, q.QmpError):
                        if proc.poll() is None:
                            raise
                        break
                    next_look = time.monotonic() + 5
                time.sleep(0.5)
            lines = q.serial_lines(serial)
            if 'E0 SD POLICY FAIL' in lines:
                raise RuntimeError('XP StoreJet policy write failed')
            if 'E0 USBREAD END' not in lines or 'E0 POWEROFF' not in lines or proc.poll() != 0:
                raise RuntimeError('guest did not finish evidence capture and switch off')
        finally:
            if proc.poll() is None:
                try:
                    self.shot('install-end')
                except (OSError, q.QmpError):
                    pass
            q.stop_qemu(proc, self.qmp)


def snapshot(log, mode):
    data = {'offers': {}, 'oem': []}
    for line in log.splitlines():
        key, *values = line.split('\t')
        if key == 'offer' and len(values) == 8:
            driver, same, device_path, copies, win_inf, oem, source, dest = values
            data['offers'][driver] = dict(
                exact_copy=same == 'True', device_path=device_path == 'True',
                install_copies=[p for p in copies.split(';') if p], windows_inf=win_inf == 'True',
                oem_matches=re.findall(r'oem\d+\.inf', oem, re.I),
                package_inf=source, install_inf=dest)
        elif key == 'oem' and len(values) == 1:
            data['oem'].append(values[0].lower())
        elif key == 'os' and len(values) == 4:
            data[key] = values
        elif len(values) == 1:
            data[key] = values[0]
    if data.get('complete') != mode:
        raise ValueError(f'{mode} snapshot incomplete')
    return data


def setupapi_receipts(logs, rel, existing):
    """Find fresh publications attributed to a specific source INF path."""
    before = re.search(r'^lines\t(\d+)$', logs.get('before-setupapi', ''), re.M)
    if not before:
        return []
    last = int(before[1])
    recent = []
    for line in logs.get('after-setupapi', '').splitlines():
        number, _, text = line.partition('\t')
        if number.isdigit() and int(number) > last:
            recent.append((int(number), text.lower().replace('/', '\\')))
    source = re.compile(r'(?<![\w\\])' + re.escape(str(PureWindowsPath(rel)).lower()) + r'(?![\w.\\])')
    result = set()
    for i, (number, text) in enumerate(recent):
        if not source.search(text):
            continue
        for n, candidate in recent[i:i + 18]:
            if n > number + 17 or (n > number and 'setupcopyoeminf:' in candidate):
                break
            if re.search(r'published inf path:|^\s*#i\d+.*\b(?:published|copied|installed)\b', candidate):
                result.update(set(re.findall(r'oem\d+\.inf', candidate)) & set(existing))
            if 'setupcopyoeminf exit' in candidate:
                break
    return sorted(result)


def publication_sources(log, driver, sources, oem_matches):
    """Match Setup's published name to its recorded call with the source path."""
    source = None
    receipts = {}
    for line in log.casefold().splitlines():
        attempt = re.fullmatch(r'\s*(?:stage attempt:|setupcopyoeminf\()\s*"([^"]+)".*', line)
        if attempt:
            source = attempt[1]
        published = re.fullmatch(r'\s*staged ' + re.escape(driver) + r'\.inf as (.+)\.', line)
        if published and source in sources:
            name = PureWindowsPath(published[1]).name
            if name in oem_matches:
                receipts[name] = source
        if published:
            source = None
    return receipts


def installer_exit(lines, install_log):
    # The old NT batch lost the serial marker because cmd.exe took the
    # adjacent digit as the redirection handle. Its completed log still
    # carries both final exit lines. A present serial marker must agree.
    markers = [line for line in lines if line.startswith('E0 EXIT install ')]
    rc = exit_code(markers, 'install')
    summary = re.search(r'^Exit code (\d+)\. The log is .+\.\nexit \1\s*\Z',
                        install_log, re.M)
    logged = int(summary[1]) if summary else None
    if markers:
        return rc if logged is None or rc == logged else None
    return logged


def uas_mirror_sources(log):
    # stage_nt flattens the NT local copy under %windir%\RDCUSB\<package tag>.
    return {m[1].casefold() for m in re.finditer(
        r'^Stage attempt: "(([a-z]:\\[^"\r\n]+\\RDCUSB\\[0-9a-f]{8})\\rdcuas\.inf)"'
        r' from "\2"$', log, re.I | re.M)}


def evaluate(args, offers, flat, logs, lines):
    before = snapshot(logs.get('before', ''), 'before')
    after = snapshot(logs.get('after', ''), 'after')
    if set(before['offers']) != set(offers) or set(after['offers']) != set(offers):
        raise ValueError('snapshot offer inventory mismatch')
    os_read = before.get('os', [])
    correct_os = {
        '98se': lambda a, v, b: a == 'x86' and v == '4.10.2222',
        'xp': lambda a, v, b: a == 'x86' and v == '5.1' and b == '2600',
        '7x64': lambda a, v, b: a == 'amd64' and v == '6.1' and b in ('7600', '7601'),
    }[args.system]
    install_log = re.sub(r'^\[\d\d:\d\d:\d\d\.\d+\] ', '', logs.get('install-log', ''), flags=re.M)
    rc = installer_exit(lines, install_log)
    usb = re.search(r'^usb drivers: kind \d+, offered \d+, include ([01]), uas ([01])\s*$',
                    install_log, re.M)
    uas_selection = args.mode != 'one' or args.system == '98se'
    checks = {
        'guest-os': len(os_read) == 4 and correct_os(*(s.lower() for s in os_read[1:])),
        'fresh-install-target': before.get('fresh-target') == 'True' and not before.get('installdir'),
        'install-target': after.get('installdir', '').rstrip('\\').casefold() == TARGET.casefold(),
        'installer-exit': rc in (0, 3, 4),
        'installer-log': bool(install_log.strip()),
        'no-flat-package-offers': not flat,
        'usb-and-xhci-selected': usb is not None and usb[1] == '1',
        'installer-uas-selection': usb is not None and usb[2] == str(int(uas_selection)),
    }
    wizard = dict(re.findall(r'^(xhci|uas|select-all)=([0-2])$', logs.get('wizard', ''), re.M))
    if args.mode == 'default':
        checks['wizard-read-and-cancelled'] = 'wizard-cancelled' in logs.get('wizard', '')
        checks['wizard-select-all-unticked'] = wizard.get('select-all') == '0'
        checks['wizard-xhci-and-uas-selected'] = wizard.get('xhci') == wizard.get('uas') == '1'
    skipped = {}
    wanted = {'rdcuas'} if args.mode == 'default' else {ONE[args.system]}
    if args.mode == 'all':
        wanted = set(OFFERS[args.system])
        if args.system == '98se' and re.search(
                r'^class: rdcuflp9\.inf: left out, no USB storage driver for it here\b', install_log, re.M):
            skipped['rdcuflp9'] = 'storage pack or floppy child binding absent'
        if args.system == 'xp' and re.search(
                r'^webcam: way [23] \(served 1,', install_log, re.M):
            skipped['rdcuvdu'] = 'native webcam driver serves the class'
        wanted.difference_update(skipped)
    fresh_oem = set(after['oem']) - set(before['oem'])
    for driver, paths in offers.items():
        old, new = before['offers'][driver], after['offers'][driver]
        rel = str(PureWindowsPath(paths[0])).casefold()
        source = re.fullmatch(r'[a-z]:\\pkg\\' + re.escape(rel), new['package_inf'].casefold())
        checks[driver + '-package-source'] = source is not None
        dest = str(PureWindowsPath(TARGET) / install_paths(args.system, paths)[0]).casefold()
        checks[driver + '-copy-location'] = new['install_inf'].casefold() == dest
        checks[driver + '-baseline-clean'] = not any((
            old['device_path'], old['install_copies'], old['windows_inf'], old['oem_matches']))
        matches = {name.lower() for name in new['oem_matches']} & fresh_oem
        receipts = {}
        api_names = set()
        if args.system != '98se':
            # Webcam publishes the verified CLASS copy.
            sources = {new['package_inf'].casefold(), dest}
            if driver == 'rdcuas':
                sources = {new['package_inf'].casefold(), *uas_mirror_sources(install_log)}
            receipts = publication_sources(install_log, driver, sources, matches)
            for path in sources:
                api_names.update(setupapi_receipts(logs, path, fresh_oem))
        new['fresh_oem_matches'] = sorted(matches)
        new['installer_publications'] = receipts
        new['setupapi_publications'] = sorted(api_names)
        if driver in wanted and args.system == '98se':
            checks[driver + '-payload-and-devicepath'] = new['exact_copy'] and new['device_path']
        elif driver in wanted:
            checks[driver + '-class-copy'] = new['exact_copy']
            if driver in ('rdcuas', 'rdcuvdu'):
                checks[driver + '-published'] = bool(receipts or (matches & api_names))
            else:
                checks[driver + '-copy-only'] = not (matches or api_names)
        else:
            checks[driver + '-absent'] = not any((
                new['device_path'], new['install_copies'], new['windows_inf'],
                new['oem_matches'], receipts, api_names))
    return dict(checks=checks, before=before, after=after, wizard=wizard,
                unattended_xhci_selected=usb[1] == '1' if usb else None,
                unattended_uas_selected=usb[2] == '1' if usb else None,
                installer_exit=rc, expected_staged=sorted(wanted), unstaged_reasons=skipped)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--leg', choices=LEGS, required=True)
    for key in ('base', 'package', 'qemu', 'work'):
        parser.add_argument('--' + key, required=True)
    parser.add_argument('--port', type=int, required=True)
    parser.add_argument('--cdrom')
    parser.add_argument('--wizard-probe')
    parser.add_argument('--select-all', default='/allclass')
    args = parser.parse_args()
    args.system, args.mode = args.leg.split('-', 1)
    args.guest, args.layout = PROFILES[args.system], None
    args.installer = 'RDCUIN64.EXE' if args.system == '7x64' else 'RDCUINST.EXE'
    args.wizard = 'RDCUWIZ.EXE'
    if not re.fullmatch(r'[/\-][a-zA-Z][a-zA-Z0-9_-]*', args.select_all):
        parser.error('--select-all must be a single installer switch')
    if not 5900 <= args.port <= 65534:
        parser.error('--port must leave space for QMP and VNC')
    if args.system == '98se' and not args.cdrom:
        parser.error('98 SE needs the Windows 98 SE CD')
    if args.mode == 'default' and not args.wizard_probe:
        parser.error('default legs need the staged USBWIZ.EXE')
    for key in ('base', 'qemu', 'cdrom', 'wizard_probe'):
        value = getattr(args, key)
        if value:
            path = Path(value).resolve()
            if not path.is_file():
                parser.error('missing input: ' + str(path))
            setattr(args, key, str(path))
    package = Path(args.package).resolve()
    if not package.exists():
        parser.error('missing package: ' + str(package))
    work = Path(args.work).resolve()
    work.mkdir(parents=True, exist_ok=False)
    switches = installer_switches(args.system, args.mode, args.select_all)
    result = dict(leg=args.leg, base=args.base, package=str(package), switches=switches,
                  verdict='incomplete')
    reading = None
    try:
        root = package_tree(package, work)
        offers, flat = inventory(root, args.system)
        result['flat_package_offers'] = flat
        result['package_offers'] = {k: {str(p): q.sha256_file(root / p) for p in v}
                                    for k, v in offers.items()}
        if flat:
            raise ValueError('offered payload present in flat package folder: ' + ', '.join(flat))
        for exe in (args.installer, args.wizard) if args.mode == 'default' else (args.installer,):
            path = root / 'tools' / 'rdcuinst' / exe
            if not path.is_file():
                raise ValueError('missing installer: ' + str(path))
        result['installer_sha256'] = q.sha256_file(root / 'tools' / 'rdcuinst' / args.installer)
        if args.system == '98se' and q.sha256_file(args.base) != STOCK_98:
            raise ValueError('98 SE stock base SHA-256 mismatch')
        reading = Reading(args)
        Path(reading.dir).mkdir()
        reading.prepare(root, offers, switches)
        reading.setup_boot()
        reading.measured_boot()
        result.update(evaluate(args, offers, flat, reading.logs(), reading.all_lines()))
        result['verdict'] = 'pass' if all(result['checks'].values()) else 'fail'
    except (OSError, RuntimeError, ValueError, zipfile.BadZipFile, subprocess.SubprocessError) as exc:
        result['error'] = f'{type(exc).__name__}: {exc}'
        print(result['error'], flush=True)
    finally:
        if reading:
            result['boots'] = reading.boots
            logs = work / 'logs'
            logs.mkdir()
            for name, body in reading.logs().items():
                (logs / (name + '.txt')).write_text(body, encoding='latin-1')
        (work / 'result.json').write_text(json.dumps(result, indent=2) + '\n', encoding='ascii')
    print(f"{args.leg}: {result['verdict']}", flush=True)
    for name, passed in result.get('checks', {}).items():
        if not passed:
            print('FAIL ' + name, flush=True)
    return {'pass': 0, 'fail': 1, 'incomplete': 4}[result['verdict']]


if __name__ == '__main__':
    sys.exit(main())
