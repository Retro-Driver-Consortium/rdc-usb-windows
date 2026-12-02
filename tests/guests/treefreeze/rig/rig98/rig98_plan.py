"""The host's side of the wizards of a Windows 98 SE or ME install-and-use
reading (run_rig98.py, README.md): which wizard of a start gets which answer,
the keys of each answer, and the count of wizards the screens show. Pure: no
guest is touched, test_rig98_eval.py reads it.

The keys are those of the first readings by hand (tests/guests/rdcu-9x/
README.md, "A reading", steps 1 and 3), one wizard from its first page. A
page is not read between keys; the guest's checks and the kept screens say
whether the driver arrived.
"""

DRIVE = 'D'
FOLDER = DRIVE + ':' + chr(92) + 'RDCU'

# ('k', chord, seconds waited after) or ('t', text, seconds waited after)
DRIVER_STEPS = {
    '98se': [('k', 'ret', 5), ('k', 'ret', 5), ('k', 'alt-l', 2), ('k', 'tab', 2), ('t', FOLDER, 2),
             ('k', 'ret', 8), ('k', 'alt-t', 2), ('k', 'ret', 8), ('k', 'ret', 15)],
    'me': [('k', 'alt-s', 2), ('k', 'ret', 5), ('k', 'alt-m', 2), ('k', 'alt-l', 2), ('k', 'tab', 2),
           ('t', FOLDER, 2), ('k', 'ret', 8), ('k', 'ret', 8), ('k', 'ret', 15)],
}

# The HID wizard of 98 SE (a keyboard, a mouse): Next, Next, the CD-ROM drive
# ticked and the location the earlier wizard left cleared, Next, Next, Finish.
# ME finds its HID and storage files alone.
HID_STEPS = {
    '98se': [('k', 'ret', 5), ('k', 'ret', 5), ('k', 'alt-c', 2), ('k', 'alt-l', 2), ('k', 'ret', 8),
             ('k', 'ret', 8), ('k', 'ret', 8)],
    'me': [],
}

# Controllers whose devices are plugged after the desktop is up, not on the command line.
HOT_PLUG = ('xhci',)

# How many looks without a dialog end one wizard and begin the next.
GAP_LOOKS = 6


def install_plan(guest, controller, start):
    """What each wizard of install start `start` (1 based) gets, in the
    order they come: 'drv' the package's driver walk, 'def' the watcher's
    Enter, and anything beyond the list 'def'."""
    if controller in ('uhci', 'ohci'):
        return []
    if controller in ('xhci', 'ehci'):
        return ['drv']
    # ich9: the three companions, then the EHCI. 98 SE raises all four in
    # the first start; ME installs the companions and asks for a restart,
    # and raises the EHCI's wizard at the next start.
    if guest == '98se':
        return ['def', 'def', 'def', 'drv'] if start == 1 else ['drv']
    return ['def', 'def', 'def'] if start == 1 else ['drv']


class Sessions(object):
    """Counts wizards from what each look at the screen saw. look(kind)
    takes dialog98's answer ('wizard', 'copy-files', 'box', 'other',
    'unknown'); it returns the number of a session (1 based) when a new one
    begins at this look, else 0."""

    def __init__(self, gap=GAP_LOOKS):
        self.gap = gap
        self.n = 0
        self.quiet = gap     # looks since the last dialog; the first dialog opens a session

    def look(self, kind):
        if kind in ('wizard', 'copy-files', 'box'):
            begin = self.quiet >= self.gap
            self.quiet = 0
            if begin:
                self.n += 1
                return self.n
            return 0
        self.quiet += 1
        return 0


def kind_of(plan, session):
    """The answer of wizard number `session` (1 based)."""
    return plan[session - 1] if 0 < session <= len(plan) else 'def'


def controller_devices(controller):
    """The QEMU arguments after the controller's own: the USB keyboard
    (bound to the display, full speed so that an EHCI's companion takes it)
    and the stick, as (arguments, ...) text with {stick} for the stick image's
    path. The keyboard is on root port 1; the stick on port 3 where the
    controller has one (EHCI, xHCI) else port 2."""
    stick_port = 3 if controller in ('ich9', 'xhci') else 2
    kbd = ['-device', 'usb-kbd,id=rdkbd,bus=xh.0,port=1,display=rdvga'
           + (',usb_version=1' if controller == 'ich9' else '')]
    stick = ['-drive', 'if=none,id=rdstk,format=qcow2,file={stick}',
             '-device', 'usb-storage,id=rdstick,bus=xh.0,port=%d,drive=rdstk,removable=on,serial=RDSTICK0001'
             % stick_port]
    return kbd, stick


# The first page of the Add New Hardware wizard on 98 SE, told apart by its
# pixels measured from the window's title bar (the wizards cascade, so no
# fixed place holds): the line "This wizard searches for new drivers for:"
# and the device's name under it, "Standard Universal PCI to USB Host
# Controller" for a companion. Rows and columns are offsets from the title
# bar's first row and left edge (its left edge when that is on the screen).
MARKS = {
    '98se': {
        'intro': ((23, 35, 152, 354),
                  '5365a6ff38e5235e6c1e29217ea97b7044adb9a73006f5eba4c096cd81c768d5'),
        'companion': ((55, 69, 159, 383),
                      '5fd03527b362024ecfaffc3aba3ff37c17650c979dc4e8222a2aed69924acfd6'),
    },
}


def region_hash(px, y0, x0, box):
    """SHA-256 of the pixels (px(x, y) -> (r, g, b)) of the rows and columns
    box = (dy0, dy1, dx0, dx1) measured from the title bar at y0, x0."""
    import hashlib
    h = hashlib.sha256()
    for y in range(y0 + box[0], y0 + box[1] + 1):
        for x in range(x0 + box[2], x0 + box[3] + 1):
            h.update(bytes(px(x, y)))
    return h.hexdigest()


def first_page(guest, px, bar):
    """None when the screen is not the wizard's first page (or the system
    has no marks), 'companion' when it is the page for a companion
    controller, 'other' for any other device. bar: (y, x0, x1) of the title
    bar."""
    m = MARKS.get(guest)
    if m is None or bar is None:
        return None
    y, x0, x1 = bar
    if x1 - x0 + 1 < 420:
        return None
    left = x0 if x0 > 2 else x1 - 434
    if region_hash(px, y, left, m['intro'][0]) != m['intro'][1]:
        return None
    if region_hash(px, y, left, m['companion'][0]) == m['companion'][1]:
        return 'companion'
    return 'other'


def window_body(px, bar):
    """Whether the title bar found is a window's: the middle of the body
    two rows of text under it is the window's grey, not more of the same
    navy (a desktop of Windows 98's own navy has a run of it as long as a
    wizard's title bar)."""
    if bar is None:
        return False
    y, x0, x1 = bar
    n = 0
    for yy in range(y + 30, y + 60, 6):
        for xx in range(x0 + 150, x1 - 20, 30):
            c = px(xx, yy)
            if 170 < c[0] < 215 and 170 < c[1] < 215 and 170 < c[2] < 215:
                n += 1
    return n >= 8


def dos_window(bar):
    """Whether a small title bar is an MS-DOS window's: in the top left
    corner, where a batch file's window opens, not the centre where a
    dialog does."""
    if bar is None:
        return False
    y, x0, x1 = bar
    return y < 12 and x0 < 12 and (x1 - x0 + 1) < 430


# The title of the "System Settings Change" box ("you must restart your
# computer"), measured from its title bar: rows 1 to 13 under the bar's first
# row, columns 4 to 149 from its left edge. 98 SE asks it again after the
# first answer No, so it is answered the same each time: in an install start
# Yes (Enter; the restart ends QEMU and the next start reads the install), in
# the use start No (Alt+N) every time.
RESTART_BOX_REGION = (1, 13, 4, 149)
RESTART_BOX_TITLE = '5764cd500b29f4175a283fb79e4dfa08c9b929e1cb88fae9747719aae07d8e65'


def is_restart_box(px, bar):
    if bar is None:
        return False
    y, x0, x1 = bar
    return (x1 - x0 >= RESTART_BOX_REGION[3]
            and region_hash(px, y, x0, RESTART_BOX_REGION) == RESTART_BOX_TITLE)


def desktop_up(px, w, h):
    """Whether the screen shows 98's desktop: the taskbar's grey along the
    bottom edge at several places (a black or uninitialised display has none)."""
    if w < 320 or h < 240:
        return False
    n = 0
    for x in (w // 3, w // 2, (2 * w) // 3, w - 40):
        c = px(x, h - 8)
        if 170 < c[0] < 215 and 170 < c[1] < 215 and 170 < c[2] < 215:
            n += 1
    return n >= 3


def family_folder(package, names, isfile):
    """The one folder of the package (itself, then 98-me, then 98-ME) that
    holds every file of names (compared without regard to case where the
    caller's isfile does so), or None."""
    import os
    for sub in ('', '98-me', '98-ME'):
        d = os.path.join(package, sub)
        if all(isfile(os.path.join(d, n)) or isfile(os.path.join(d, n.upper())) or isfile(os.path.join(d, n.lower()))
               for n in names):
            return d
    return None
