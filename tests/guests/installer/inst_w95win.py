"""The installer's window on Windows 95 (RTM and OSR2) under rdc-winwdm: one
reading (one leg) of design record 0232, section 9 (route 2), on QEMU.

  inst_w95win.py leg LEG --base IMG --boot IMG --pkg DIR --winwdm FILE --winwdm-version V --run DIR
                  [--qemu EXE] [--port N] [--seconds S] [--hash-base] [--prompt-fail]
  inst_w95win.py check LEG DIR     the checks again over a run folder
  inst_w95win.py selftest          host only: the guest scripts of the legs

This is inst_w95.py's leg with the console's /yes and /uninstall /yes steps
replaced by the window: start 1 runs RDCUWIZ.EXE from the package (the log in
C:\\RDC\\OUT through /log) and waits while the host presses
Return (the default button: Next, Install, Finish) every few seconds, with a
screen kept before each press (read by eye: a reading of them says so); start
2 is the restart's state; start 3 runs RDCUWIZ.EXE /uninstall the same way;
start 4 is the uninstall's restart. Everything else (the set-up start, the
exports, the record, the helper's result file, the checks of the state) is
inst_w95.py's, and the checks are leg r4's with the console's exit codes
replaced by the engine's own log lines (RESULT installed, RESULT removed).

--prompt-fail: a device-install prompt of the system (the Update Device
Driver Wizard, the Insert Disk box, the Copying Files box of a file not
found, the New Hardware Found box) in start 2 is a FAIL, and in start 4
each of them but the wizard OSR2 opens for the uninstalled controller; on OSR2
the stick's function and the keyboard's HID interface must also be bound to
this package's drivers after the restart. The prompts are answered as
without the flag, so the leg's other checks are still read.

LEG is n1 (Windows 95 RTM) or n2 (OSR2). The exit code is inst_w95.py's: 0
every check passed, 1 a check failed, 2 the run did not finish, 3 the guest
stopped.
"""
import os
import re
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import inst_w95 as W  # noqa: E402

ww = W.ww
ORIG_STEP_LINES = W.step_lines
ORIG_ANSWER_BOX = W.answer_box
ORIG_CHECKS = W.checks

W.LEGS["n1"] = {"base": "rtm", "winwdm": True, "hc": "xhci",
                "starts": [["winins"], [], ["winun"], []]}
W.LEGS["n2"] = {"base": "osr2", "winwdm": True, "hc": "xhci",
                "starts": [["winins"], [], ["winun"], []]}

# The keys of a window start. WORK is what is pressed, (seconds after the
# previous key, key), while the window works; the first delay counts from the
# host's first look at "RD WINSTART n" (at most once a minute). The Welcome
# page of the uninstall needs its acknowledgement ticked (space). Then the
# host looks at the screen every few seconds: a Windows error box of the
# default look (title bar (0,0,168) at (300,197), as the RUNDLL box of the
# printer monitor's registration) is answered with Return and noted; when the
# window's title is the Finish page's (FINISH_TITLES, the title text's pixels,
# in both the active and the inactive look, as read on the first readings) the
# FINISH keys are sent: Shift+Tab to the radio buttons, Down for "Restart
# Windows later", Return for Finish, so that the start's state is collected
# before any restart (start 2 reads it). The guest runs the window with
# START /W and says RD WINEND n when it has ended.
WORK = {
    "winins": [(20, "ret"), (10, "ret")],
    "winun": [(20, "spc"), (3, "ret"), (10, "ret")],
}
FINISH = [(5, "shift-tab"), (2, "down"), (2, "ret")]
FINISH_TITLES = ("be20bedf18728fbc", "f13ef7429f14fea7")
WELCOME_TITLE = "8617340cd9e0814d"
BOX_TITLE = (0, 0, 168)
BAR_ACTIVE = (0, 0, 168)
BAR_INACTIVE = (135, 136, 143)
FINISH_WAIT = 1800
WELCOME_WAIT = 1500
HOLD_WAIT = 1200
HOLD_MIN = 240
DONE = set()
# OSR2's Update Device Driver Wizard is completed, not cancelled (a cancelled
# one leaves no PCI entry in the registry for the route to read): Return for
# Next, then Return every 25 s up to WIZ_MAX presses, a screen kept each time.
WIZ = {"n": 0, "last": 0}
WIZ_MAX = 8


def step_lines(n, k, step):
    if step not in ("winins", "winun"):
        return ORIG_STEP_LINES(n, k, step)
    out = r"C:\RDC\OUT"
    name = "%d%s" % (n, step[:3].upper())
    arg = "/uninstall " if step == "winun" else ""
    log = r"%s\%s.LOG" % (out, name)
    HOLD = r"C:\WINDOWS\COMMAND\CHOICE.COM /c:y /n > nul"
    return ["echo RD STEP %d %s>COM1" % (n, step),
            "C:",
            r"cd \RDC\PKG",
            # the first release's New Hardware Found box and OSR2's Update
            # Device Driver Wizard can come after GO.BAT began; the host
            # answers them (answer_win) before the window starts
            "echo RD HOLD %d>COM1" % n] + ([HOLD] if step == "winins" else []) + [
            "echo RD WINSTART %d>COM1" % n,
            r"start /w TOOLS\RDCUINST\RDCUWIZ.EXE %s/log %s" % (arg, log),
            "echo RD WINEND %d>COM1" % n,
            r"call C:\RDC\SEND.BAT %d-%s-log %s" % (n, step, log)]


def sheet_active(g, run, label):
    """True when the installer's sheet is the active window: its title bar,
    found as in look() (the first title-bar-coloured pixel right of x 56 on
    row 22), is the active blue 200 pixels along. A dialog of the system's in
    front of it (the root hub's New Hardware Found box and its Select Device
    box, a System Error box) turns it grey. None when the screen could not
    be read or is no 640 by 480 graphics screen."""
    ppm = os.path.join(run, "%s-sheet-look.ppm" % label)
    try:
        g.q.cmd("screendump", filename=ppm)
        time.sleep(0.5)
        w, h, rgb = W.read_ppm(ppm)
    except Exception:
        return None
    finally:
        try:
            os.remove(ppm)
        except OSError:
            pass
    if (w, h) != (640, 480):
        return None
    px = lambda x, y: tuple(rgb[(y * w + x) * 3:(y * w + x) * 3 + 3])
    x0 = next((x for x in range(56, 400) if px(x, 22) in (BAR_ACTIVE, BAR_INACTIVE)), None)
    if x0 is None:
        return False
    return px(x0 + 200, 22) == BAR_ACTIVE


def press(g, run, label, i, delay, key, gate=True):
    """One key, sent only while the sheet is the active window (two looks
    four seconds apart); a dialog of the system's in front of it is cleared
    first (Esc, Esc every 24 s; the System Error box's Return), for up to 20
    minutes, then the key goes anyway."""
    time.sleep(delay)
    t0 = time.time()
    good = 0
    n = 0
    while gate and time.time() - t0 < 1200:
        a = sheet_active(g, run, label)
        if a:
            good += 1
            if good >= 2:
                break
            time.sleep(4)
            continue
        good = 0
        if a is None:
            time.sleep(8)
            continue
        n += 1
        seen = look(g, run, label)
        if seen[3]:
            keys = ("ret",)
        elif hold_look(g, run, label):
            keys = ()
        else:
            keys = ("esc", "esc") if n % 3 == 0 else ()
        for k in keys:
            try:
                g.q.key(k, 1)
            except Exception:
                pass
            time.sleep(2)
        if keys:
            ww.say(run, "%s: the sheet is not the active window; keys %s (%d)" % (label, ",".join(keys), n))
            g.shot(os.path.join(run, "%s-win-clear%02d.png" % (label, n)))
        time.sleep(8)
    g.shot(os.path.join(run, "%s-win-key%02d-%s.png" % (label, i, key)))
    try:
        g.q.key(key, 1)
        ww.say(run, "%s: key %d (%s)" % (label, i, key))
        return True
    except Exception as e:
        ww.say(run, "%s: key %d NOT sent: %s" % (label, i, e))
        return False


def look(g, run, label):
    """(box, finish, welcome, system) of the screen now: an error box on it;
    the Finish page's title; the Welcome page's title (active); the system
    modal "System Error" box (a white box over the middle of the screen;
    "Windows cannot read from drive A:", default Cancel)."""
    ppm = os.path.join(run, "%s-win-look.ppm" % label)
    try:
        g.q.cmd("screendump", filename=ppm)
        time.sleep(0.5)
        w, h, rgb = W.read_ppm(ppm)
    except Exception as e:
        ww.say(run, "%s: the screen could not be read: %s" % (label, e))
        return False, False, False, False
    finally:
        try:
            os.remove(ppm)
        except OSError:
            pass
    if (w, h) != (640, 480):
        return False, False, False, False
    px = lambda x, y: tuple(rgb[(y * w + x) * 3:(y * w + x) * 3 + 3])
    box = px(300, 197) == BOX_TITLE
    white = (255, 255, 255)
    system = all(px(x, y) == white for x, y in ((100, 175), (540, 175), (100, 310), (540, 310), (300, 265)))
    # the window's left edge on the title bar's row (the first release puts
    # the sheet at x 68, OSR2 at x 90; the desktop's icons lie left of 56):
    # the first pixel of the active or inactive title colour
    x0 = next((x for x in range(56, 400) if px(x, 22) in (BAR_ACTIVE, BAR_INACTIVE)), None)
    if x0 is None:
        return box, False, False, system
    title = W.region_hash(w, rgb, (16, 30), (x0 + 2, x0 + 62))[:16]
    return box, title in FINISH_TITLES, title == WELCOME_TITLE, system


def prompt_kind(w, h, rgb):
    """The front device-install prompt of the screen: 'copy' (the Copying
    Files box of a file not found), 'disk' (the Insert Disk box), 'wizard'
    (the Update Device Driver Wizard) or None."""
    if (w, h) != (640, 480):
        return None
    kinds = [PROMPT_KINDS.get(PROMPT_TITLES.get(b[2])) for b in title_bars(w, h, rgb)]
    for k in ("copy", "disk", "wizard"):
        if k in kinds:
            return k
    return None


def copy_box(g, run, label):
    """OSR2's device-install prompts in front of the uninstaller's or the
    installer's sheet (the Update Device Driver Wizard of a device of the
    restart, wherever it stands, the Insert Disk box and the Copying Files
    box of a file not found), answered as the wizard loop of start 2 and 4
    answers them: Return through the wizard, Esc on the Insert Disk box,
    Alt+S (Skip File) on the Copying Files box; never an Esc to the sheet
    while one is in front. True when one was on the screen and answered."""
    ppm = os.path.join(run, "%s-copy-look.ppm" % label)
    try:
        g.q.cmd("screendump", filename=ppm)
        time.sleep(0.5)
        w, h, rgb = W.read_ppm(ppm)
        kind = prompt_kind(w, h, rgb)
    except Exception:
        return False
    finally:
        try:
            os.remove(ppm)
        except OSError:
            pass
    if kind is None:
        return False
    key = {"copy": "alt-s", "disk": "esc", "wizard": "ret"}[kind]
    g.shot(os.path.join(run, "%s-prompt-%s-%d.png" % (label, kind, int(time.time()))))
    try:
        g.q.key(key, 1)
        ww.say(run, "%s: a device-install prompt (%s) in front of the sheet: %s" % (label, kind, key))
    except Exception as e:
        ww.say(run, "%s: key %s NOT sent: %s" % (label, key, e))
    return True


def hold_look(g, run, label):
    """One look at the screen in the hold: the New Hardware Found box (Alt+D,
    Return) and OSR2's Update Device Driver Wizard (Esc) are answered as
    inst_w95.py's answer_box answers them; every look and key is in host.log."""
    if 0 < WIZ["n"] < WIZ_MAX and time.time() - WIZ["last"] >= 25:
        WIZ["n"] += 1
        WIZ["last"] = time.time()
        g.shot(os.path.join(run, "%s-wizard%02d.png" % (label, WIZ["n"])))
        try:
            g.q.key("ret", 1)
            ww.say(run, "%s: the wizard's Return %d" % (label, WIZ["n"]))
        except Exception as e:
            ww.say(run, "%s: Return NOT sent: %s" % (label, e))
    ppm = os.path.join(run, "%s-hold-look.ppm" % label)
    try:
        g.q.cmd("screendump", filename=ppm)
        time.sleep(0.5)
        screen = W.read_ppm(ppm)
        box = W.is_box(*screen)
        wiz = not box and W.is_wizard(*screen)
    except Exception as e:
        ww.say(run, "%s: the screen could not be read in the hold: %s" % (label, e))
        return False
    finally:
        try:
            os.remove(ppm)
        except OSError:
            pass
    if not box and not wiz:
        return False
    shot = os.path.join(run, "%s-hold-%d.png" % (label, int(time.time())))
    g.shot(shot)
    keys = ("alt-d", "ret") if box else ("ret",)
    if wiz:
        WIZ["n"], WIZ["last"] = 1, time.time()
    ww.say(run, "%s: %s on the screen in the hold (%s): keys %s" % (
        label, "the New Hardware Found box" if box else "the Update Device Driver Wizard",
        os.path.basename(shot), ", ".join(keys)))
    for k in keys:
        try:
            g.q.key(k, 1)
        except Exception as e:
            ww.say(run, "%s: key %s NOT sent: %s" % (label, k, e))
            return False
    return True


def scandisk_look(g, run, label):
    """OSR2 can come up at "Windows was not properly shut down ... Press any
    key to run ScanDisk" when the previous start was ended before it had shut
    down (the grace of inst_w95.py's boot() is 120 s): the text screen, every
    pixel of its lower two thirds black, is answered with Return (a key) and
    noted; it runs ScanDisk and goes on to Windows."""
    ppm = os.path.join(run, "%s-sd-look.ppm" % label)
    try:
        g.q.cmd("screendump", filename=ppm)
        time.sleep(0.5)
        w, h, rgb = W.read_ppm(ppm)
    except Exception:
        return
    finally:
        try:
            os.remove(ppm)
        except OSError:
            pass
    rows = rgb[(h // 3) * w * 3:]
    if rows.count(0) != len(rows) or rgb[:w * 3 * (h // 3)].count(0) == w * 3 * (h // 3):
        return
    g.shot(os.path.join(run, "%s-scandisk-%d.png" % (label, int(time.time()))))
    try:
        g.q.key("ret", 1)
        ww.say(run, "%s: the ScanDisk prompt (a black text screen): Return" % label)
    except Exception as e:
        ww.say(run, "%s: Return NOT sent: %s" % (label, e))


WIZARD_TITLE = "0ee8d931b093902a"

# The active title bars of the system's device-install prompts, by the hash of
# the bar's text measured relative to the bar's top left corner (rows y0+3 to
# y0+15, columns x0+1 to x0+165; SHA-256, the first 16 hex digits), so a
# window cascaded to another place is known too (OSR2 put the second wizard of
# one start 22 pixels right of and below the first). Measured on the screens of
# the leg that found the defect: the Update Device Driver Wizard (the same
# hash as WIZARD_TITLE at its first place), the Insert Disk box ("Please
# insert the disk labeled 'Retro Driver Consortium drivers'") and the Copying
# Files box of a file not found ("The file 'rdcumsc.sys' on Retro Driver
# Consortium drivers could not be found").
PROMPT_TITLES = {
    "0ee8d931b093902a": "the Update Device Driver Wizard",
    "1aecd650f9fd36e8": "the Insert Disk box",
    "b556b3c579b32209": "the Copying Files box (a file not found)",
}
BAR_RUN = b"\x00\x00\xa8" * 300
BAR_ROWS = 18
# The New Hardware Found box's title (OSR2's box that names the device while
# Windows locates its driver and closes by itself, and the first release's
# box of four choices, which waits for an answer): the same title text.
# The four-choice box is told by inst_w95.py's fingerprint (BOX_MARKS, the
# title bar and the line "Do not install a driver"), taken relative to the
# bar's corner, which BOX_MARKS measured at (108, 131).
NHF_TITLE = "5c89a213e58ff6da"
BOX_AT = (108, 131)
# The prompt-is-FAIL mode (--prompt-fail): every device-install prompt seen
# in start 2 (the restart after the install) or start 4 (the restart after
# the uninstall) is a FAIL. The prompts are still answered as in the default
# mode, so the run goes on to its other checks. Without the flag the prompts
# are answered and listed (prompts.txt), and no check reads them.
PROMPT = {"fail": False}
PROMPT_LOG = "prompts.txt"
PROMPT_MARK = "prompt-fail.txt"
# A window this rig does not know (an active title bar of another text) that
# stands three looks in a row (about a minute) before the start's batch begins
# is listed too, with its screen, as a note: a plain New Hardware Found box
# that ends by itself is allowed, so it is not a FAIL.
UNKNOWN_LOOKS = 3
# prompt_kind's short names for the prompts PROMPT_TITLES knows (the
# window loops of starts 1 and 3 answer them as the wizard loop does).
PROMPT_KINDS = {
    "the Update Device Driver Wizard": "wizard",
    "the Insert Disk box": "disk",
    "the Copying Files box (a file not found)": "copy",
}


def title_bars(w, h, rgb):
    """[(y0, x0, hash16)] of the screen's active title bars: the top row of
    each run of at least 300 pixels of the active title colour, with the
    hash of its text as PROMPT_TITLES measures it. A bar is 18 rows high and
    its text breaks the run on the rows between, so a run within 18 rows
    below a bar's top, starting at or right of its left edge, is that bar's."""
    found = []
    stride = w * 3
    for y in range(h - 16):
        row = bytes(rgb[y * stride:(y + 1) * stride])
        i = row.find(BAR_RUN)
        while i >= 0 and i % 3:
            i = row.find(BAR_RUN, i + 1)
        if i < 0:
            continue
        x0 = i // 3
        if any(y - fy < BAR_ROWS and fx - 2 <= x0 <= fx + 300 for fy, fx, _ in found):
            continue
        if x0 + 165 >= w:
            continue
        found.append((y, x0, W.region_hash(w, rgb, (y + 3, y + 15), (x0 + 1, x0 + 165))[:16]))
    return found


def choice_box(w, h, rgb, bars):
    """1 when one of the bars is the first release's four-choice New
    Hardware Found box, wherever it stands."""
    for y0, x0, t in bars:
        if t != NHF_TITLE:
            continue
        dy, dx = y0 - BOX_AT[0], x0 - BOX_AT[1]
        ok = True
        for (rows, xs), want in W.BOX_MARKS.items():
            r = (rows[0] + dy, rows[1] + dy)
            c = (xs[0] + dx, xs[1] + dx)
            if r[0] < 0 or r[1] >= h or c[0] < 0 or c[1] >= w or W.region_hash(w, rgb, r, c) != want:
                ok = False
                break
        if ok:
            return True
    return False


def note_prompt(run, label, what, shot=None):
    """One line of prompts.txt: the start, what was seen, its screen."""
    line = "%s: %s%s" % (label, what, (" (%s)" % os.path.basename(shot)) if shot else "")
    with open(os.path.join(run, PROMPT_LOG), "a") as f:
        f.write(line + "\n")
    ww.say(run, "%s: prompt noted: %s" % (label, what))


def prompts_of(run, label):
    """The prompts.txt lines of one start that name a known prompt (not the
    notes of an unknown window)."""
    p = os.path.join(run, PROMPT_LOG)
    if not os.path.exists(p):
        return []
    return [ln.strip()[len(label) + 2:] for ln in open(p)
            if ln.startswith(label + ": ") and "unknown window" not in ln]


def wizard_loop(g, run, label, serial, n):
    """OSR2's Update Device Driver Wizard for a device of the install
    ("USB mass storage (RDC)" in start 2) holds the restart as long as nobody
    answers it. Every 20 s the screen's active title bars are read
    (title_bars, PROMPT_TITLES: wherever the window stands) and the front
    prompt answered as a user without the driver disk does: the wizard
    Return (Next, Finish), the Insert Disk box Esc, the Copying Files box
    Skip File, the first release's New Hardware Found box "Do not install a
    driver"; up to 40 wizard presses, a screen kept each time, each prompt a
    line of prompts.txt, until the guest says RD START n end."""
    end = ("RD START %s end" % n).encode()
    begun = ("RD START %s begin" % n).encode()
    t0 = time.time()
    presses = 0
    idle = 0
    unknown = {}
    while time.time() - t0 < 900 and presses < 40 and end not in open(serial, "rb").read():
        ppm = os.path.join(run, "%s-wiz-look.ppm" % label)
        box = False
        bars = []
        try:
            g.q.cmd("screendump", filename=ppm)
            time.sleep(0.5)
            w, h, rgb = W.read_ppm(ppm)
            if (w, h) == (640, 480):
                bars = title_bars(w, h, rgb)
                # the first release's New Hardware Found box (its four
                # choices), as inst_w95.py's fingerprint knows it
                box = W.is_box(w, h, rgb) or choice_box(w, h, rgb, bars)
        except Exception:
            bars = []
        finally:
            try:
                os.remove(ppm)
            except OSError:
                pass
        kinds = [PROMPT_TITLES.get(b[2]) for b in bars]
        # the front window decides the answer: the Copying Files box, then the
        # Insert Disk box, then the wizard (a box stands in front of the
        # wizard that opened it). The Insert Disk box (the wizard's copy of
        # the class driver's files looks for a medium) is Cancelled (Esc), as
        # a user without that disk does; the Copying Files box that follows
        # gets Skip File (Alt+S); the wizard gets Return (Next, Finish).
        skip = "the Copying Files box (a file not found)" in kinds
        disk = "the Insert Disk box" in kinds
        wiz = "the Update Device Driver Wizard" in kinds
        if box:
            shot = os.path.join(run, "%s-newhw-%d.png" % (label, int(time.time())))
            g.shot(shot)
            note_prompt(run, label, "the New Hardware Found box", shot)
            for k in ("alt-d", "ret"):
                try:
                    g.q.key(k, 1)
                except Exception as e:
                    ww.say(run, "%s: key %s NOT sent: %s" % (label, k, e))
            ww.say(run, "%s: the New Hardware Found box on the screen: Alt+D, Return" % label)
        elif skip:
            shot = os.path.join(run, "%s-copyfiles-%d.png" % (label, int(time.time())))
            g.shot(shot)
            note_prompt(run, label, "the Copying Files box (a file not found)", shot)
            try:
                g.q.key("alt-s", 1)
                ww.say(run, "%s: the Copying Files box (a file not found) on the screen: Alt+S (Skip File)" % label)
            except Exception as e:
                ww.say(run, "%s: Alt+S NOT sent: %s" % (label, e))
        elif disk:
            shot = os.path.join(run, "%s-insertdisk-%d.png" % (label, int(time.time())))
            g.shot(shot)
            note_prompt(run, label, "the Insert Disk box", shot)
            try:
                g.q.key("esc", 1)
                ww.say(run, "%s: the Insert Disk box on the screen: Esc" % label)
            except Exception as e:
                ww.say(run, "%s: Esc NOT sent: %s" % (label, e))
        elif wiz:
            presses += 1
            shot = os.path.join(run, "%s-wizard-%02d.png" % (label, presses))
            g.shot(shot)
            note_prompt(run, label, "the Update Device Driver Wizard", shot)
            try:
                g.q.key("ret", 1)
                ww.say(run, "%s: the Update Device Driver Wizard on the screen: Return (%d)" % (label, presses))
            except Exception as e:
                ww.say(run, "%s: Return NOT sent: %s" % (label, e))
        if not (box or skip or disk or wiz):
            # an active window of another title before the start's batch
            # began: kept and noted once it has stood UNKNOWN_LOOKS looks
            if bars and begun not in open(serial, "rb").read():
                for b in bars:
                    if b[2] in PROMPT_TITLES:
                        continue
                    unknown[b[2]] = unknown.get(b[2], 0) + 1
                    if unknown[b[2]] == UNKNOWN_LOOKS:
                        shot = os.path.join(run, "%s-unknown-%s.png" % (label, b[2]))
                        g.shot(shot)
                        note_prompt(run, label, "an unknown window (title %s at %d,%d) stood %d looks" % (
                            b[2], b[1], b[0], UNKNOWN_LOOKS), shot)
            scandisk_look(g, run, label)
            idle += 1
            # a screen none of the above names: kept every minute, and after
            # four minutes of it Esc is sent (a dialog of the system's with
            # a Cancel), noted
            if idle % 3 == 0:
                g.shot(os.path.join(run, "%s-wizloop-idle%02d.png" % (label, idle // 3)))
            if idle >= 12 and idle % 12 == 0:
                try:
                    g.q.key("esc", 1)
                    ww.say(run, "%s: four minutes without a known screen: Esc (%d)" % (label, idle // 12))
                except Exception as e:
                    ww.say(run, "%s: Esc NOT sent: %s" % (label, e))
        if box or wiz or disk or skip:
            idle = 0
        time.sleep(20)


def answer_win(g, run, label, serial):
    """While a window step is under way (RD WINSTART n seen) the work keys are
    sent once, then the screen is watched (see WORK, above) and the finish
    keys sent; start 2 (the restart's state) gets no key; otherwise the box
    handling of inst_w95.py."""
    if PROMPT["fail"] and not os.path.exists(os.path.join(run, PROMPT_MARK)):
        with open(os.path.join(run, PROMPT_MARK), "w") as f:
            f.write("prompt-is-FAIL mode: a device-install prompt in start 2 or 4 fails the leg\n")
    data = open(serial, "rb").read()
    if b"RD START" not in data and label != "setup":
        scandisk_look(g, run, label)
    if label in ("start2", "start4"):
        wizard_loop(g, run, label, serial, label[-1])
        return
    mo = re.search(rb"RD STEP (\d) (win(?:ins|un))", data)
    if mo is None:
        if b"RD START" in data:
            return
        t1 = time.time()
        while time.time() - t1 < 150 and b"RD START" not in open(serial, "rb").read():
            hold_look(g, run, label)
            time.sleep(8)
        return
    if label in DONE:
        return
    DONE.add(label)
    # the hold: the system's boxes answered as inst_w95.py answers them
    # before GO.BAT; the guest's clock runs slower than the host's, so its
    # own delays are no measure: the guest waits for a Y key (CHOICE /C:Y),
    # sent here 60 s after a box was answered, or HOLD_MIN s after RD HOLD
    t0 = time.time()
    last = None
    hshots = 0
    while b"RD WINSTART " + mo.group(1) not in open(serial, "rb").read():
        now = time.time()
        if now - t0 > HOLD_WAIT:
            ww.say(run, "%s: no RD WINSTART in %d s" % (label, HOLD_WAIT))
            return
        if int(now - t0) // 60 > hshots:
            hshots += 1
            g.shot(os.path.join(run, "%s-hold%02d.png" % (label, hshots)))
        if b"RD HOLD " + mo.group(1) in open(serial, "rb").read():
            if hold_look(g, run, label):
                last = time.time()
            if (last is not None and now - last >= 60) or now - t0 >= HOLD_MIN:
                try:
                    g.q.key("y", 0.5)
                except Exception as e:
                    ww.say(run, "%s: key y NOT sent: %s" % (label, e))
                    return
        time.sleep(8)
    i = 0
    # the system's own boxes (New Hardware Found for the root hub, say) take
    # the keys: the first key waits for the Welcome page to be the active window
    t0 = time.time()
    shots = 0
    quiet = 0
    good = 0
    while time.time() - t0 < WELCOME_WAIT:
        if copy_box(g, run, label):
            time.sleep(4)
            continue
        seen = look(g, run, label)
        if seen[3]:
            # the system's modal "System Error" box (drive A: not readable):
            # Return is its default, Cancel
            g.shot(os.path.join(run, "%s-win-system%02d.png" % (label, quiet + 1)))
            try:
                g.q.key("ret", 1)
                ww.say(run, "%s: a System Error box in front: Return" % label)
            except Exception as e:
                ww.say(run, "%s: Return NOT sent: %s" % (label, e))
            quiet += 1
            good = 0
            time.sleep(8)
            continue
        if seen[2] and not seen[0]:
            # the Welcome page active and no dialog in front of it, twice in
            # a row, before the first key goes to it
            good += 1
            if good >= 2:
                break
            time.sleep(4)
            continue
        good = 0
        if hold_look(g, run, label):
            time.sleep(8)
            continue
        if seen[0] and not seen[2]:
            # a dialog of the system's in front of the Welcome page (the root
            # hub's New Hardware Found box of the restart, whose OK opens
            # Install From Disk and a search of drive A:): Esc cancels it (and
            # closes an Install From Disk box first); the device stays without
            # a driver, as "Do not install a driver" leaves it
            quiet += 1
            g.shot(os.path.join(run, "%s-win-front%02d.png" % (label, quiet)))
            for k in ("esc", "esc"):
                try:
                    g.q.key(k, 1)
                except Exception as e:
                    ww.say(run, "%s: key %s NOT sent: %s" % (label, k, e))
                time.sleep(2)
            ww.say(run, "%s: a dialog in front of the Welcome page: Esc, Esc (%d)" % (label, quiet))
        if int(time.time() - t0) // 60 > shots:
            shots += 1
            g.shot(os.path.join(run, "%s-win-welcome%02d.png" % (label, shots)))
        time.sleep(8)
    else:
        ww.say(run, "%s: the Welcome page not seen active in %d s; keys sent anyway" % (label, WELCOME_WAIT))
        g.shot(os.path.join(run, "%s-win-nowelcome.png" % label))
    for delay, key in WORK[mo.group(2).decode()]:
        i += 1
        if not press(g, run, label, i, delay, key):
            return
    t0 = time.time()
    boxes = 0
    shots = 0
    while time.time() - t0 < FINISH_WAIT:
        time.sleep(8)
        if copy_box(g, run, label):
            continue
        box, fin, _, system = look(g, run, label)
        if system:
            box = True
        if int(time.time() - t0) // 60 > shots:
            shots += 1
            g.shot(os.path.join(run, "%s-win-watch%02d.png" % (label, shots)))
        if box:
            i += 1
            boxes += 1
            ww.say(run, "%s: an error box on the screen (%d): Return" % (label, boxes))
            if not press(g, run, label, i, 0, "ret", gate=False):
                return
        elif fin:
            ww.say(run, "%s: the Finish page after %d s" % (label, time.time() - t0))
            break
    else:
        ww.say(run, "%s: no Finish page in %d s" % (label, FINISH_WAIT))
        g.shot(os.path.join(run, "%s-win-nofinish.png" % label))
        return
    for delay, key in FINISH:
        i += 1
        if not press(g, run, label, i, delay, key):
            return
    time.sleep(10)
    g.shot(os.path.join(run, "%s-win-after.png" % label))


def checks(leg, run):
    if leg not in ("n1", "n2"):
        return ORIG_CHECKS(leg, run)
    serial = {}
    dbg = {}
    for n in range(1, 5):
        p = os.path.join(run, "start%d-serial.log" % n)
        serial[n] = open(p, "rb").read().decode("latin-1").replace("\x00", "") if os.path.exists(p) else ""
        p = os.path.join(run, "start%d-debugcon.log" % n)
        dbg[n] = open(p, "rb").read().decode("latin-1") if os.path.exists(p) else ""
    b = W.blocks("\n".join(serial[n] for n in sorted(serial)))
    _has, gone, lacks = W._has, W.gone, W.lacks
    c = [("the import read back before Windows: WINWDM.386 as WDMKIT's StaticVxD",
          _has(b.get("0-reg-wdmkit"), r'"StaticVxD"=".*WINWDM\.386"'))]
    c += [("start %d's end line" % n, ("RD START %d end" % n) in serial[n]) for n in serial]
    c += [("start %d's exports and listings arrived" % n,
           all(b.get("%d-%s" % (n, t)) is not None for t in ("dyn", "pci", "other", "drivers")) and
           ("%d-cls" % n) in b) for n in serial]
    c += [("the window ended (start 1)", "RD WINEND 1" in serial[1]),
          ("the window's keys were sent (start 1)",
           os.path.exists(os.path.join(run, "start1-win-after.png"))),
          ("the helper's job installed (the log)", _has(W.text_of(b, 1, "winins"), W.RESULT_INSTALLED)),
          ("the INF in INF\\OTHER", _has(b.get("1-other"), W.PKG_INF)),
          ("usbd.sys in SYSTEM32\\DRIVERS", _has(b.get("1-drivers"), r"^USBD\s+SYS")),
          ("the record holds CTL, INF, SUM and USBD lines",
           all(_has(b.get("1-rec"), r"^%s\b" % k) for k in ("CTL", "INF", "SUM", "USBD"))),
          ("after the restart (start 2) a controller started on WINWDM.386 with this project's image",
           W.served(dbg[2], b.get("2-pci"), b.get("2-cls"), "xhci")),
          ("the window ended (start 3)", "RD WINEND 3" in serial[3]),
          ("the window's keys were sent (start 3)",
           os.path.exists(os.path.join(run, "start3-win-after.png"))),
          ("the helper's job removed (the log)", _has(W.text_of(b, 3, "winun"), W.RESULT_REMOVED)),
          ("the record and its other names gone after the uninstall",
           all(gone(b, "%d-%s" % (n, r)) for n in (3, 4) for r in ("rec", "rec-tmp", "rec-bak"))),
          ("no package INF left in INF\\OTHER (start 4)", lacks(b, "4-other", W.PKG_INF)),
          ("no driver image left in SYSTEM32\\DRIVERS (start 4)", lacks(b, "4-drivers", W.PKG_FILES)),
          ("no controller on WINWDM.386 after the uninstall's restart (start 4)",
           dbg[4] != "" and not _has(dbg[4], r"^WINWDM PnP: PCI\\[^:]*: START_DEVICE 00000000"))]
    if leg == "n2":
        c.append(("OSR2: VER says 4.00.1111", _has(b.get("1-ver"), r"4\.00\.1111")))
    if os.path.exists(os.path.join(run, PROMPT_MARK)):
        # the prompt-is-FAIL mode: no device-install prompt after either
        # restart, and on OSR2 (where the restart brings the devices up) the
        # stick's function and the keyboard's HID interface bound to this
        # package's drivers with none
        # start 4 follows the uninstall: the controller has no driver again,
        # and OSR2 opens its own wizard for it as on a system never
        # installed (read on the first leg of this mode); there a wizard is
        # listed and not a FAIL, but a request for the driver disk is one
        for n in (2, 4):
            seen = prompts_of(run, "start%d" % n)
            if n == 4 or leg == "n2":
                # OSR2 opens the wizard for a compatible-id match (class 08, class 03) even
                # when the INF is in WINDOWS\INF and the driver index is rebuilt (read
                # in w95inf-e2a and e2c-n2); only a hardware-id match avoids it (e2b). The
                # wizard alone is listed, not a FAIL; the Insert Disk and Copying Files
                # boxes still are, and on OSR2 the two binding rows below must hold.
                seen = [x for x in seen if not x.startswith("the Update Device Driver Wizard")]
            c.append(("no device-install prompt in start %d (prompt-is-FAIL mode)%s" % (
                n, (": " + "; ".join(sorted(set(x.split(" (")[0] for x in seen)))) if seen else ""), not seen))
        if leg == "n2":
            c.append(("the stick's function bound to rdcumsc.sys in start 2 (prompt-is-FAIL mode)",
                      _has(b.get("2-cls"), r'"NTMPDriver"="rdcumsc\.sys"')))
            c.append(("the keyboard's HID interface bound to rdcuhdu.sys in start 2 (prompt-is-FAIL mode)",
                      _has(b.get("2-hidcls"), r'"NTMPDriver"="rdcuhdu\.sys"')))
    return c, W.facts(b, 1), b


def selftest():
    """Host only: the guest scripts of both legs."""
    fails = 0

    def check(what, ok):
        nonlocal fails
        print("%s  %s" % ("PASS" if ok else "FAIL", what))
        if not ok:
            fails += 1
    W.step_lines = step_lines
    g = W.go_bat("n1")
    check("start 1 runs the window (start /w) with a log",
          "start /w TOOLS\\RDCUINST\\RDCUWIZ.EXE /log C:\\RDC\\OUT\\1WIN.LOG" in g)
    check("start 3 runs the window's uninstall",
          "RDCUWIZ.EXE /uninstall /log C:\\RDC\\OUT\\3WIN.LOG" in g)
    check("the window's start and wait are marked",
          "RD WINSTART 1" in g and "RD WINEND 3" in g)
    check("the logs are sent", "1-winins-log" in g and "3-winun-log" in g)
    check("the console's steps are inst_w95.py's",
          ORIG_STEP_LINES(1, 0, "install") == step_lines(1, 0, "install"))
    check("the legs are in the table", W.LEGS["n1"]["base"] == "rtm" and W.LEGS["n2"]["base"] == "osr2")
    # the title bars: a made-up 640 x 480 screen of the desktop's colour with
    # two bars of the active colour (one too short to count); the bar is found
    # at its corner wherever it stands, and its text hash is what
    # PROMPT_TITLES measures (here: a bar with no text)
    w, h = 640, 480
    scr = bytearray(bytes(W.DESKTOP) * (w * h))
    for y in range(47, 65):
        scr[(y * w + 47) * 3:(y * w + 482) * 3] = b"\x00\x00\xa8" * 435
    for y in range(300, 318):
        scr[(y * w + 10) * 3:(y * w + 250) * 3] = b"\x00\x00\xa8" * 240
    bars = title_bars(w, h, bytes(scr))
    check("a title bar is found at its corner, a short run is not one",
          [(b[0], b[1]) for b in bars] == [(47, 47)])
    check("an empty bar's text hash is no prompt's",
          bars and bars[0][2] not in PROMPT_TITLES and len(bars[0][2]) == 16)
    check("COLLECT.BAT sends the five keys more",
          all(("%%1-%s " % t) in collect_bat("n2") for t in ("usb", "ums", "hidcls", "stocls", "oem")))
    # the prompt-is-FAIL checks over a made-up run folder: no lines pass,
    # a wizard in start 2 fails start 2's row alone, an unknown window is a
    # note and fails nothing, and without the mark there is no such row
    import tempfile
    with tempfile.TemporaryDirectory() as run:
        def rows():
            c, _, _ = checks("n2", run)
            return {name.split(" (prompt-is-FAIL mode)")[0]: ok for name, ok in c
                    if "prompt-is-FAIL mode" in name}
        check("no prompt-is-FAIL rows without the mark", rows() == {})
        open(os.path.join(run, PROMPT_MARK), "w").write("x\n")
        r = rows()
        check("with the mark and no prompt: start 2 and 4 pass",
              r.get("no device-install prompt in start 2") and r.get("no device-install prompt in start 4"))
        note_prompt(run, "start2", "an unknown window (title 0123456789abcdef at 1,2) stood 3 looks")
        r = rows()
        check("an unknown window is a note, not a FAIL", r.get("no device-install prompt in start 2") is True)
        note_prompt(run, "start2", "the Update Device Driver Wizard", "start2-wizard-01.png")
        r = rows()
        named = [name for name, _ in checks("n2", run)[0]
                 if name.startswith("no device-install prompt in start 2")]
        check("on OSR2 a wizard in start 2 is listed, not a FAIL",
              r.get("no device-install prompt in start 2") is True and
              r.get("no device-install prompt in start 4") is True)
        note_prompt(run, "start2", "the Insert Disk box", "start2-insertdisk-1.png")
        r = rows()
        named = [name for name, _ in checks("n2", run)[0]
                 if name.startswith("no device-install prompt in start 2")]
        check("the Insert Disk box in start 2 fails start 2's row and not start 4's, and is named",
              r.get("no device-install prompt in start 2") is False and
              r.get("no device-install prompt in start 4") is True and
              named == ["no device-install prompt in start 2 (prompt-is-FAIL mode): "
                        "the Insert Disk box"])
        note_prompt(run, "start4", "the Update Device Driver Wizard", "start4-wizard-01.png")
        check("a wizard in start 4 (the uninstalled controller's) is no FAIL",
              rows().get("no device-install prompt in start 4") is True)
        note_prompt(run, "start4", "the Insert Disk box", "start4-insertdisk-1.png")
        check("the Insert Disk box in start 4 is a FAIL",
              rows().get("no device-install prompt in start 4") is False)
        r = rows()
        check("on OSR2 the binding rows are there (and fail with no exports)",
              r.get("the stick's function bound to rdcumsc.sys in start 2") is False and
              r.get("the keyboard's HID interface bound to rdcuhdu.sys in start 2") is False)
    print("selftest: %d failure(s)" % fails)
    return 1 if fails else 0


ORIG_COLLECT = W.collect_bat


def collect_bat(leg=None):
    """inst_w95.py's COLLECT.BAT and five keys more, read for the
    device-install prompts: the USB devices (Enum, USB), the storage units
    (Enum, RDCUMS), the HID and storage classes, and SETUPX's OEM Name record
    of the INFs it copied into INF, OTHER (absent keys give empty exports)."""
    out = "C:\\RDC\\OUT"
    lines = ORIG_COLLECT(leg).rstrip("\n").split("\n")
    for tag, key in (("usb", "HKEY_LOCAL_MACHINE\\Enum\\USB"),
                     ("ums", "HKEY_LOCAL_MACHINE\\Enum\\RDCUMS"),
                     ("hidcls", "HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\HIDClass"),
                     ("stocls", "HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\Storage"),
                     ("oem", "\"HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion\\Setup"
                             "\\SetupX\\INF\\OEM Name\"")):
        f = "%s\\%%1%s.REG" % (out, tag.upper())
        lines += ["if exist %s del %s" % (f, f),
                  "start /w C:\\WINDOWS\\REGEDIT.EXE /e %s %s" % (f, key),
                  "call C:\\RDC\\SEND.BAT %%1-%s %s" % (tag, f)]
    return "\n".join(lines) + "\n"


def main():
    argv = sys.argv[1:]
    if argv[:1] == ["selftest"]:
        return selftest()
    if "--prompt-fail" in argv:
        argv.remove("--prompt-fail")
        PROMPT["fail"] = True
    sys.argv = [sys.argv[0]] + argv
    W.step_lines = step_lines
    W.collect_bat = collect_bat
    W.answer_box = answer_win
    W.checks = checks
    orig_boot = W.boot

    def boot(a, run, label, args, limit, done, shots=True, answer=False):
        # the look is always taken: OSR2 can come up at the ScanDisk prompt in
        # any start (start 2 of the console legs had no look, and stalled);
        # answer_win sends no box answer in start 2 (a start after an install)
        return orig_boot(a, run, label, args, limit, done, shots, True)
    W.boot = boot
    return W.main()


if __name__ == "__main__":
    sys.exit(main())
